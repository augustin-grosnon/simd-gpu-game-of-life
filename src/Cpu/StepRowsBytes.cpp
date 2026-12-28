#include "Cpu/StepRows.hpp"
#include "Life/Grid.hpp"

#include <cstddef>
#include <cstdint>

namespace Life
{

namespace
{

auto countNeighbors(
    const std::uint8_t* cell, std::ptrdiff_t stride
) -> int
{
    return cell[-stride - 1] + cell[-stride] + cell[-stride + 1] + cell[-1] + cell[1] +
           cell[stride - 1] + cell[stride] + cell[stride + 1];
}

template <typename NextCell>
auto stepCells(
    const Rows& rows, NextCell nextCell
) -> void
{
    const auto stride = rows.stride * static_cast<std::ptrdiff_t>(sizeof(Block));

    const auto cellsPerRow = rows.blocksPerRow * static_cast<int>(sizeof(Block));

    const auto* current = reinterpret_cast<const std::uint8_t*>(rows.current);

    auto* next = reinterpret_cast<std::uint8_t*>(rows.next);

    for (auto y = 0; y < rows.count; ++y)
    {
        for (auto x = 0; x < cellsPerRow; ++x)
        {
            nextCell(current[x], countNeighbors(current + x, stride), next[x]);
        }

        current += stride;

        next += stride;
    }
}

} // namespace

auto stepRowsBytesBranching(
    const Rows& rows
) -> void
{
    stepCells(rows, [](std::uint8_t cell, int neighbors, std::uint8_t& next) -> void {
        if (neighbors == 3)
        {
            next = 1;
        }
        else if (neighbors == 2)
        {
            next = cell;
        }
        else
        {
            next = 0;
        }
    });
}

auto stepRowsBytes(
    const Rows& rows
) -> void
{
    stepCells(rows, [](std::uint8_t cell, int neighbors, std::uint8_t& next) -> void {
        next = static_cast<std::uint8_t>((neighbors | cell) == 3);
    });
}

} // namespace Life
