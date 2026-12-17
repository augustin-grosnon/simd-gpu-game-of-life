#ifndef CPU_STEPROWS_HPP
#define CPU_STEPROWS_HPP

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

auto stepRows64(const Rows& rows) -> void;

auto stepRowsAvx2(const Rows& rows) -> void;

auto stepRowsAvx512(const Rows& rows) -> void;

} // namespace Life

#endif // CPU_STEPROWS_HPP
