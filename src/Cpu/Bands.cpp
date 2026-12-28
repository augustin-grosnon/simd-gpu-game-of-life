#include "Cpu/Bands.hpp"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <ranges>
#include <vector>

namespace Life
{

auto equalBands(
    int height, int bandCount
) -> std::vector<int>
{
    std::vector<int> borders;

    for (auto band = 0; band <= bandCount; ++band)
    {
        borders.push_back(height * band / bandCount);
    }

    return borders;
}

auto bandsBySpeed(
    int height, int smallestBand, const std::vector<double>& speeds
) -> std::vector<int>
{
    std::vector<std::size_t> slowestFirst(speeds.size());

    std::ranges::iota(slowestFirst, std::size_t{});

    std::ranges::sort(slowestFirst, {}, [&](std::size_t band) -> double {
        return speeds.at(band);
    });

    std::vector<int> borders(speeds.size() + 1);

    auto rowsLeft = height;

    auto speedLeft = std::accumulate(speeds.begin(), speeds.end(), 0.0);

    for (const auto band : slowestFirst | std::views::take(speeds.size() - 1))
    {
        const auto rows =
            std::max(smallestBand, static_cast<int>(rowsLeft * speeds.at(band) / speedLeft));

        borders.at(band + 1) = rows;

        rowsLeft -= rows;

        speedLeft -= speeds.at(band);
    }

    borders.at(slowestFirst.back() + 1) = rowsLeft;

    std::partial_sum(borders.begin(), borders.end(), borders.begin());

    return borders;
}

} // namespace Life
