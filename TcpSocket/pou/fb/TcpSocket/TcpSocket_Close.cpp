#include "TcpSocket.h"

#include "TcpConnection.h"

namespace Mxon {
void TcpSocket::Close()
{
    detail::TcpConnection *connection = detail::TcpConnection::find(this->slot, this->ticket);
    if (connection != nullptr) {
        connection->close();
    }
    this->ticket = 0u;
    this->Connecting = false;
    this->Connected = false;
    this->Sending = false;
}
} // namespace Mxon
