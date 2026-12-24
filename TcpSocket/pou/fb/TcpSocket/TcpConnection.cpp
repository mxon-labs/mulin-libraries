#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <mstcpip.h>
#  pragma comment(lib, "ws2_32.lib")
#else
#  include <arpa/inet.h>
#  include <cerrno>
#  include <fcntl.h>
#  include <netinet/in.h>
#  include <netinet/tcp.h>
#  include <poll.h>
#  include <sys/socket.h>
#  include <unistd.h>
#endif

#include <chrono>
#include <cstring>
#include <new>

#include "TcpConnection.h"

namespace MXOn {
namespace detail {

namespace {

#if defined(_WIN32)
typedef SOCKET native_socket;
typedef int native_size;
const native_socket k_invalidSocket = INVALID_SOCKET;
const int k_sendFlags = 0;

int lastError() { return WSAGetLastError(); }
bool isPending(int error) { return (error == WSAEWOULDBLOCK) || (error == WSAEINPROGRESS); }
void closeNative(native_socket s) { closesocket(s); }

bool startNetwork()
{
    static const bool started = []() {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return started;
}

bool setNonBlocking(native_socket s)
{
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}

TcpError toTcpError(int error)
{
    switch (error) {
    case WSAECONNREFUSED: return TcpError::Refused;
    case WSAETIMEDOUT: return TcpError::TimedOut;
    case WSAENETUNREACH:
    case WSAEHOSTUNREACH:
    case WSAENETDOWN: return TcpError::Unreachable;
    case WSAECONNRESET:
    case WSAECONNABORTED:
    case WSAENETRESET:
    case WSAESHUTDOWN: return TcpError::ConnectionLost;
    case WSAEMFILE:
    case WSAENOBUFS: return TcpError::NoResource;
    case WSAEADDRNOTAVAIL: return TcpError::InvalidAddress;
    default: return TcpError::OtherError;
    }
}

// 1 if the connection attempt has finished (either way), 0 if not. Uses select because WSAPoll in older Windows 10 does not report refused connections
int checkConnecting(native_socket s)
{
    fd_set writable;
    fd_set failed;
    FD_ZERO(&writable);
    FD_ZERO(&failed);
    FD_SET(s, &writable);
    FD_SET(s, &failed);
    timeval zero = { 0, 0 };
    return select(0, nullptr, &writable, &failed, &zero);
}

void setKeepAlive(native_socket s)
{
    tcp_keepalive values = { 1, 10000, 1000 };
    DWORD size = 0;
    WSAIoctl(s, SIO_KEEPALIVE_VALS, &values, sizeof(values), nullptr, 0, &size, nullptr, nullptr);
}
#else
typedef int native_socket;
typedef std::size_t native_size;
const native_socket k_invalidSocket = -1;
const int k_sendFlags = MSG_NOSIGNAL; // keeps the Runtime from getting SIGPIPE when the other side has closed

int lastError() { return errno; }
bool isPending(int error) { return (error == EAGAIN) || (error == EWOULDBLOCK) || (error == EINPROGRESS) || (error == EINTR); }
void closeNative(native_socket s) { ::close(s); }
bool startNetwork() { return true; }

bool setNonBlocking(native_socket s)
{
    const int flags = fcntl(s, F_GETFL, 0);
    return (flags >= 0) && (fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0) && (fcntl(s, F_SETFD, FD_CLOEXEC) == 0);
}

TcpError toTcpError(int error)
{
    switch (error) {
    case ECONNREFUSED: return TcpError::Refused;
    case ETIMEDOUT: return TcpError::TimedOut;
    case ENETUNREACH:
    case EHOSTUNREACH:
    case ENETDOWN: return TcpError::Unreachable;
    case ECONNRESET:
    case ECONNABORTED:
    case EPIPE: return TcpError::ConnectionLost;
    case EMFILE:
    case ENFILE:
    case ENOBUFS:
    case ENOMEM: return TcpError::NoResource;
    case EADDRNOTAVAIL: return TcpError::InvalidAddress;
    default: return TcpError::OtherError;
    }
}

// 1 if the connection attempt has finished (either way), 0 if not. Unlike select, there is no limit on the handle number
int checkConnecting(native_socket s)
{
    pollfd item = { s, POLLOUT, 0 };
    const int ready = poll(&item, 1, 0);
    return ((ready < 0) && (errno == EINTR)) ? 0 : ready;
}

void setKeepAlive(native_socket s)
{
#  ifndef TCP_USER_TIMEOUT
#    define TCP_USER_TIMEOUT 18
#  endif
    const int on = 1;
    const int idle = 10;
    const int interval = 1;
    const int count = 10;
    const unsigned int unacknowledged = 20000;
    setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, &on, sizeof(on));
    setsockopt(s, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
    setsockopt(s, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval));
    setsockopt(s, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count));
    setsockopt(s, IPPROTO_TCP, TCP_USER_TIMEOUT, &unacknowledged, sizeof(unacknowledged));
}
#endif

native_socket toNative(std::intptr_t handle) { return static_cast<native_socket>(handle); }

const int k_slotCount = 256;
TcpConnection g_connections[k_slotCount];

// Tickets change when the library is reloaded, so a leftover instance does not take a new connection for its own
std::uint32_t makeTicket()
{
    static std::atomic<std::uint32_t> next(static_cast<std::uint32_t>(std::chrono::system_clock::now().time_since_epoch().count() / 1000));
    std::uint32_t ticket = 0;
    while (ticket == 0) {
        ticket = ++next;
    }
    return ticket;
}

} // namespace

TcpConnection::TcpConnection() :
    m_ticket(0),
    m_handle(static_cast<std::intptr_t>(k_invalidSocket)),
    m_connected(false),
    m_error(TcpError::NoError),
    m_sendBegin(0),
    m_sendEnd(0)
{
}

TcpConnection::~TcpConnection()
{
    closeHandle();
}

TcpConnection *TcpConnection::find(mulin::DINT slot, mulin::UDINT ticket)
{
    if ((ticket == 0u) || (slot < 0) || (slot >= k_slotCount)) {
        return nullptr;
    }
    TcpConnection &connection = g_connections[slot];
    return (connection.m_ticket.load() == ticket) ? &connection : nullptr;
}

TcpConnection *TcpConnection::open(const char *host, mulin::UINT port, mulin::DINT &slot, mulin::UDINT &ticket, TcpError &error)
{
    if (!startNetwork()) {
        error = TcpError::OtherError;
        return nullptr;
    }
    in_addr address;
    if ((port == 0u) || (inet_pton(AF_INET, host, &address) != 1) || (address.s_addr == 0u)) {
        error = TcpError::InvalidAddress;
        return nullptr;
    }

    const std::uint32_t wanted = makeTicket();
    for (int i = 0; i < k_slotCount; ++i) {
        std::uint32_t free = 0;
        TcpConnection &connection = g_connections[i];
        if (!connection.m_ticket.compare_exchange_strong(free, wanted)) {
            continue; // slot in use (another task may have just taken it)
        }
        error = connection.start(address.s_addr, port);
        if (error != TcpError::NoError) {
            connection.close();
            return nullptr;
        }
        slot = i;
        ticket = wanted;
        return &connection;
    }
    error = TcpError::NoResource;
    return nullptr;
}

TcpError TcpConnection::start(std::uint32_t address, mulin::UINT port)
{
    m_connected = false;
    m_error = TcpError::NoError;
    m_sendBegin = 0;
    m_sendEnd = 0;
    try {
        m_sendBuffer.resize(SendCapacity);
    } catch (const std::bad_alloc &) {
        return TcpError::NoResource;
    }

    const native_socket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == k_invalidSocket) {
        return toTcpError(lastError());
    }
    m_handle = static_cast<std::intptr_t>(s);
    if (!setNonBlocking(s)) {
        return TcpError::OtherError;
    }
    const int on = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *>(&on), sizeof(on));
    setKeepAlive(s); // detects a peer that disappeared silently in about 20 seconds

    sockaddr_in peer;
    std::memset(&peer, 0, sizeof(peer));
    peer.sin_family = AF_INET;
    peer.sin_port = htons(port);
    peer.sin_addr.s_addr = address;
    if (connect(s, reinterpret_cast<const sockaddr *>(&peer), sizeof(peer)) == 0) {
        m_connected = true;
        return TcpError::NoError;
    }
    const int error = lastError();
    return isPending(error) ? TcpError::NoError : toTcpError(error);
}

