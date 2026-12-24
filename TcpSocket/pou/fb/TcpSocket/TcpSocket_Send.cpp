#include "TcpSocket.h"

#include "TcpConnection.h"

namespace MXOn {
mulin::BOOL TcpSocket::Send(mulin::DINT Length, mulin::bounded_span<mulin::BYTE, 1> Data)
{
    detail::TcpConnection *connection = detail::TcpConnection::find(this->slot, this->ticket);
    if ((connection == nullptr) || (Length <= 0) || (static_cast<std::size_t>(Length) > Data.size())) {
        return false;
    }
    const bool accepted = connection->send(Data.elements().data(), static_cast<std::size_t>(Length));
    this->Sending = connection->isSending();
    return accepted;
}
} // namespace MXOn
