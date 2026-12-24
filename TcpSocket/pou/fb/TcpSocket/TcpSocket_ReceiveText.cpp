#include "TcpSocket.h"

#include <algorithm>

#include "TcpConnection.h"

namespace MXOn {
mulin::DINT TcpSocket::ReceiveText(mulin::STRING_REF Text)
{
    Text.clear();
    detail::TcpConnection *connection = detail::TcpConnection::find(this->slot, this->ticket);
    if ((connection == nullptr) || (Text.capacity() == 0u)) {
        return 0;
    }
    char bytes[256];
    const std::size_t got = connection->receive(bytes, std::min<std::size_t>(sizeof(bytes), Text.capacity()) - 1u);
    mulin::DINT length = 0;
    for (std::size_t i = 0; i < got; ++i) {
        if (bytes[i] != '\0') { // a string ends at 0x00, so copying it would hide the rest
            Text.data()[length] = static_cast<mulin::CHAR>(bytes[i]);
            ++length;
        }
    }
    return length;
}
} // namespace MXOn
