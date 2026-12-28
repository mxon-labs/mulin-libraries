#include "ModbusExchange.h"

#include <chrono>
#include <cstdint>
#include <cstring>

namespace MXOn {
namespace detail {
namespace {

enum Step { Idle, Running, Finished };

mulin::ULINT getAddress(const ModbusTcpClientLib &client)
{
    return static_cast<mulin::ULINT>(reinterpret_cast<std::uintptr_t>(&client));
}

bool send(const ModbusRequest &request, ModbusTcpClientLib &client)
{
    ++client.transaction;
    mulin::ARRAY<mulin::BYTE, mulin::range<0, 259>> bytes{};
    setWord(&bytes[0], client.transaction);
    setWord(&bytes[4], static_cast<mulin::UINT>(request.pduLength + 1));
    bytes[6] = static_cast<mulin::BYTE>(request.unit);
    std::memcpy(&bytes[7], &request.pdu[0], static_cast<std::size_t>(request.pduLength));
    return client.tcp.Send(request.pduLength + 7, bytes);
}

void release(ModbusTcpClientLib &client, mulin::LINT now)
{
    ++client.serving;
    client.seenAt = now;
    client.isWaiting = false;
}

} // namespace

mulin::LINT getTime()
{
    using namespace std::chrono;
    return static_cast<mulin::LINT>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void setWord(mulin::BYTE *bytes, mulin::UINT value)
{
    bytes[0] = static_cast<mulin::BYTE>(value >> 8);
    bytes[1] = static_cast<mulin::BYTE>(value & 0xFFu);
}

mulin::UINT getWord(const mulin::BYTE *bytes)
{
    return static_cast<mulin::UINT>((bytes[0] << 8) | bytes[1]);
}

bool isRangeValid(mulin::UINT start, mulin::UINT quantity, mulin::UINT limit, std::size_t dataSize)
{
    return (quantity > 0u) && (quantity <= limit) && (static_cast<mulin::UDINT>(start) + quantity <= 65536u) && (quantity <= dataSize);
}

bool isWriteAccepted(const ModbusRequest &request, const ModbusTcpClientLib &client)
{
    return (client.responseLength == 5) && (std::memcmp(&client.response[0], &request.pdu[0], 5) == 0);
}

bool begin(ModbusRequest &request, bool trigger)
{
    const bool isRising = trigger && !request.lastTrigger;
    request.lastTrigger = trigger;
    if ((request.step == Finished) && (!trigger || isRising)) {
        request.step = Idle;
        request.error = ModbusError::NoError;
        request.exception = 0;
    }
    return isRising && (request.step == Idle);
}

void enqueue(ModbusRequest &request, ModbusTcpClientLib &client, mulin::USINT unitId)
{
    if (!client.isConnected) {
        finish(request, ModbusError::NotConnected);
        return;
    }
    if (client.serving == client.next) {
        client.seenAt = getTime();
    }
    request.ticket = client.next;
    ++client.next;
    request.client = getAddress(client);
    request.unit = unitId;
    request.sentCount = 0;
    request.step = Running;
}

void finish(ModbusRequest &request, ModbusError error)
{
    request.step = Finished;
    request.error = error;
}

bool exchange(ModbusRequest &request, ModbusTcpClientLib &client)
{
    if (request.step != Running) {
        return false;
    }
    const mulin::UDINT ahead = static_cast<mulin::UDINT>(request.ticket - client.serving);
    if ((request.client != getAddress(client)) || (ahead >= static_cast<mulin::UDINT>(client.next - client.serving))) {
        finish(request, client.isConnected ? ModbusError::NotCalled : ModbusError::NotConnected);
        return false;
    }
    if (ahead > 0u) {
        if (!client.isConnected) {
            finish(request, ModbusError::NotConnected);
        }
        return false;
    }

    const mulin::LINT now = getTime();
    client.seenAt = now;
    if ((request.sentCount > 0u) && (client.responseLength > 0)) {
        release(client, now);
        if (client.response[0] == request.pdu[0]) {
            return true;
        }
        const bool isException = (client.responseLength == 2) && (client.response[0] == static_cast<mulin::BYTE>(request.pdu[0] | 0x80u));
        request.exception = isException ? client.response[1] : static_cast<mulin::BYTE>(0);
        finish(request, isException ? ModbusError::ExceptionResponse : ModbusError::InvalidResponse);
        return false;
    }
    if (!client.isConnected) {
        release(client, now);
        finish(request, (client.isBroken && (request.sentCount > 0u)) ? ModbusError::InvalidResponse : ModbusError::NotConnected);
        return false;
    }
    if ((request.sentCount > 0u) && (now - request.sentAt < client.timeout)) {
        return false;
    }
    if (request.sentCount > client.retryCount) {
        release(client, now);
        finish(request, ModbusError::TimedOut);
        return false;
    }
    client.responseLength = 0;
    client.isWaiting = send(request, client); // if there is no room to send, retry after the response timeout
    ++request.sentCount;
    request.sentAt = now;
    return false;
}

void report(const ModbusRequest &request, mulin::BOOL_REF done, mulin::BOOL_REF busy, mulin::BOOL_REF error, ModbusError &errorId, mulin::BYTE &exceptionCode)
{
    done = (request.step == Finished) && (request.error == ModbusError::NoError);
    busy = (request.step == Running);
    error = (request.step == Finished) && (request.error != ModbusError::NoError);
    errorId = request.error;
    exceptionCode = request.exception;
}

} // namespace detail
} // namespace MXOn
