// Shared by the four request FBs: take a ticket, wait for its turn, send, and receive the response
#ifndef MXON_MODBUSEXCHANGE_H
#define MXON_MODBUSEXCHANGE_H

#include "Mulin/cpp/types.h"
#include "Dut/Struct/ModbusRequest/ModbusRequest.h"
#include "ModbusTcpClientLib.h"

namespace Mxon {
namespace detail {

const mulin::LINT k_absentTime = 1000; // drop a request whose FB has not been called for this long (ms)

mulin::LINT getTime();

bool begin(ModbusRequest &request, bool trigger); // TRUE on a rising edge. The caller then fills pdu and calls enqueue(), or calls finish()
void enqueue(ModbusRequest &request, ModbusTcpClientLib &client, mulin::USINT unitId);
bool exchange(ModbusRequest &request, ModbusTcpClientLib &client); // TRUE when client.response holds a normal response. The caller reads it and calls finish()
void finish(ModbusRequest &request, ModbusError error);
void report(const ModbusRequest &request, mulin::BOOL_REF done, mulin::BOOL_REF busy, mulin::BOOL_REF error, ModbusError &errorId, mulin::BYTE &exceptionCode);

bool isRangeValid(mulin::UINT start, mulin::UINT quantity, mulin::UINT limit, std::size_t dataSize);
void setWord(mulin::BYTE *bytes, mulin::UINT value); // Modbus is big-endian
mulin::UINT getWord(const mulin::BYTE *bytes);
bool isWriteAccepted(const ModbusRequest &request, const ModbusTcpClientLib &client); // a write response echoes the first 5 bytes of the request

} // namespace detail
} // namespace Mxon

#endif // MXON_MODBUSEXCHANGE_H
