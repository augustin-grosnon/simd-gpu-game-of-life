#include "Life/CpuEngine.hpp"

#include "Cpu/ByteGrid.hpp"
#include "Cpu/StepRows.hpp"
#include "Life/CpuKernel.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"

#include <algorithm>
#include <barrier>
#include <cstddef>
#include <stdexcept>
#include <thread>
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

auto CpuEngine::advance(
    int generations
) -> void
{
    const auto stepRows = stepRowsFor(options_.kernel);

    const auto height = grids_.front().height();

    const auto threadCount = std::min(options_.threadCount, height);

    const auto rowsPerTile = options_.rowsPerTile;

    const auto generationsPerPass =
        std::clamp(height / threadCount / 2, 1, options_.generationsPerPass);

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
            pinCurrentThread(cores_.at(static_cast<std::size_t>(thread) % cores_.size()));
        }

        const auto first = height * thread / threadCount;

        const auto last = height * (thread + 1) / threadCount;

        const auto hasBandAbove = thread > 0;

        const auto hasBandBelow = thread < threadCount - 1;

        for (auto start = 0; start < generations; start += generationsPerPass)
        {
            const auto count = std::min(generationsPerPass, generations - start);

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

            phaseDone.arrive_and_wait();

            if (count == 1)
            {
                continue;
            }

            for (auto offset = 1; hasBandAbove && offset < count; ++offset)
            {
                step(start + offset, first - offset, first + offset);
            }

            phaseDone.arrive_and_wait();
        }
    };

    {
        std::vector<std::jthread> threads;

        threads.reserve(static_cast<std::size_t>(threadCount));

        for (auto thread = 0; thread < threadCount; ++thread)
        {
            threads.emplace_back(run, thread);
        }
    }

    current_ = (current_ + static_cast<std::size_t>(generations)) % 2;
}

auto CpuEngine::grid() -> const Grid&
{
    const auto& current = grids_.at(current_);

    return usesBytes(options_.kernel) ? converted_.emplace(toBits(current)) : current;
}

} // namespace Life