void TcpConnection::close()
{
    closeHandle();
    m_connected = false;
    m_ticket.store(0);
}

void TcpConnection::closeHandle()
{
    const native_socket s = toNative(m_handle);
    if (s != k_invalidSocket) {
        closeNative(s);
        m_handle = static_cast<std::intptr_t>(k_invalidSocket);
    }
}

TcpError TcpConnection::finishConnecting()
{
    const native_socket s = toNative(m_handle);
    const int ended = checkConnecting(s);
    if (ended < 0) {
        return toTcpError(lastError());
    }
    if (ended == 0) {
        return TcpError::NoError;
    }
    int error = 0;
    socklen_t size = sizeof(error);
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char *>(&error), &size) != 0) {
        return toTcpError(lastError());
    }
    if (error != 0) {
        return toTcpError(error);
    }
    m_connected = true;
    return TcpError::NoError;
}

TcpError TcpConnection::update()
{
    if (m_error != TcpError::NoError) {
        return m_error;
    }
    if (!m_connected) {
        return finishConnecting();
    }
    flush();
    if (m_error != TcpError::NoError) {
        return m_error;
    }
    // Peek only: data that arrived before the disconnection can still be received
    char byte = 0;
    const long got = static_cast<long>(recv(toNative(m_handle), &byte, 1, MSG_PEEK));
    if (got == 0) {
        return TcpError::ConnectionLost;
    }
    if (got < 0) {
        const int error = lastError();
        return isPending(error) ? TcpError::NoError : toTcpError(error);
    }
    return TcpError::NoError;
}

