#include "Cpu/StepRows.hpp"
#include "Cpu/StepRowsKernel.hpp"

namespace Life
{

auto stepRows64(
    const Rows& rows
) -> void
{
    Kernel<1>::step(rows);
}

} // namespace Life
