#include "Life/CpuEngine.hpp"

#include "Cpu/ByteGrid.hpp"
#include "Cpu/StepRows.hpp"
#include "Life/CpuKernel.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"

#include <algorithm>
#include <barrier>
#include <chrono>
#include <cstddef>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace Life
{

namespace
{

auto usesBytes(
    CpuKernel kernel
) -> bool
{
    return kernel <= CpuKernel::BytesAvx512;
}

auto stored(
    const Grid& grid, CpuKernel kernel
) -> Grid
{
    return usesBytes(kernel) ? toBytes(grid) : grid;
}

} // namespace

auto allCoreOptions(
    CpuKernel kernel
) -> CpuOptions
{
    const auto cores = physicalCores();

    return {
        .kernel = kernel,
        .threadCount = static_cast<int>(cores.size()),
        .sizesBandsBySpeed = std::ranges::any_of(cores, &Core::isEfficiency),
    };
}

CpuEngine::CpuEngine(
    const Grid& grid, const CpuOptions& options
)
    : options_(options)
    , cores_(physicalCores())
{
    if (!isSupported(options.kernel))
    {
        throw std::invalid_argument("This CPU does not support the requested instructions");
    }

    if (options.threadCount < 1 || options.generationsPerPass < 1 || options.rowsPerTile < 1)
    {
        throw std::invalid_argument("The CPU engine options must be positive");
    }

    load(grid);
}

auto CpuEngine::load(
    const Grid& grid
) -> void
{
    const auto start = stored(grid, options_.kernel);

    grids_ = {start, start};

    current_ = 0;
}

auto CpuEngine::bandBorders(
    int bandCount
) const -> std::vector<int>
{
    const auto height = grids_.front().height();

    std::vector<int> borders;

    if (std::cmp_not_equal(bandSpeeds_.size(), bandCount))
    {
        for (auto band = 0; band <= bandCount; ++band)
        {
            borders.push_back(height * band / bandCount);
        }

        return borders;
    }

    const auto total = std::accumulate(bandSpeeds_.begin(), bandSpeeds_.end(), 0.0);

    auto sum = 0.0;

    for (const auto speed : bandSpeeds_)
    {
        borders.push_back(static_cast<int>(height * sum / total));

        sum += speed;
    }

    borders.push_back(height);

    return borders;
}

auto CpuEngine::updateBandSpeeds(
    const std::vector<int>& borders, const std::vector<double>& busySeconds
) -> void
{
    std::vector<double> speeds;

    for (auto band = std::size_t{}; band < busySeconds.size(); ++band)
    {
        const auto rows = borders.at(band + 1) - borders.at(band);

        if (rows == 0 || busySeconds.at(band) <= 0)
        {
            return;
        }

        speeds.push_back(rows / busySeconds.at(band));
    }

    const auto fastest = std::ranges::max(speeds);

    for (auto& speed : speeds)
    {
        speed /= fastest;
    }

    if (bandSpeeds_.size() == speeds.size())
    {
        for (auto band = std::size_t{}; band < speeds.size(); ++band)
        {
            speeds.at(band) = std::midpoint(speeds.at(band), bandSpeeds_.at(band));
        }
    }

    bandSpeeds_ = std::move(speeds);
}

auto CpuEngine::advance(
    int generations
) -> void
{
    const auto stepRows = stepRowsFor(options_.kernel);

    const auto height = grids_.front().height();

    const auto threadCount = std::min(options_.threadCount, height);

    const auto rowsPerTile = options_.rowsPerTile;

    const auto borders = bandBorders(threadCount);

    auto smallestBand = height;

    for (auto band = std::size_t{1}; band < borders.size(); ++band)
    {
        smallestBand = std::min(smallestBand, borders.at(band) - borders.at(band - 1));
    }

    const auto generationsPerPass = std::clamp(smallestBand / 2, 1, options_.generationsPerPass);

    std::vector<double> busySeconds(static_cast<std::size_t>(threadCount));

    std::barrier phaseDone(threadCount);

    const auto step = [&](int generation, int first, int last) -> void {
        if (first >= last)
        {
            return;
        }

        const auto source = (current_ + static_cast<std::size_t>(generation)) % 2;

        const auto& current = grids_.at(source);

        stepRows({
            .current = current.row(first),
            .next = grids_.at(1 - source).row(first),
            .stride = current.stride(),
            .blocksPerRow = current.blocksPerRow(),
            .count = last - first,
        });
    };

    const auto run = [&](int thread) -> void {
        if (options_.isPinned)
        {
            pinCurrentThread(cores_.at(static_cast<std::size_t>(thread) % cores_.size()).processor);
        }

        const auto first = borders.at(static_cast<std::size_t>(thread));

        const auto last = borders.at(static_cast<std::size_t>(thread) + 1);

        const auto hasBandAbove = thread > 0;

        const auto hasBandBelow = thread < threadCount - 1;

        auto busy = std::chrono::steady_clock::duration{};

        const auto timed = [&](const auto& work) -> void {
            if (!options_.sizesBandsBySpeed)
            {
                work();

                return;
            }

            const auto begin = std::chrono::steady_clock::now();

            work();

            busy += std::chrono::steady_clock::now() - begin;
        };

        for (auto start = 0; start < generations; start += generationsPerPass)
        {
            const auto count = std::min(generationsPerPass, generations - start);

            timed([&] -> void {
                for (auto y = first; y < last + count - 1; y += rowsPerTile)
                {
                    for (auto offset = 0; offset < count; ++offset)
                    {
                        step(
                            start + offset,
                            std::max(y - offset, hasBandAbove ? first + offset : first),
                            std::min(y + rowsPerTile - offset, hasBandBelow ? last - offset : last)
                        );
                    }
                }
            });

            phaseDone.arrive_and_wait();

            if (count == 1)
            {
                continue;
            }

            timed([&] -> void {
                for (auto offset = 1; hasBandAbove && offset < count; ++offset)
                {
                    step(start + offset, first - offset, first + offset);
                }
            });

            phaseDone.arrive_and_wait();
        }

        busySeconds.at(static_cast<std::size_t>(thread)) =
            std::chrono::duration<double>(busy).count();
    };

    {
        std::vector<std::jthread> threads;

        threads.reserve(static_cast<std::size_t>(threadCount));

        for (auto thread = 0; thread < threadCount; ++thread)
        {
            threads.emplace_back(run, thread);
        }
    }

    if (options_.sizesBandsBySpeed)
    {
        updateBandSpeeds(borders, busySeconds);
    }

    current_ = (current_ + static_cast<std::size_t>(generations)) % 2;
}

auto CpuEngine::grid() -> const Grid&
{
    const auto& current = grids_.at(current_);

    return usesBytes(options_.kernel) ? converted_.emplace(toBits(current)) : current;
}

} // namespace Life
