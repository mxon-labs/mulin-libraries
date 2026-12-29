#include "ModbusReadRegisters.h"

#include "Pou/Fb/ModbusTcpClientLib/ModbusExchange.h"

namespace Mxon {
void ModbusReadRegisters::execute(mulin::BOOL Trigger, mulin::USINT UnitId, ::Mxon::ModbusRegisterArea Area, mulin::UINT StartAddress, mulin::UINT Quantity, ::Mxon::ModbusTcpClientLib &Client, mulin::bounded_span<mulin::WORD, 1> Data, mulin::BOOL_REF Done, mulin::BOOL_REF Busy, mulin::BOOL_REF Error, ::Mxon::ModbusError &ErrorID, mulin::BYTE &ExceptionCode)
{
    if (detail::begin(this->request, Trigger)) {
        const bool isArea = (Area == ModbusRegisterArea::HoldingRegisters) || (Area == ModbusRegisterArea::InputRegisters);
        if (isArea && detail::isRangeValid(StartAddress, Quantity, 125, Data.size())) {
            this->request.pdu[0] = static_cast<mulin::BYTE>(Area); // the value is the function code
            detail::setWord(&this->request.pdu[1], StartAddress);
            detail::setWord(&this->request.pdu[3], Quantity);
            this->request.pduLength = 5;
            detail::enqueue(this->request, Client, UnitId);
        } else {
            detail::finish(this->request, ModbusError::InvalidRequest);
        }
    }
    if (detail::exchange(this->request, Client)) {
        const mulin::UINT quantity = detail::getWord(&this->request.pdu[3]);
        const mulin::DINT size = quantity * 2;
        const bool isGood = (Client.responseLength == size + 2) && (Client.response[1] == size) && (Data.size() >= quantity);
        if (isGood) {
            auto values = Data.elements();
            for (mulin::UINT i = 0; i < quantity; ++i) {
                values[i] = static_cast<mulin::WORD>(detail::getWord(&Client.response[2 + i * 2]));
            }
        }
        detail::finish(this->request, isGood ? ModbusError::NoError : ModbusError::InvalidResponse);
    }
    detail::report(this->request, Done, Busy, Error, ErrorID, ExceptionCode);
}
} // namespace Mxon
