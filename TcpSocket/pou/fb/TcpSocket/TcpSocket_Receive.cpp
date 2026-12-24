#include "TcpSocket.h"

#include "TcpConnection.h"

namespace MXOn {
mulin::DINT TcpSocket::Receive(mulin::bounded_span<mulin::BYTE, 1> Data)
{
    detail::TcpConnection *connection = detail::TcpConnection::find(this->slot, this->ticket);
    return (connection == nullptr) ? 0 : static_cast<mulin::DINT>(connection->receive(Data.elements().data(), Data.size()));
}
} // namespace MXOn
