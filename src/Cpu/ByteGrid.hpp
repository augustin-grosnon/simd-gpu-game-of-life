#ifndef CPU_BYTEGRID_HPP
#define CPU_BYTEGRID_HPP

#include "Life/Grid.hpp"

namespace Life
{

// * the returned grid is 8 times wider, and each of its bytes holds one cell.
[[nodiscard]]
auto toBytes(const Grid& bits) -> Grid;

[[nodiscard]]
auto toBits(const Grid& bytes) -> Grid;

} // namespace Life

#endif // CPU_BYTEGRID_HPP
