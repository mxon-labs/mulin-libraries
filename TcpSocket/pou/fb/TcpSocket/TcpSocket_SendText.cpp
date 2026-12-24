#include "TcpSocket.h"

#include "TcpConnection.h"

namespace MXOn {
mulin::BOOL TcpSocket::SendText(mulin::string_view Text)
{
    detail::TcpConnection *connection = detail::TcpConnection::find(this->slot, this->ticket);
    if (connection == nullptr) {
        return false;
    }
    const bool accepted = connection->send(Text.data(), Text.size());
    this->Sending = connection->isSending();
    return accepted;
}
} // namespace MXOn
