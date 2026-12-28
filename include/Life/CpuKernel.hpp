#ifndef LIFE_CPUKERNEL_HPP
#define LIFE_CPUKERNEL_HPP

#include <cstdint>

namespace Life
{

enum class CpuKernel : std::uint8_t
{
    BytesBranching,
    Bytes,
    BytesAvx2,
    BytesAvx512,
    Bits64,
    BitsAvx2,
    BitsAvx512Basic,
    BitsAvx512FunnelShift,
    BitsAvx512TernaryLogic,
    BitsAvx512
};

[[nodiscard]]
auto isSupported(CpuKernel kernel) -> bool;

[[nodiscard]]
auto fastestKernel() -> CpuKernel;

} // namespace Life

#endif // LIFE_CPUKERNEL_HPP
