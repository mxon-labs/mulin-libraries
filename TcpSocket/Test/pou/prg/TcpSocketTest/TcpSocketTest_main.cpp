#include "Mulin/c/library.h"
#include "Pou/Prg/TcpSocketTest/TcpSocketTest_var.h"
#include "Pou/Fb/TcpSocket/TcpSocket.h"

#include <chrono>
#include <cstring>

namespace {

const mulin::LINT k_limit = 20000; // time limit for the whole test (ms)

mulin::LINT getTime()
{
    using namespace std::chrono;
    return static_cast<mulin::LINT>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

const int k_caseCount = 9;
const int k_largeSize = 1000000; // must match the test peer

void run(MXOn::TcpSocket &s)
{
    s(s.Connecting, s.Connected, s.Sending, s.Error, s.ErrorID);
}

} // namespace

mulin_execute_result TcpSocketTest()
{
    const mulin::LINT now = getTime();
    if (TcpSocketTest_var::startedAt == 0) {
        TcpSocketTest_var::startedAt = now;
    }
    for (int i = 1; i <= 30; ++i) {
        run(TcpSocketTest_var::sockets[i]);
    }
    mulin::ARRAY<mulin::BYTE, mulin::range<0, 999>> bytes{};

    // 1: every byte value, including 0x00, comes back unchanged
    {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[1];
        mulin::INT &step = TcpSocketTest_var::steps[1];
        if (step == 0) {
            step = s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort) ? 1 : 90;
        } else if ((step == 1) && s.Connected) {
            for (int i = 0; i < 256; ++i) {
                bytes[i] = static_cast<mulin::BYTE>(i);
            }
            step = s.Send(256, bytes) ? 2 : 91;
        } else if (step == 2) {
            const mulin::DINT got = s.Receive(bytes);
            for (int i = 0; i < got; ++i) {
                if (bytes[i] != static_cast<mulin::BYTE>(TcpSocketTest_var::counts[1])) {
                    step = 92;
                }
                ++TcpSocketTest_var::counts[1];
            }
            if ((step == 2) && (TcpSocketTest_var::counts[1] == 256)) {
                TcpSocketTest_var::Results[1] = 1;
            }
        }
    }

