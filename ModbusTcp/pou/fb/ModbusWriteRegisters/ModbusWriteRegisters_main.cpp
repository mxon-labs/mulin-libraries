#include "ModbusWriteRegisters.h"

#include "Pou/Fb/ModbusTcpClientLib/ModbusExchange.h"

namespace Mxon {
void ModbusWriteRegisters::execute(mulin::BOOL Trigger, mulin::USINT UnitId, mulin::UINT StartAddress, mulin::UINT Quantity, mulin::BOOL ForceMultiple, ::Mxon::ModbusTcpClientLib &Client, mulin::bounded_span<mulin::WORD, 1> Data, mulin::BOOL_REF Done, mulin::BOOL_REF Busy, mulin::BOOL_REF Error, ::Mxon::ModbusError &ErrorID, mulin::BYTE &ExceptionCode)
{
    if (detail::begin(this->request, Trigger)) {
        if (detail::isRangeValid(StartAddress, Quantity, 123, Data.size())) {
            const auto values = Data.elements();
            detail::setWord(&this->request.pdu[1], StartAddress);
            if ((Quantity == 1u) && !ForceMultiple) {
                this->request.pdu[0] = 6;
                detail::setWord(&this->request.pdu[3], static_cast<mulin::UINT>(values[0]));
                this->request.pduLength = 5;
            } else {
                const mulin::DINT size = Quantity * 2;
                this->request.pdu[0] = 16;
                detail::setWord(&this->request.pdu[3], Quantity);
                this->request.pdu[5] = static_cast<mulin::BYTE>(size);
                for (mulin::UINT i = 0; i < Quantity; ++i) {
                    detail::setWord(&this->request.pdu[6 + i * 2], static_cast<mulin::UINT>(values[i]));
                }
                this->request.pduLength = size + 6;
            }
            detail::enqueue(this->request, Client, UnitId);
        } else {
            detail::finish(this->request, ModbusError::InvalidRequest);
        }
    }
    if (detail::exchange(this->request, Client)) {
        detail::finish(this->request, detail::isWriteAccepted(this->request, Client) ? ModbusError::NoError : ModbusError::InvalidResponse);
    }
    detail::report(this->request, Done, Busy, Error, ErrorID, ExceptionCode);
}
} // namespace Mxon
