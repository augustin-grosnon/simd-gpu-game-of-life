#ifndef CPU_STEPROWSKERNEL_HPP
#define CPU_STEPROWSKERNEL_HPP

#include "Cpu/StepRows.hpp"
#include "Life/Grid.hpp"

#include <cstddef>

#ifdef __AVX512VBMI2__
#include <immintrin.h>
#endif

namespace Life
{

template <int Blocks> struct Kernel
{
    using Lane [[gnu::vector_size(Blocks * sizeof(Block))]] = Block;

    using UnalignedLane
        [[gnu::vector_size(Blocks * sizeof(Block)), gnu::aligned(alignof(Block)), gnu::may_alias]] =
            Block;

    struct Sum
    {
        Lane ones;

        Lane twos;
    };

    static auto step(
        const Rows& rows
    ) -> void
    {
        for (auto y = 0; y < rows.count; ++y)
        {
            const auto* current = rows.current + (y * rows.stride);

            auto* next = rows.next + (y * rows.stride);

            for (auto block = 0; block < rows.blocksPerRow; block += Blocks)
            {
                store(next + block, nextLane(current + block, rows.stride));
            }
        }
    }

private:

    static auto nextLane(
        const Block* current, std::ptrdiff_t stride
    ) -> Lane
    {
        const auto above = sumRow(current - stride);

        const auto below = sumRow(current + stride);

        const auto sides = Sum{left(current) ^ right(current), left(current) & right(current)};

        const auto total = add(above.ones, sides.ones, below.ones);

        const auto outer = above.twos ^ below.twos;

        const auto inner = sides.twos ^ total.twos;

        const auto twoOrThree =
            (outer ^ inner) & ~(above.twos & below.twos) & ~(sides.twos & total.twos);

        return twoOrThree & (total.ones | load(current));
    }

    static auto sumRow(
        const Block* middle
    ) -> Sum
    {
        return add(left(middle), load(middle), right(middle));
    }

    static auto add(
        Lane first, Lane second, Lane third
    ) -> Sum
    {
        const auto half = first ^ second;

        return {half ^ third, (first & second) | (half & third)};
    }

    static auto left(
        const Block* position
    ) -> Lane
    {
#ifdef __AVX512VBMI2__
        if constexpr (Blocks == 8)
        {
            return reinterpret_cast<Lane>(_mm512_shldi_epi64(
                _mm512_loadu_si512(position), _mm512_loadu_si512(position - 1), 1
            ));
        }
#endif

        return (load(position) << 1) | (load(position - 1) >> (Grid::blockWidth - 1));
    }

    static auto right(
        const Block* position
    ) -> Lane
    {
#ifdef __AVX512VBMI2__
        if constexpr (Blocks == 8)
        {
            return reinterpret_cast<Lane>(_mm512_shrdi_epi64(
                _mm512_loadu_si512(position), _mm512_loadu_si512(position + 1), 1
            ));
        }
#endif

        return (load(position) >> 1) | (load(position + 1) << (Grid::blockWidth - 1));
    }

    static auto load(
        const Block* position
    ) -> Lane
    {
        return *reinterpret_cast<const UnalignedLane*>(position);
    }

    static auto store(
        Block* position, Lane value
    ) -> void
    {
        *reinterpret_cast<UnalignedLane*>(position) = value;
    }
};

} // namespace Life

#endif // CPU_STEPROWSKERNEL_HPP
