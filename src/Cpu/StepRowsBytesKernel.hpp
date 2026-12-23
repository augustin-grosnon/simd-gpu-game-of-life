#ifndef CPU_STEPROWSBYTESKERNEL_HPP
#define CPU_STEPROWSBYTESKERNEL_HPP

#include "Cpu/StepRows.hpp"

#include <cstddef>
#include <cstdint>

namespace Life
{

template <int Cells> struct BytesKernel
{
    using Lane [[gnu::vector_size(Cells)]] = std::uint8_t;

    using UnalignedLane [[gnu::vector_size(Cells), gnu::aligned(1), gnu::may_alias]] = std::uint8_t;

    static auto step(
        const Rows& rows
    ) -> void
    {
        const auto stride = rows.stride * static_cast<std::ptrdiff_t>(sizeof(Block));

        const auto cellsPerRow = rows.blocksPerRow * static_cast<int>(sizeof(Block));

        const auto* current = reinterpret_cast<const std::uint8_t*>(rows.current);

        auto* next = reinterpret_cast<std::uint8_t*>(rows.next);

        for (auto y = 0; y < rows.count; ++y)
        {
            for (auto x = 0; x < cellsPerRow; x += Cells)
            {
                *reinterpret_cast<UnalignedLane*>(next + x) = nextLane(current + x, stride);
            }

            current += stride;

            next += stride;
        }
    }

private:

    static auto nextLane(
        const std::uint8_t* current, std::ptrdiff_t stride
    ) -> Lane
    {
        const auto neighbors = load(current - stride - 1) + load(current - stride) +
                               load(current - stride + 1) + load(current - 1) + load(current + 1) +
                               load(current + stride - 1) + load(current + stride) +
                               load(current + stride + 1);

        return reinterpret_cast<Lane>((neighbors | load(current)) == 3) & 1;
    }

    static auto load(
        const std::uint8_t* position
    ) -> Lane
    {
        return *reinterpret_cast<const UnalignedLane*>(position);
    }
};

} // namespace Life

#endif // CPU_STEPROWSBYTESKERNEL_HPP