bool TcpConnection::send(const void *data, std::size_t size)
{
    const std::size_t waiting = m_sendEnd - m_sendBegin;
    if (!m_connected || (m_error != TcpError::NoError) || (size == 0u) || (size > SendCapacity - waiting)) {
        return false;
    }
    if (size > SendCapacity - m_sendEnd) {
        std::memmove(&m_sendBuffer[0], &m_sendBuffer[0] + m_sendBegin, waiting);
        m_sendBegin = 0;
        m_sendEnd = waiting;
    }
    std::memcpy(&m_sendBuffer[0] + m_sendEnd, data, size);
    m_sendEnd += size;
    flush();
    return true;
}

void TcpConnection::flush()
{
    while (isSending()) {
        const long sent = static_cast<long>(::send(toNative(m_handle), &m_sendBuffer[0] + m_sendBegin, static_cast<native_size>(m_sendEnd - m_sendBegin), k_sendFlags));
        if (sent < 0) {
            const int error = lastError();
            if (!isPending(error)) {
                m_error = toTcpError(error);
            }
            return;
        }
        m_sendBegin += static_cast<std::size_t>(sent);
    }
    m_sendBegin = 0;
    m_sendEnd = 0;
}

std::size_t TcpConnection::receive(void *data, std::size_t capacity)
{
    if (!m_connected || (capacity == 0u)) {
        return 0u;
    }
    const long got = static_cast<long>(recv(toNative(m_handle), static_cast<char *>(data), static_cast<native_size>(capacity), 0));
    if (got < 0) {
        const int error = lastError();
        if (!isPending(error) && (m_error == TcpError::NoError)) {
            m_error = toTcpError(error);
        }
        return 0u;
    }
    return static_cast<std::size_t>(got); // also 0 when the other side has closed. update() reports the disconnection
}

} // namespace detail
} // namespace MXOn
