#include "Mulin/c/library.h"
#include "Pou/Prg/ModbusTcpTest/ModbusTcpTest_var.h"
#include "Pou/Fb/ModbusTcpClientLib/ModbusTcpClientLib.h"
#include "Pou/Fb/ModbusReadBits/ModbusReadBits.h"
#include "Pou/Fb/ModbusReadRegisters/ModbusReadRegisters.h"
#include "Pou/Fb/ModbusWriteBits/ModbusWriteBits.h"
#include "Pou/Fb/ModbusWriteRegisters/ModbusWriteRegisters.h"

#include <chrono>
// MuLiN USING — kept in step with the USING list by MuLiN Creator. Edit the list, not these lines.
namespace Mxon {}
using namespace ::Mxon;
// MuLiN USING end

namespace {

namespace Var = ModbusTcpTest_var;
using Mxon::ModbusError;

const mulin::LINT k_limit = 20000; // time limit for the whole test (ms)
const int k_caseCount = 12;
const mulin::WORD k_untouched = 0x5A5A;

typedef mulin::ARRAY<mulin::WORD, mulin::range<0, 124>> Words;
typedef mulin::ARRAY<mulin::BOOL, mulin::range<0, 1999>> Bits;

mulin::LINT getTime()
{
    using namespace std::chrono;
    return static_cast<mulin::LINT>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void runClient(int i, const mulin::STRING<256> &host, mulin::UINT port, mulin::TIME responseTimeout, mulin::UINT retries)
{
    Mxon::ModbusTcpClientLib &c = Var::clients[i];
    c(true, host, port, 5000, 300, responseTimeout, retries, c.Connected, c.Error, c.ErrorID);
}

void read(Mxon::ModbusReadRegisters &fb, Mxon::ModbusTcpClientLib &client, bool trigger, mulin::UINT start, mulin::UINT quantity, mulin::bounded_span<mulin::WORD, 1> data,
          Mxon::ModbusRegisterArea area = Mxon::ModbusRegisterArea::HoldingRegisters)
{
    fb(trigger, 255, area, start, quantity, client, data, fb.Done, fb.Busy, fb.Error, fb.ErrorID, fb.ExceptionCode);
}

// Repeats a request, turning Trigger off for one scan in between. TRUE only in the scan where a request finished
bool isFinished(int i, bool done, bool error)
{
    if (Var::isFired[i] && (done || error)) {
        Var::isFired[i] = false;
        return true;
    }
    if (!Var::isFired[i]) {
        Var::isFired[i] = Var::clients[i].Connected;
    }
    return false;
}

bool readOnce(int i, mulin::UINT start, mulin::UINT quantity, Words &data)
{
    Mxon::ModbusReadRegisters &fb = Var::readRegisters[i];
    read(fb, Var::clients[i], Var::isFired[i], start, quantity, data);
    const bool isEnd = isFinished(i, fb.Done, fb.Error);
    if (isEnd) {
        Var::counts[i] = static_cast<mulin::DINT>(fb.ErrorID);
    }
    return isEnd;
}

void check(int i, bool isGood)
{
    if (isGood) {
        ++Var::steps[i];
    } else {
        Var::Results[i] = static_cast<mulin::INT>(-91 - Var::steps[i]);
    }
}

mulin::WORD getWord(int i, int server) { return static_cast<mulin::WORD>(i * 517 + server); }
bool getBit(int i, int server) { return ((i * 7 + server) % 5) < 2; }

enum Kind { WriteRegisters, ReadRegisters, WriteBits, ReadBits };

struct Request
{
    Kind kind;
    int area; // function code; ForceMultiple for writes
    mulin::UINT start;
    mulin::UINT quantity;
    int value; // value of a single item; -1 for a pattern
};

const Request k_requests[] = {
    { WriteRegisters, 0, 10, 123, -1 },
    { ReadRegisters, 3, 10, 123, -1 },
    { ReadRegisters, 4, 10, 123, -1 },
    { WriteRegisters, 0, 10, 1, 0xBEEF }, // function code 6
    { ReadRegisters, 3, 10, 1, 0xBEEF },
    { WriteRegisters, 1, 11, 1, 0x1234 }, // one item with function code 16
    { ReadRegisters, 3, 11, 1, 0x1234 },
    { WriteBits, 0, 3, 1000, -1 },
    { ReadBits, 1, 3, 1000, -1 },
    { ReadBits, 2, 3, 1000, -1 },
    { WriteBits, 0, 5, 1, 1 }, // function code 5
    { ReadBits, 1, 5, 1, 1 },
    { WriteBits, 1, 5, 1, 0 }, // one item with function code 15
    { ReadBits, 1, 5, 1, 0 },
    { ReadRegisters, 3, 60000, 1, -2 }, // no such address: exception 2
};
const int k_requestCount = static_cast<int>(sizeof(k_requests) / sizeof(k_requests[0]));

// Writes and reads with all eight function codes against one server and compares
void runServer(int i, const mulin::STRING<256> &host, mulin::UINT port)
{
    runClient(i, host, port, 1000, 2);
    if (Var::Results[i] != 0) {
        return;
    }
    const Request &request = k_requests[Var::steps[i]];
    Mxon::ModbusTcpClientLib &client = Var::clients[i];
    const bool trigger = Var::isFired[i];
    bool done = false;
    bool error = false;
    bool isSame = true;
    ModbusError errorId = ModbusError::NoError;
    mulin::BYTE exception = 0;
    if ((request.kind == WriteRegisters) || (request.kind == ReadRegisters)) {
        Words words{};
        if (request.kind == WriteRegisters) {
            for (int k = 0; k < request.quantity; ++k) {
                words[k] = (request.value < 0) ? getWord(k, i) : static_cast<mulin::WORD>(request.value);
            }
            Mxon::ModbusWriteRegisters &fb = Var::writeRegisters[i];
            fb(trigger, 255, request.start, request.quantity, request.area != 0, client, words, fb.Done, fb.Busy, fb.Error, fb.ErrorID, fb.ExceptionCode);
            done = fb.Done;
            error = fb.Error;
            errorId = fb.ErrorID;
        } else {
            Mxon::ModbusReadRegisters &fb = Var::readRegisters[i];
            read(fb, client, trigger, request.start, request.quantity, words, static_cast<Mxon::ModbusRegisterArea>(request.area));
            for (int k = 0; k < request.quantity; ++k) {
                isSame = isSame && (words[k] == ((request.value < 0) ? getWord(k, i) : static_cast<mulin::WORD>(request.value)));
            }
            done = fb.Done;
            error = fb.Error;
            errorId = fb.ErrorID;
            exception = fb.ExceptionCode;
        }
    } else {
        Bits bits{};
        if (request.kind == WriteBits) {
            for (int k = 0; k < request.quantity; ++k) {
                bits[k] = (request.value < 0) ? getBit(k, i) : (request.value != 0);
            }
            Mxon::ModbusWriteBits &fb = Var::writeBits[i];
            fb(trigger, 255, request.start, request.quantity, request.area != 0, client, bits, fb.Done, fb.Busy, fb.Error, fb.ErrorID, fb.ExceptionCode);
            done = fb.Done;
            error = fb.Error;
            errorId = fb.ErrorID;
        } else {
            Mxon::ModbusReadBits &fb = Var::readBits[i];
            fb(trigger, 255, static_cast<Mxon::ModbusBitArea>(request.area), request.start, request.quantity, client, bits, fb.Done, fb.Busy, fb.Error, fb.ErrorID, fb.ExceptionCode);
            for (int k = 0; k < request.quantity; ++k) {
                isSame = isSame && (bits[k] == ((request.value < 0) ? getBit(k, i) : (request.value != 0)));
            }
            isSame = isSame && !bits[request.quantity];
            done = fb.Done;
            error = fb.Error;
            errorId = fb.ErrorID;
        }
    }
    if (!isFinished(i, done, error)) {
        return;
    }
    Var::counts[i] = static_cast<mulin::DINT>(errorId);
    const bool isRefused = (errorId == ModbusError::ExceptionResponse) && (exception == 2);
    check(i, (request.value == -2) ? isRefused : (done && isSame));
    if ((Var::Results[i] == 0) && (Var::steps[i] == k_requestCount)) {
        Var::Results[i] = 1;
    }
}

} // namespace

mulin_execute_result ModbusTcpTest()
{
    const mulin::LINT now = getTime();
    if (Var::startedAt == 0) {
        Var::startedAt = now;
    }
    const mulin::UINT base = Var::BasePort;
    const mulin::UINT port = static_cast<mulin::UINT>(base + 10u);

    // 1 to 3: three Modbus servers: the test peer, a Qt server, and the MODBUS TCP Server of this device
    runServer(1, Var::Host, port);
    runServer(2, Var::Host, static_cast<mulin::UINT>(base + 11u));
    if (Var::HasServer) {
        runServer(3, "127.0.0.1", 15612);
    } else {
        Var::Results[3] = 2;
    }

    // 4 to 12 run against the test peer, which behaves in a fixed way for each address. 2000 + n returns the number of requests received at 1000 + n
    for (int i = 4; i <= k_caseCount; ++i) {
        runClient(i, Var::Host, port, 300, 1);
    }
    Words words{};
    words[0] = k_untouched;

    // 4: an exception response is not retried and leaves Data unchanged. Error clears when Trigger turns FALSE
    if (Var::Results[4] == 0) {
        Mxon::ModbusReadRegisters &fb = Var::readRegisters[4];
        if (Var::steps[4] < 3) { // watch two more scans with Trigger on
            const bool isEnd = readOnce(4, 1003, 1, words);
            if (isEnd || (Var::steps[4] > 0)) {
                check(4, fb.Error && !fb.Done && (fb.ErrorID == ModbusError::ExceptionResponse) && (fb.ExceptionCode == 2) && (words[0] == k_untouched));
                Var::isFired[4] = (Var::steps[4] < 3);
            }
        } else if (Var::steps[4] == 3) {
            read(fb, Var::clients[4], false, 1003, 1, words);
            check(4, !fb.Error && (fb.ErrorID == ModbusError::NoError) && (fb.ExceptionCode == 0));
        } else if (readOnce(4, 2003, 1, words)) {
            check(4, fb.Done && (words[0] == 1));
            Var::Results[4] = (Var::Results[4] == 0) ? 1 : Var::Results[4];
        }
    }

    // 5: with no response, resend Retries times, then TimedOut. The connection stays in use
    if (Var::Results[5] == 0) {
        if ((Var::steps[5] == 0) && !Var::isFired[5]) {
            Var::marks[5] = now;
        }
        if (readOnce(5, (Var::steps[5] == 0) ? 1000 : 2000, 1, words)) {
            Mxon::ModbusReadRegisters &fb = Var::readRegisters[5];
            if (Var::steps[5] == 0) {
                Var::marks[5] = now - Var::marks[5];
                check(5, (fb.ErrorID == ModbusError::TimedOut) && (Var::marks[5] >= 600) && (Var::marks[5] < 900));
            } else {
                Var::Results[5] = (fb.Done && (words[0] == 2)) ? 1 : -95;
            }
        }
    }

    // 6: drop the late first response (1) and take the response to the resent request (2)
    if ((Var::Results[6] == 0) && readOnce(6, 1002, 1, words)) {
        Var::Results[6] = (Var::readRegisters[6].Done && (words[0] == 2)) ? 1 : -91;
    }

    // 7: a response that arrives one byte at a time
    if ((Var::Results[7] == 0) && readOnce(7, 1005, 5, words)) {
        Var::Results[7] = (Var::readRegisters[7].Done && (words[4] == 4)) ? 1 : -91;
    }

    // 8: a malformed response gives InvalidResponse, and requests work again after reconnecting
    if ((Var::Results[8] == 0) && readOnce(8, (Var::steps[8] == 0) ? 1006 : 20, 1, words)) {
        if (Var::steps[8] == 0) {
            check(8, (Var::readRegisters[8].ErrorID == ModbusError::InvalidResponse) && !Var::clients[8].Connected);
        } else {
            Var::Results[8] = Var::readRegisters[8].Done ? 1 : -95;
        }
    }

    // 9: a response with a wrong byte count gives InvalidResponse and keeps the connection
    words[0] = k_untouched; // a previous test that finished in the same scan may have filled it
    if ((Var::Results[9] == 0) && readOnce(9, (Var::steps[9] == 0) ? 1007 : 2007, 1, words)) {
        if (Var::steps[9] == 0) {
            check(9, (Var::readRegisters[9].ErrorID == ModbusError::InvalidResponse) && (words[0] == k_untouched));
        } else {
            Var::Results[9] = (Var::readRegisters[9].Done && (words[0] == 1)) ? 1 : -95;
        }
    }

    // 10: a disconnection during a request gives NotConnected for the waiting requests too
    if (Var::Results[10] == 0) {
        read(Var::queued[4], Var::clients[10], Var::isFired[10], 20, 1, words);
        if (Var::steps[10] == 0) {
            read(Var::readRegisters[10], Var::clients[10], Var::isFired[10], 1008, 1, words);
            const bool isBoth = (Var::readRegisters[10].Error || Var::readRegisters[10].Done) && (Var::queued[4].Error || Var::queued[4].Done);
            if (isFinished(10, isBoth, false)) {
                // the one called first in this scan goes out first, so queued finishes and readRegisters is cut off
                check(10, Var::queued[4].Done && (Var::readRegisters[10].ErrorID == ModbusError::NotConnected) && !Var::clients[10].Connected);
            }
        } else {
            read(Var::readRegisters[10], Var::clients[10], true, 20, 1, words); // a request made before reconnecting fails at once
            if (Var::steps[10] == 2) {
                Var::Results[10] = (Var::readRegisters[10].ErrorID == ModbusError::NotConnected) ? 1 : -95;
            } else {
                read(Var::readRegisters[10], Var::clients[10], false, 20, 1, words);
                ++Var::steps[10];
            }
        }
    }

    // 11: requests made in the same scan go out in call order. One that is no longer called is dropped after 1 second and the next one goes
    if (Var::Results[11] == 0) {
        words[0] = k_untouched;
        Mxon::ModbusTcpClientLib &client = Var::clients[11];
        if (Var::steps[11] == 0) {
            Var::isFired[11] = Var::isFired[11] || client.Connected;
            bool isAll = true;
            for (int k = 1; k <= 3; ++k) {
                read(Var::queued[k], client, Var::isFired[11], 1010, 1, words);
                isAll = isAll && (Var::queued[k].Done || Var::queued[k].Error);
                if (Var::queued[k].Done && (words[0] != k_untouched)) {
                    if (words[0] != k) {
                        Var::Results[11] = -91;
                    }
                    words[0] = k_untouched;
                    ++Var::counts[11];
                }
            }
            if (isAll) {
                check(11, Var::counts[11] == 3);
                Var::isFired[11] = false;
            }
        } else if (Var::steps[11] == 1) {
            for (int k = 1; k <= 3; ++k) {
                read(Var::queued[k], client, false, 1010, 1, words);
            }
            Var::marks[11] = now;
            ++Var::steps[11];
        } else if (Var::steps[11] == 2) {
            read(Var::queued[1], client, true, 1000, 1, words); // not called after this
            read(Var::queued[2], client, true, 20, 1, words);
            ++Var::steps[11];
        } else if (Var::steps[11] == 3) {
            read(Var::queued[2], client, true, 20, 1, words);
            if (Var::queued[2].Done || Var::queued[2].Error) {
                Var::marks[11] = now - Var::marks[11];
                check(11, Var::queued[2].Done && (Var::marks[11] >= 1000) && (Var::marks[11] < 1300));
            }
        } else {
            read(Var::queued[1], client, true, 1000, 1, words);
            Var::Results[11] = (Var::queued[1].ErrorID == ModbusError::NotCalled) ? 1 : -95;
        }
    }

    // 12: an out-of-range request is not sent and gives InvalidRequest. Done is TRUE for one scan even with a short Trigger
    if (Var::Results[12] == 0) {
        Mxon::ModbusReadRegisters &fb = Var::readRegisters[12];
        Mxon::ModbusTcpClientLib &client = Var::clients[12];
        static const mulin::UINT starts[] = { 0, 0, 65535, 0 };
        static const mulin::UINT quantities[] = { 0, 126, 2, 3 };
        mulin::ARRAY<mulin::WORD, mulin::range<1, 2>> small{};
        if (Var::steps[12] < 4) {
            const int k = Var::steps[12];
            read(fb, client, false, 0, 1, words);
            if (k == 3) {
                read(fb, client, true, starts[k], quantities[k], small);
            } else {
                read(fb, client, true, starts[k], quantities[k], words);
            }
            check(12, fb.Error && !fb.Busy && (fb.ErrorID == ModbusError::InvalidRequest));
        } else if (Var::steps[12] == 4) {
            read(fb, client, false, 20, 1, words);
            if (client.Connected) {
                read(fb, client, true, 20, 1, words);
                check(12, fb.Busy && !fb.Done && !fb.Error);
            }
        } else {
            read(fb, client, false, 20, 1, words);
            Var::counts[12] += fb.Done ? 1 : 0;
            if (!fb.Busy && !fb.Done) {
                Var::Results[12] = (Var::counts[12] == 1) ? 1 : -96;
            }
        }
    }

    bool isDone = true;
    bool isPassed = true;
    for (int i = 1; i <= k_caseCount; ++i) {
        if ((Var::Results[i] == 0) && (now - Var::startedAt > k_limit)) {
            Var::Results[i] = static_cast<mulin::INT>(-1 - Var::steps[i]);
        }
        isDone = isDone && (Var::Results[i] != 0);
        isPassed = isPassed && (Var::Results[i] > 0);
    }
    Var::Passed = isDone && isPassed;
    Var::Done = isDone;
    return MULIN_EXECUTE_CONTINUE;
}
