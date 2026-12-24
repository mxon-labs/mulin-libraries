// A table inside the library owns the sockets. An FB instance holds only a slot number and a ticket.
#ifndef MXON_TCPCONNECTION_H
#define MXON_TCPCONNECTION_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "TcpSocket.h"

namespace MXOn {
namespace detail {

class TcpConnection
{
public:
    enum { SendCapacity = 65536 }; // limit on bytes accepted by send() but not yet handed to the system

    TcpConnection();
    ~TcpConnection(); // runs when the library is unloaded, so no socket is left after a download or reset

    // nullptr if the ticket is not the one the slot was opened with, e.g. an instance restored from before a library reload
    static TcpConnection *find(mulin::DINT slot, mulin::UDINT ticket);
    static TcpConnection *open(const char *host, mulin::UINT port, mulin::DINT &slot, mulin::UDINT &ticket, TcpError &error);

    void close(); // frees the slot for other instances
    TcpError update(); // once per scan: completes the connection, sends what is left, detects disconnection

    bool isConnected() const { return m_connected; }
    bool isSending() const { return m_sendBegin != m_sendEnd; }

    bool send(const void *data, std::size_t size); // accepts all of the data or none of it
    std::size_t receive(void *data, std::size_t capacity);

private:
    TcpConnection(const TcpConnection &);
    TcpConnection &operator=(const TcpConnection &);

    TcpError start(std::uint32_t address, mulin::UINT port);
    TcpError finishConnecting();
    void flush();
    void closeHandle();

    std::atomic<std::uint32_t> m_ticket; // 0 if the slot is free
    std::intptr_t m_handle;
    bool m_connected;
    TcpError m_error; // error that occurred between updates, reported by the next update()
    std::vector<char> m_sendBuffer;
    std::size_t m_sendBegin;
    std::size_t m_sendEnd;
};

} // namespace detail
} // namespace MXOn

#endif // MXON_TCPCONNECTION_H
