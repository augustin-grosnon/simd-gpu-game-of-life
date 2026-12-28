#ifndef CPU_STEPROWS_HPP
#define CPU_STEPROWS_HPP

#include "Life/CpuKernel.hpp"
#include "Life/Grid.hpp"

#include <cstddef>

namespace Life
{

struct Rows
{
    const Block* current;

    Block* next;

    std::ptrdiff_t stride;

    int blocksPerRow;

    int count;
};

using StepRows = auto (*)(const Rows&) -> void;

[[nodiscard]]
auto stepRowsFor(CpuKernel kernel) -> StepRows;

auto stepRowsBytesBranching(const Rows& rows) -> void;

auto stepRowsBytes(const Rows& rows) -> void;

auto stepRowsBytesAvx2(const Rows& rows) -> void;

auto stepRowsBytesAvx512(const Rows& rows) -> void;

auto stepRows64(const Rows& rows) -> void;

auto stepRowsAvx2(const Rows& rows) -> void;

auto stepRowsAvx512Basic(const Rows& rows) -> void;

auto stepRowsAvx512FunnelShift(const Rows& rows) -> void;

auto stepRowsAvx512TernaryLogic(const Rows& rows) -> void;

auto stepRowsAvx512(const Rows& rows) -> void;

} // namespace Life

#endif // CPU_STEPROWS_HPP
