#include "Mulin/c/library.h"
#include "Pou/Prg/TcpClientTest/TcpClientTest_var.h"
#include "Pou/Fb/TcpClientLib/TcpClientLib.h"

#include <chrono>
#include <cstring>

namespace {

const mulin::LINT k_limit = 20000; // time limit for the whole test (ms)

mulin::LINT getTime()
{
    using namespace std::chrono;
    return static_cast<mulin::LINT>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

const int k_caseCount = 10;

struct Setting
{
    mulin::BOOL enable = true;
    mulin::UINT port = 0;
    mulin::TIME connectTimeout = 5000;
    mulin::TIME reconnectTime = 300;
    mulin::BOOL trigger = false;
    mulin::STRING<256> text;
    Mxon::TcpFrameMode mode = Mxon::TcpFrameMode::Stream;
    mulin::STRING<256> terminator = "\r\n";
    mulin::UINT length = 1;
};

void run(Mxon::TcpClientLib &c, const mulin::STRING<256> &host, const Setting &s)
{
    c(s.enable, host, s.port, s.connectTimeout, s.reconnectTime, s.trigger, s.text, s.mode, s.terminator, s.length,
      c.Connected, c.Sending, c.TxDone, c.Error, c.ErrorID, c.NewData, c.RxText, c.RxLength);
}

} // namespace

mulin_execute_result TcpClientTest()
{
    const mulin::LINT now = getTime();
    if (TcpClientTest_var::startedAt == 0) {
        TcpClientTest_var::startedAt = now;
    }
    mulin::ARRAY<mulin::BYTE, mulin::range<0, 4999>> bytes{};

    // 1: deliver split or joined messages one by one, and reconnect when the other side disconnects
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[1];
        Setting s;
        s.port = static_cast<mulin::UINT>(TcpClientTest_var::BasePort + 1u);
        s.mode = Mxon::TcpFrameMode::ToTerminator;
        run(c, TcpClientTest_var::Host, s);
        if (c.NewData && (TcpClientTest_var::Results[1] == 0)) {
            static const char *const expected[] = { "ABCD", "EF", "GH" };
            const char *text = expected[TcpClientTest_var::counts[1] % 3];
            ++TcpClientTest_var::counts[1];
            if ((std::strcmp(c.RxText.data(), text) != 0) || (c.RxLength != static_cast<mulin::DINT>(std::strlen(text)))) {
                TcpClientTest_var::Results[1] = -91;
            } else if (TcpClientTest_var::counts[1] == 6) {
                TcpClientTest_var::Results[1] = 1;
            }
        }
    }

