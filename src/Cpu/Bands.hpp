#ifndef CPU_BANDS_HPP
#define CPU_BANDS_HPP

#include <vector>

namespace Life
{

[[nodiscard]]
auto equalBands(int height, int bandCount) -> std::vector<int>;

[[nodiscard]]
auto bandsBySpeed(int height, int smallestBand, const std::vector<double>& speeds)
    -> std::vector<int>;

} // namespace Life

#endif // CPU_BANDS_HPP
