#include "Cpu/StepRows.hpp"
#include "Cpu/StepRowsBytesKernel.hpp"
#include "Cpu/StepRowsKernel.hpp"

namespace Life
{

auto stepRowsAvx2(
    const Rows& rows
) -> void
{
    Kernel<4>::step(rows);
}

auto stepRowsBytesAvx2(
    const Rows& rows
) -> void
{
    BytesKernel<32>::step(rows);
}

} // namespace Life
