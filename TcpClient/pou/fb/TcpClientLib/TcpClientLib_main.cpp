#include "TcpClientLib.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace Mxon {
namespace {

const mulin::DINT k_maxFrame = 4096; // size of pending
const mulin::LINT k_staleTime = 10000; // data already received is stale if the FB was not called for this long (ms), e.g. while the PLC was stopped

mulin::LINT getTime()
{
    using namespace std::chrono;
    return static_cast<mulin::LINT>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

bool isSettingValid(TcpFrameMode mode, const mulin::STRING<256> &terminator, mulin::UINT length)
{
    if (mode == TcpFrameMode::ToTerminator) {
        return !terminator.empty();
    }
    return (mode != TcpFrameMode::FixedLength) || ((length > 0u) && (length <= k_maxFrame));
}

// Finds one complete message at the front. length excludes the terminator, end is the position after it
bool findFrame(const mulin::BYTE *bytes, mulin::DINT count, TcpFrameMode mode, const mulin::STRING<256> &terminator, mulin::UINT frameLength,
               mulin::DINT &length, mulin::DINT &end)
{
    if (count <= 0) {
        return false;
    }
    length = count;
    end = count;
    if (mode == TcpFrameMode::FixedLength) {
        length = frameLength;
        end = frameLength;
        return count >= length;
    }
    if (mode == TcpFrameMode::ToTerminator) {
        const char *mark = terminator.data();
        const mulin::BYTE *found = std::search(bytes, bytes + count, mark, mark + terminator.size(),
                                               [](mulin::BYTE a, char b) { return static_cast<unsigned char>(a) == static_cast<unsigned char>(b); });
        if (found != bytes + count) {
            length = static_cast<mulin::DINT>(found - bytes);
            end = length + static_cast<mulin::DINT>(terminator.size());
            return true;
        }
        return count == k_maxFrame; // no room left to wait for the terminator
    }
    return true;
}

} // namespace

void TcpClientLib::execute(mulin::BOOL Enable, const mulin::STRING<256> &Host, mulin::UINT Port, mulin::TIME ConnectTimeout, mulin::TIME ReconnectTime, mulin::BOOL TxTrigger, const mulin::STRING<256> &TxText, ::Mxon::TcpFrameMode FrameMode, const mulin::STRING<256> &Terminator, mulin::UINT FrameLength, mulin::BOOL_REF Connected, mulin::BOOL_REF Sending, mulin::BOOL_REF TxDone, mulin::BOOL_REF Error, ::Mxon::TcpError &ErrorID, mulin::BOOL_REF NewData, mulin::STRING<256> &RxText, mulin::DINT &RxLength)
{
    const mulin::LINT now = getTime();
    mulin::BYTE *bytes = &this->pending[0];
    const bool isValid = isSettingValid(FrameMode, Terminator, FrameLength);

    // Remove the message delivered in the last scan
    if (this->frameEnd > 0) {
        this->pendingLength -= this->frameEnd;
        std::memmove(bytes, bytes + this->frameEnd, static_cast<std::size_t>(this->pendingLength));
    }
    this->frameLen = 0;
    this->frameEnd = 0;

    this->tcp(this->tcp.Connecting, this->tcp.Connected, this->tcp.Sending, this->tcp.Error, this->tcp.ErrorID);

    const bool isStale = (this->calledAt != 0) && ((now < this->calledAt) || (now - this->calledAt > k_staleTime));
    const bool isMoved = (Port != this->openPort) || (Host != this->openHost);
    this->calledAt = now;
    if (!Enable || isStale || isMoved) {
        this->tcp.Close();
        this->isOpen = false;
        this->isWaiting = false;
        this->lastError = TcpError::NoError;
        this->pendingLength = 0;
    }

    if (this->isOpen) {
        if (this->tcp.Connected) {
            this->lastError = TcpError::NoError;
        } else if (!this->tcp.Connecting) {
            this->lastError = this->tcp.ErrorID;
            this->isOpen = false;
        } else if ((ConnectTimeout > 0) && (now - this->openedAt >= ConnectTimeout)) {
            this->tcp.Close();
            this->lastError = TcpError::TimedOut;
            this->isOpen = false;
        }
        if (!this->isOpen) {
            this->isWaiting = true;
            this->failedAt = now;
        }
    }

    // Reconnect after delivering every message that arrived before the disconnection
    mulin::DINT length = 0;
    mulin::DINT end = 0;
    const bool hasRest = isValid && !this->isOpen && findFrame(bytes, this->pendingLength, FrameMode, Terminator, FrameLength, length, end);
    if (Enable && !this->isOpen && !hasRest && (!this->isWaiting || (now - this->failedAt >= ReconnectTime))) {
        this->pendingLength = 0;
        this->openHost = Host;
        this->openPort = Port;
        this->openedAt = now;
        this->isOpen = this->tcp.Connect(Host, Port);
        if (!this->isOpen) {
            this->lastError = this->tcp.ErrorID;
            this->isWaiting = true;
            this->failedAt = now;
        }
    }

    if (TxTrigger && !this->lastTrigger && this->tcp.Connected) {
        if (this->tcp.SendText(TxText)) {
            this->isTextSending = true;
        }
    }
    this->lastTrigger = TxTrigger;

    if (isValid && this->tcp.Connected && (this->pendingLength < k_maxFrame)) {
        const mulin_bounded_span room = { bytes + this->pendingLength, { 0 }, { k_maxFrame - this->pendingLength - 1 } };
        this->pendingLength += this->tcp.Receive(mulin::bounded_span<mulin::BYTE, 1>(room));
    }

    const bool hasFrame = isValid && findFrame(bytes, this->pendingLength, FrameMode, Terminator, FrameLength, length, end);
    if (hasFrame) {
        this->frameLen = length;
        this->frameEnd = end;
        RxLength = length;
        RxText.clear();
        mulin::UDINT size = 0;
        for (mulin::DINT i = 0; (i < length) && (size + 1u < RxText.capacity()); ++i) {
            if (bytes[i] != 0u) { // a string ends at 0x00, so copying it would hide the rest
                RxText[size] = static_cast<mulin::CHAR>(bytes[i]);
                ++size;
            }
        }
    }

    NewData = hasFrame;
    Connected = this->tcp.Connected;
    Sending = this->tcp.Sending;
    TxDone = this->isTextSending && this->tcp.Connected && !this->tcp.Sending;
    if (TxDone || !this->tcp.Connected) {
        this->isTextSending = false;
    }
    const TcpError error = (Enable && !isValid) ? TcpError::InvalidSetting : this->lastError;
    Error = (error != TcpError::NoError);
    ErrorID = error;
}
} // namespace Mxon
