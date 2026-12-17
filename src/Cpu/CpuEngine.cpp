#include "Life/CpuEngine.hpp"

#include "Cpu/StepRows.hpp"
#include "Life/Grid.hpp"

#include <algorithm>
#include <barrier>
#include <cstddef>
#include <format>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace Life
{

namespace
{

using StepRows = auto (*)(const Rows&) -> void;

auto stepRowsFor(
    Simd simd
) -> StepRows
{
#ifdef __x86_64__
    switch (simd)
    {
    case Simd::Avx512:
        return stepRowsAvx512;

    case Simd::Avx2:
        return stepRowsAvx2;

    case Simd::None:
        break;
    }
#else
    static_cast<void>(simd);
#endif

    return stepRows64;
}

} // namespace

auto isSupported(
    Simd simd
) -> bool
{
#ifdef __x86_64__
    switch (simd)
    {
    case Simd::Avx512:
        return __builtin_cpu_supports("avx512f");

    case Simd::Avx2:
        return __builtin_cpu_supports("avx2");

    case Simd::None:
        break;
    }
#endif

    return simd == Simd::None;
}

auto physicalCoreCount() -> int
{
    std::set<std::string> cores;

    const auto logicalCount = std::max(1U, std::thread::hardware_concurrency());

    for (auto cpu = 0U; cpu < logicalCount; ++cpu)
    {
        std::ifstream file(
            std::format("/sys/devices/system/cpu/cpu{}/topology/thread_siblings_list", cpu)
        );

        std::string siblings;

        if (!std::getline(file, siblings))
        {
            return static_cast<int>(logicalCount);
        }

        cores.insert(siblings);
    }

    return static_cast<int>(cores.size());
}

CpuEngine::CpuEngine(
    const Grid& grid, Simd simd, int threadCount
)
    : grids_{grid, grid}
    , simd_(simd)
    , threadCount_(std::clamp(threadCount, 1, grid.height()))
{
    if (!isSupported(simd))
    {
        throw std::invalid_argument("This CPU does not support the requested instructions");
    }
}

auto CpuEngine::load(
    const Grid& grid
) -> void
{
    grids_ = {grid, grid};

    current_ = 0;

    threadCount_ = std::min(threadCount_, grid.height());
}

auto CpuEngine::advance(
    int generations
) -> void
{
    const auto stepRows = stepRowsFor(simd_);

    std::barrier generationDone(threadCount_);

    const auto run = [&](int thread) -> void {
        const auto height = grids_.front().height();

        const auto first = height * thread / threadCount_;

        const auto last = height * (thread + 1) / threadCount_;

        for (auto generation = 0; generation < generations; ++generation)
        {
            const auto source = (current_ + static_cast<std::size_t>(generation)) % 2;

            const auto& current = grids_.at(source);

            auto& next = grids_.at(1 - source);

            stepRows(
                {.current = current.row(first),
                 .next = next.row(first),
                 .stride = current.stride(),
                 .blocksPerRow = current.blocksPerRow(),
                 .count = last - first}
            );

            generationDone.arrive_and_wait();
        }
    };

    {
        std::vector<std::jthread> threads;

        for (auto thread = 1; thread < threadCount_; ++thread)
        {
            threads.emplace_back(run, thread);
        }

        run(0);
    }

    current_ = (current_ + static_cast<std::size_t>(generations)) % 2;
}

auto CpuEngine::grid() -> const Grid&
{
    return grids_.at(current_);
}

} // namespace Life
