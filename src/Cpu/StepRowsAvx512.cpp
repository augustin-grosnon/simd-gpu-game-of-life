#include "Cpu/StepRows.hpp"
#include "Cpu/StepRowsBytesKernel.hpp"
#include "Cpu/StepRowsKernel.hpp"

namespace Life
{

auto stepRowsAvx512(
    const Rows& rows
) -> void
{
    Kernel<8, true, true>::step(rows);
}

auto stepRowsAvx512TernaryLogic(
    const Rows& rows
) -> void
{
    Kernel<8, true, false>::step(rows);
}

auto stepRowsAvx512FunnelShift(
    const Rows& rows
) -> void
{
    Kernel<8, false, true>::step(rows);
}

auto stepRowsAvx512Basic(
    const Rows& rows
) -> void
{
    Kernel<8, false, false>::step(rows);
}

auto stepRowsBytesAvx512(
    const Rows& rows
) -> void
{
    BytesKernel<64>::step(rows);
}

} // namespace Life