    // 2: fixed length with 0x00 inside
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[2];
        Setting s;
        s.port = static_cast<mulin::UINT>(TcpClientTest_var::BasePort + 2u);
        s.mode = Mxon::TcpFrameMode::FixedLength;
        s.length = 4;
        run(c, TcpClientTest_var::Host, s);
        const mulin::DINT got = c.Receive(bytes);
        if ((TcpClientTest_var::Results[2] == 0) && (c.NewData || (got != 0))) {
            bool isGood = c.NewData && (c.RxLength == 4) && (got == 4);
            for (int i = 0; i < 4; ++i) {
                isGood = isGood && (bytes[i] == static_cast<mulin::BYTE>(TcpClientTest_var::counts[2] + i));
            }
            TcpClientTest_var::counts[2] += 4;
            if (!isGood) {
                TcpClientTest_var::Results[2] = -91;
            } else if (TcpClientTest_var::counts[2] == 12) {
                TcpClientTest_var::Results[2] = 1;
            }
        }
    }

    // 3: an address that does not respond. A device without a route reports Unreachable at once
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[3];
        Setting s;
        s.port = 80;
        s.connectTimeout = 500;
        run(c, "192.0.2.1", s);
        if (c.Error && (TcpClientTest_var::Results[3] == 0)) {
            TcpClientTest_var::marks[3] = now - TcpClientTest_var::startedAt;
            TcpClientTest_var::counts[3] = static_cast<mulin::DINT>(c.ErrorID);
            const bool isTimedOut = (c.ErrorID == Mxon::TcpError::TimedOut) && (TcpClientTest_var::marks[3] >= 500) && (TcpClientTest_var::marks[3] < 1500);
            TcpClientTest_var::Results[3] = (isTimedOut || (c.ErrorID == Mxon::TcpError::Unreachable)) ? 1 : -91;
        }
    }

    // 4: the string pin sends once per rising edge, with one TxDone each. Edges before the connection are not sent
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[4];
        mulin::INT &step = TcpClientTest_var::steps[4];
        Setting s;
        s.port = TcpClientTest_var::BasePort;
        s.text = "hello";
        s.trigger = (step == 0) || (step == 2) || (step == 4);
        run(c, TcpClientTest_var::Host, s);
        if (c.NewData) {
            TcpClientTest_var::counts[4] += (std::strcmp(c.RxText.data(), "hello") == 0) ? 1 : 100;
        }
        if (c.TxDone) {
            ++TcpClientTest_var::sums[4];
        }
        if ((step == 0) && c.Connected) {
            step = 1;
            TcpClientTest_var::marks[4] = now;
        } else if ((step > 0) && (step < 5) && (now - TcpClientTest_var::marks[4] > 400)) {
            ++step;
            TcpClientTest_var::marks[4] = now;
        } else if ((step == 5) && (TcpClientTest_var::Results[4] == 0)) {
            TcpClientTest_var::Results[4] = ((TcpClientTest_var::counts[4] == 2) && (TcpClientTest_var::sums[4] == 2u)) ? 1 : -91;
        }
    }

    // 5: Error does not flicker while retrying. Connects to the device itself, because a firewall on another PC can hide the refusal
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[5];
        Setting s;
        s.port = static_cast<mulin::UINT>(TcpClientTest_var::BasePort + 9u);
        run(c, "127.0.0.1", s);
        if (c.Error) {
            TcpClientTest_var::steps[5] = 1;
        }
        if ((TcpClientTest_var::steps[5] == 1) && (TcpClientTest_var::Results[5] == 0)) {
            if (!c.Error || (c.ErrorID != Mxon::TcpError::Refused)) {
                TcpClientTest_var::Results[5] = -91;
            } else if (now - TcpClientTest_var::startedAt > 6000) {
                TcpClientTest_var::Results[5] = 1;
            }
        }
    }

    // 6: report invalid split settings, and clear the error once they are corrected
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[6];
        mulin::INT &step = TcpClientTest_var::steps[6];
        Setting s;
        s.port = TcpClientTest_var::BasePort;
        s.mode = (step == 1) ? Mxon::TcpFrameMode::ToTerminator : Mxon::TcpFrameMode::FixedLength;
        s.length = (step == 0) ? 0 : 4097;
        s.terminator = "";
        if (step == 3) {
            s.length = 4096;
        }
        run(c, TcpClientTest_var::Host, s);
        if (step < 3) {
            step = (c.Error && (c.ErrorID == Mxon::TcpError::InvalidSetting)) ? static_cast<mulin::INT>(step + 1) : 90;
        } else if ((step == 3) && c.Connected) {
            TcpClientTest_var::Results[6] = !c.Error ? 1 : -91;
        }
    }

    // 7: send 40,000 bytes and get the same bytes back
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[7];
        Setting s;
        s.port = TcpClientTest_var::BasePort;
        run(c, TcpClientTest_var::Host, s);
        const mulin::DINT got = c.Receive(bytes);
        for (int i = 0; i < got; ++i) {
            if (bytes[i] != static_cast<mulin::BYTE>((TcpClientTest_var::counts[7] + i) % 251)) {
                TcpClientTest_var::Results[7] = -92;
            }
        }
        TcpClientTest_var::counts[7] += got;
        if ((TcpClientTest_var::steps[7] < 10) && c.Connected) {
            for (int i = 0; i < 4000; ++i) {
                bytes[i] = static_cast<mulin::BYTE>((TcpClientTest_var::steps[7] * 4000 + i) % 251);
            }
            TcpClientTest_var::steps[7] = c.Send(4000, bytes) ? static_cast<mulin::INT>(TcpClientTest_var::steps[7] + 1) : 90;
        }
        if ((TcpClientTest_var::counts[7] == 40000) && (TcpClientTest_var::Results[7] == 0)) {
            TcpClientTest_var::Results[7] = 1;
        }
    }

    // 8: changing Port connects at once without waiting for ReconnectTime
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[8];
        mulin::INT &step = TcpClientTest_var::steps[8];
        Setting s;
        s.reconnectTime = 60000;
        s.port = (step == 0) ? static_cast<mulin::UINT>(TcpClientTest_var::BasePort + 9u) : TcpClientTest_var::BasePort;
        run(c, TcpClientTest_var::Host, s);
        if ((step == 0) && c.Error) {
            step = 1;
        } else if ((step == 1) && c.Connected) {
            TcpClientTest_var::Results[8] = !c.Error ? 1 : -91;
        }
    }

    // 9: turning Enable off closes and clears, and turning it on connects at once
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[9];
        mulin::INT &step = TcpClientTest_var::steps[9];
        Setting s;
        s.reconnectTime = 60000;
        s.port = TcpClientTest_var::BasePort;
        s.enable = (step != 1);
        run(c, TcpClientTest_var::Host, s);
        if ((step == 0) && c.Connected) {
            step = 1;
        } else if (step == 1) {
            step = (!c.Connected && !c.Error && !c.Send(1, bytes)) ? 2 : 91;
        } else if ((step == 2) && c.Connected) {
            TcpClientTest_var::Results[9] = 1;
        }
    }

    // 10: a message longer than the buffer is delivered in parts without stalling
    {
        Mxon::TcpClientLib &c = TcpClientTest_var::clients[10];
        Setting s;
        s.port = TcpClientTest_var::BasePort;
        s.mode = Mxon::TcpFrameMode::ToTerminator;
        run(c, TcpClientTest_var::Host, s);
        if (c.NewData && (TcpClientTest_var::Results[10] == 0)) {
            ++TcpClientTest_var::steps[10];
            if (TcpClientTest_var::steps[10] == 2) {
                TcpClientTest_var::Results[10] = (c.RxLength == 4096) ? 0 : -91;
            } else if (TcpClientTest_var::steps[10] == 3) {
                TcpClientTest_var::Results[10] = (c.RxLength == 902) ? 1 : -92;
            }
        }
        if ((TcpClientTest_var::steps[10] == 0) && c.Connected) {
            for (int i = 0; i < 5000; ++i) {
                bytes[i] = 'x';
            }
            bytes[4998] = '\r';
            bytes[4999] = '\n';
            TcpClientTest_var::steps[10] = c.Send(5000, bytes) ? 1 : 90;
        }
    }

    bool isDone = true;
    bool isPassed = true;
    for (int i = 1; i <= k_caseCount; ++i) {
        if ((TcpClientTest_var::Results[i] == 0) && (now - TcpClientTest_var::startedAt > k_limit)) {
            TcpClientTest_var::Results[i] = static_cast<mulin::INT>(-1 - TcpClientTest_var::steps[i]);
        }
        isDone = isDone && (TcpClientTest_var::Results[i] != 0);
        isPassed = isPassed && (TcpClientTest_var::Results[i] == 1);
    }
    TcpClientTest_var::Passed = isDone && isPassed;
    TcpClientTest_var::Done = isDone;
    return MULIN_EXECUTE_CONTINUE;
}