    // 2: strings; 0x00 in the received text is skipped
    {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[2];
        mulin::INT &step = TcpSocketTest_var::steps[2];
        mulin::STRING<256> text;
        if (step == 0) {
            step = s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort) ? 1 : 90;
        } else if ((step == 1) && s.Connected) {
            step = s.SendText("hello") ? 2 : 91;
        } else if (step == 2) {
            const mulin::DINT got = s.ReceiveText(text);
            if (got > 0) {
                step = ((got == 5) && (std::strcmp(text.data(), "hello") == 0)) ? 3 : 92;
            }
        } else if (step == 3) {
            bytes[0] = 'A';
            bytes[1] = 0;
            bytes[2] = 'B';
            step = s.Send(3, bytes) ? 4 : 93;
        } else if (step == 4) {
            const mulin::DINT got = s.ReceiveText(text);
            if (got > 0) {
                step = ((got == 2) && (std::strcmp(text.data(), "AB") == 0)) ? 5 : 94;
            }
        } else if (step == 5) {
            TcpSocketTest_var::Results[2] = 1;
        }
    }

    // 3: an invalid address and a second Connect are rejected at once
    if (TcpSocketTest_var::steps[3] == 0) {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[3];
        bool isGood = true;
        for (const char *host : { "", "abc", "1.2.3", "1.2.3.4.5", "256.0.0.1", "0.0.0.0" }) {
            isGood = isGood && !s.Connect(host, 80) && s.Error && (s.ErrorID == MXOn::TcpError::InvalidAddress);
        }
        isGood = isGood && !s.Connect(TcpSocketTest_var::Host, 0) && (s.ErrorID == MXOn::TcpError::InvalidAddress);
        isGood = isGood && !s.Send(1, bytes) && !s.SendText("x") && (s.Receive(bytes) == 0);
        isGood = isGood && s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort) && !s.Error && !s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort);
        s.Close();
        isGood = isGood && !s.Connecting && !s.Connected && s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort);
        s.Close();
        TcpSocketTest_var::Results[3] = isGood ? 1 : -1;
        TcpSocketTest_var::steps[3] = 1;
    }

    // 4: a port nobody listens on. Connects to the device itself, because a firewall on another PC can hide the refusal
    {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[4];
        if (TcpSocketTest_var::steps[4] == 0) {
            TcpSocketTest_var::steps[4] = s.Connect("127.0.0.1", static_cast<mulin::UINT>(TcpSocketTest_var::BasePort + 9u)) ? 1 : 90;
        } else if (s.Error && (TcpSocketTest_var::Results[4] == 0)) {
            TcpSocketTest_var::Results[4] = ((s.ErrorID == MXOn::TcpError::Refused) && !s.Connecting) ? 1 : -91;
        }
    }

    // 5: everything reaches a slow peer, including the rest of a partial send
    {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[5];
        mulin::INT &step = TcpSocketTest_var::steps[5];
        if (step == 0) {
            step = s.Connect(TcpSocketTest_var::Host, static_cast<mulin::UINT>(TcpSocketTest_var::BasePort + 3u)) ? 1 : 90;
        } else if ((step == 1) && s.Connected) {
            for (int n = 0; (n < 200) && (TcpSocketTest_var::counts[5] < k_largeSize); ++n) {
                mulin::UDINT sum = 0;
                for (int i = 0; i < 1000; ++i) {
                    bytes[i] = static_cast<mulin::BYTE>((TcpSocketTest_var::counts[5] + i) % 251);
                    sum += bytes[i];
                }
                if (!s.Send(1000, bytes)) {
                    TcpSocketTest_var::marks[5] = 1; // the buffer filled up, so the peer really was slow
                    break;
                }
                TcpSocketTest_var::sums[5] += sum;
                TcpSocketTest_var::counts[5] += 1000;
            }
            if (TcpSocketTest_var::counts[5] == k_largeSize) {
                TcpSocketTest_var::counts[5] = 0;
                step = 2;
            }
        } else if ((step == 2) && (s.Receive(bytes) == 8)) {
            mulin::UDINT reply[2];
            std::memcpy(reply, &bytes[0], sizeof(reply));
            step = ((reply[0] == static_cast<mulin::UDINT>(k_largeSize)) && (reply[1] == TcpSocketTest_var::sums[5]) && !s.Sending) ? 3 : 92;
        } else if (step == 3) {
            TcpSocketTest_var::Results[5] = (TcpSocketTest_var::marks[5] == 1) ? 1 : -93;
        }
    }

    // 6: receive what arrived before the disconnection, then report it and reject Send
    {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[6];
        mulin::INT &step = TcpSocketTest_var::steps[6];
        if (step == 0) {
            TcpSocketTest_var::marks[6] = now;
            step = s.Connect(TcpSocketTest_var::Host, static_cast<mulin::UINT>(TcpSocketTest_var::BasePort + 4u)) ? 1 : 90;
        } else if ((step == 1) && (now - TcpSocketTest_var::marks[6] > 500)) {
            step = ((s.Receive(bytes) == 3) && (bytes[0] == 'B') && (bytes[2] == 'E')) ? 2 : 91;
        } else if ((step == 2) && s.Error) {
            TcpSocketTest_var::Results[6] = ((s.ErrorID == MXOn::TcpError::ConnectionLost) && !s.Connected && !s.Send(1, bytes)) ? 1 : -92;
        }
    }

    // 7: Close cancels a connection attempt that gets no response
    {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[7];
        mulin::INT &step = TcpSocketTest_var::steps[7];
        if (step == 0) {
            TcpSocketTest_var::marks[7] = now;
            step = s.Connect("192.0.2.1", 80) ? 1 : 90;
        } else if ((step == 1) && (now - TcpSocketTest_var::marks[7] > 300)) {
            s.Close();
            step = (!s.Connecting && s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort)) ? 2 : 91;
        } else if ((step == 2) && s.Connected) {
            TcpSocketTest_var::Results[7] = 1;
        }
    }

    // 8: connections open at the same time do not mix
    {
        int finished = 0;
        for (int i = 11; i <= 30; ++i) {
            MXOn::TcpSocket &s = TcpSocketTest_var::sockets[i];
            if (TcpSocketTest_var::steps[8] == 0) {
                s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort);
            } else if ((TcpSocketTest_var::steps[8] == 1) && s.Connected) {
                ++finished;
            } else if (TcpSocketTest_var::steps[8] == 2) {
                bytes[0] = static_cast<mulin::BYTE>(i);
                finished += s.Send(1, bytes) ? 1 : 0;
            } else if ((TcpSocketTest_var::steps[8] == 3) && (s.Receive(bytes) == 1)) {
                TcpSocketTest_var::counts[8] += (bytes[0] == static_cast<mulin::BYTE>(i)) ? 1 : 100;
            }
        }
        if ((TcpSocketTest_var::steps[8] == 0) || ((TcpSocketTest_var::steps[8] < 3) && (finished == 20))) {
            ++TcpSocketTest_var::steps[8];
        }
        if (TcpSocketTest_var::counts[8] >= 20) {
            TcpSocketTest_var::Results[8] = (TcpSocketTest_var::counts[8] == 20) ? 1 : -91;
        }
    }

    // 9: a length beyond the array is rejected
    {
        MXOn::TcpSocket &s = TcpSocketTest_var::sockets[9];
        if (TcpSocketTest_var::steps[9] == 0) {
            TcpSocketTest_var::steps[9] = s.Connect(TcpSocketTest_var::Host, TcpSocketTest_var::BasePort) ? 1 : 90;
        } else if (s.Connected && (TcpSocketTest_var::Results[9] == 0)) {
            TcpSocketTest_var::Results[9] = (!s.Send(0, bytes) && !s.Send(-1, bytes) && !s.Send(1001, bytes) && !s.SendText("") && s.Send(1000, bytes)) ? 1 : -91;
        }
    }

    bool isDone = true;
    bool isPassed = true;
    for (int i = 1; i <= k_caseCount; ++i) {
        if ((TcpSocketTest_var::Results[i] == 0) && (now - TcpSocketTest_var::startedAt > k_limit)) {
            TcpSocketTest_var::Results[i] = static_cast<mulin::INT>(-1 - TcpSocketTest_var::steps[i]);
        }
        isDone = isDone && (TcpSocketTest_var::Results[i] != 0);
        isPassed = isPassed && (TcpSocketTest_var::Results[i] == 1);
    }
    TcpSocketTest_var::Passed = isDone && isPassed;
    TcpSocketTest_var::Done = isDone;
    return MULIN_EXECUTE_CONTINUE;
}
