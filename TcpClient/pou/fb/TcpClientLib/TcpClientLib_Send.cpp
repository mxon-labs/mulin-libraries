#include "TcpClientLib.h"

namespace MXOn {
mulin::BOOL TcpClientLib::Send(mulin::DINT Length, mulin::bounded_span<mulin::BYTE, 1> Data)
{
    const mulin::BOOL accepted = this->tcp.Send(Length, Data);
    this->Sending = this->tcp.Sending;
    return accepted;
}
} // namespace MXOn
