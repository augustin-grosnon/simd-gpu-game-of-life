#include "Life/CpuKernel.hpp"

#include "Cpu/StepRows.hpp"

#include <cstdint>

#ifdef __x86_64__
#include <cpuid.h>
#endif

namespace Life
{

namespace
{

enum class Simd : std::uint8_t
{
    None,
    Avx2,
    Avx512
};

auto requiredSimd(
    CpuKernel kernel
) -> Simd
{
    switch (kernel)
    {
    case CpuKernel::BytesBranching:
    case CpuKernel::Bytes:
    case CpuKernel::Bits64:
        return Simd::None;

    case CpuKernel::BytesAvx2:
    case CpuKernel::BitsAvx2:
        return Simd::Avx2;

    case CpuKernel::BytesAvx512:
    case CpuKernel::BitsAvx512Basic:
    case CpuKernel::BitsAvx512FunnelShift:
    case CpuKernel::BitsAvx512TernaryLogic:
    case CpuKernel::BitsAvx512:
        break;
    }

    return Simd::Avx512;
}

auto hasSimd(
    Simd simd
) -> bool
{
#ifdef __x86_64__
    if (simd == Simd::None)
    {
        return true;
    }

    unsigned eax = 0;
    unsigned ebx = 0;
    unsigned ecx = 0;
    unsigned edx = 0;

    if (__get_cpuid_max(0, nullptr) < 7)
    {
        return false;
    }

    __get_cpuid(1, &eax, &ebx, &ecx, &edx);

    constexpr unsigned osxsave = 1U << 27;
    constexpr unsigned avx = 1U << 28;

    if ((ecx & osxsave) == 0 || (ecx & avx) == 0)
    {
        return false;
    }

    // NOLINTBEGIN(misc-const-correctness)
    unsigned xcrLow = 0;
    unsigned xcrHigh = 0;
    __asm__ volatile("xgetbv" : "=a"(xcrLow), "=d"(xcrHigh) : "c"(0));
    // NOLINTEND(misc-const-correctness)

    constexpr unsigned avxState = 0x6;
    constexpr unsigned avx512State = 0xE6;

    constexpr unsigned avx2 = 1U << 5;
    constexpr unsigned avx512f = 1U << 16;
    constexpr unsigned avx512bw = 1U << 30;
    constexpr unsigned avx512vbmi2 = 1U << 6;

    __get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx);

    switch (simd)
    {
    case Simd::Avx512:
        return (xcrLow & avx512State) == avx512State && (ebx & avx512f) != 0 &&
               (ebx & avx512bw) != 0 && (ecx & avx512vbmi2) != 0;

    case Simd::Avx2:
        return (xcrLow & avxState) == avxState && (ebx & avx2) != 0;

    case Simd::None:
        break;
    }
#endif

    return simd == Simd::None;
}

} // namespace

auto isSupported(
    CpuKernel kernel
) -> bool
{
    return hasSimd(requiredSimd(kernel));
}

auto fastestKernel() -> CpuKernel
{
    for (const auto kernel : {CpuKernel::BitsAvx512, CpuKernel::BitsAvx2})
    {
        if (isSupported(kernel))
        {
            return kernel;
        }
    }

    return CpuKernel::Bits64;
}

auto stepRowsFor(
    CpuKernel kernel
) -> StepRows
{
    switch (kernel)
    {
    case CpuKernel::BytesBranching:
        return stepRowsBytesBranching;

    case CpuKernel::Bytes:
        return stepRowsBytes;

#ifdef __x86_64__
    case CpuKernel::BytesAvx2:
        return stepRowsBytesAvx2;

    case CpuKernel::BytesAvx512:
        return stepRowsBytesAvx512;

    case CpuKernel::BitsAvx2:
        return stepRowsAvx2;

    case CpuKernel::BitsAvx512Basic:
        return stepRowsAvx512Basic;

    case CpuKernel::BitsAvx512FunnelShift:
        return stepRowsAvx512FunnelShift;

    case CpuKernel::BitsAvx512TernaryLogic:
        return stepRowsAvx512TernaryLogic;

    case CpuKernel::BitsAvx512:
        return stepRowsAvx512;
#endif

    default:
        return stepRows64;
    }
}

} // namespace Life
