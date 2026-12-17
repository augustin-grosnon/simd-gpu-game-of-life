#include "Cpu/StepRows.hpp"
#include "Cpu/StepRowsKernel.hpp"

namespace Life
{

auto stepRowsAvx512(
    const Rows& rows
) -> void
{
    Kernel<8>::step(rows);
}

} // namespace Life
