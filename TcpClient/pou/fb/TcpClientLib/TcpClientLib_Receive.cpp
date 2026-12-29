#include "TcpClientLib.h"

#include <algorithm>
#include <cstring>

namespace MXOn {
mulin::DINT TcpClientLib::Receive(mulin::bounded_span<mulin::BYTE, 1> Data)
{
    const std::size_t count = std::min(static_cast<std::size_t>(this->frameLen), static_cast<std::size_t>(Data.size()));
    std::memcpy(Data.elements().data(), &this->pending[0], count);
    return static_cast<mulin::DINT>(count);
}
} // namespace MXOn
