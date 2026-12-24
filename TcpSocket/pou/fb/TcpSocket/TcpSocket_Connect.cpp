#include "TcpSocket.h"

#include <string>

#include "TcpConnection.h"

namespace MXOn {
mulin::BOOL TcpSocket::Connect(mulin::string_view Host, mulin::UINT Port)
{
    if (detail::TcpConnection::find(this->slot, this->ticket) != nullptr) {
        return false;
    }
    const std::string host = static_cast<std::string>(Host);
    TcpError error = TcpError::NoError;
    const detail::TcpConnection *connection = detail::TcpConnection::open(host.c_str(), Port, this->slot, this->ticket, error);
    this->Error = (connection == nullptr);
    this->ErrorID = error;
    this->Connected = (connection != nullptr) && connection->isConnected();
    this->Connecting = (connection != nullptr) && !connection->isConnected();
    this->Sending = false;
    return connection != nullptr;
}
} // namespace MXOn
