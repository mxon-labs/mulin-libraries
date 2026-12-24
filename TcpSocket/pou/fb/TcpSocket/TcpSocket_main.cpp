#include "TcpSocket.h"

#include "TcpConnection.h"

namespace MXOn {
void TcpSocket::execute(mulin::BOOL_REF Connecting, mulin::BOOL_REF Connected, mulin::BOOL_REF Sending, mulin::BOOL_REF Error, ::MXOn::TcpError &ErrorID)
{
    detail::TcpConnection *connection = detail::TcpConnection::find(this->slot, this->ticket);
    TcpError error = TcpError::NoError;
    if (connection != nullptr) {
        error = connection->update();
        if (error != TcpError::NoError) {
            connection->close();
            connection = nullptr;
        }
    } else if (this->ticket != 0u) {
        error = TcpError::ConnectionLost; // the socket was closed when the library was reloaded
    }

    if (error != TcpError::NoError) {
        this->ticket = 0u;
        Error = true;
        ErrorID = error;
    }
    Connected = (connection != nullptr) && connection->isConnected();
    Connecting = (connection != nullptr) && !connection->isConnected();
    Sending = (connection != nullptr) && connection->isSending();
}
} // namespace MXOn
