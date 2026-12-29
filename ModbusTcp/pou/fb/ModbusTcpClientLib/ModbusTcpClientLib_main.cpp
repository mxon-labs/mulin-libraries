#include "ModbusTcpClientLib.h"

#include <cstring>

#include "ModbusExchange.h"

namespace Mxon {
void ModbusTcpClientLib::execute(mulin::BOOL Enable, const mulin::STRING<256> &Host, mulin::UINT Port, mulin::TIME ConnectTimeout, mulin::TIME ReconnectTime, mulin::TIME ResponseTimeout, mulin::UINT Retries, mulin::BOOL_REF Connected, mulin::BOOL_REF Error, ::Mxon::TcpError &ErrorID)
{
    const mulin::LINT now = detail::getTime();
    if ((this->calledAt != 0) && (now - this->calledAt > detail::k_absentTime)) { // running again after a stop; the request FBs were stopped too
        this->seenAt = now;
    }
    this->calledAt = now;
    this->timeout = (ResponseTimeout > 0) ? static_cast<mulin::LINT>(ResponseTimeout) : 1000;
    this->retryCount = Retries;

    // all request FBs have seen the disconnection of the last scan
    if (!this->isConnected) {
        this->serving = this->next;
        this->isWaiting = false;
    }
    if ((this->serving != this->next) && (now - this->seenAt > detail::k_absentTime)) {
        ++this->serving;
        this->seenAt = now;
        this->isWaiting = false;
    }

    this->isBroken = false;
    this->tcp(Enable, Host, Port, ConnectTimeout, ReconnectTime, false, "", TcpFrameMode::Stream, "", 1, this->tcp.Connected, this->tcp.Sending, this->tcp.TxDone,
              this->tcp.Error, this->tcp.ErrorID, this->tcp.NewData, this->tcp.RxText, this->tcp.RxLength);

    mulin::ARRAY<mulin::BYTE, mulin::range<0, 4095>> bytes;
    const mulin::DINT count = this->tcp.Receive(bytes);
    for (mulin::DINT i = 0; (i < count) && !this->isBroken; ++i) {
        this->rx[this->rxLength] = bytes[i];
        ++this->rxLength;
        if (this->rxLength < 7) {
            continue;
        }
        const mulin::DINT length = detail::getWord(&this->rx[4]); // counted from the unit identifier
        this->isBroken = (detail::getWord(&this->rx[2]) != 0u) || (length < 3) || (length > 254);
        if (!this->isBroken && (this->rxLength == length + 6)) {
            if (this->isWaiting && (detail::getWord(&this->rx[0]) == this->transaction)) { // a late response to an older request has a different number
                this->responseLength = length - 1;
                std::memcpy(&this->response[0], &this->rx[7], static_cast<std::size_t>(this->responseLength));
                this->isWaiting = false;
            }
            this->rxLength = 0;
        }
    }
    if (this->isBroken) { // the start of the next response cannot be found, so reconnect
        this->tcp(false, Host, Port, ConnectTimeout, ReconnectTime, false, "", TcpFrameMode::Stream, "", 1, this->tcp.Connected, this->tcp.Sending, this->tcp.TxDone,
                  this->tcp.Error, this->tcp.ErrorID, this->tcp.NewData, this->tcp.RxText, this->tcp.RxLength);
    }
    this->isConnected = this->tcp.Connected;
    if (!this->isConnected) {
        this->rxLength = 0;
    }

    Connected = this->tcp.Connected;
    Error = this->tcp.Error;
    ErrorID = this->tcp.ErrorID;
}
} // namespace Mxon
