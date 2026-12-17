#include "Life/CpuEngine.hpp"

#include "Cpu/StepRows.hpp"
#include "Life/Grid.hpp"

#include <algorithm>
#include <barrier>
#include <cstddef>
#include <format>
#include <fstream>
#include <sched.h>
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

// Without pinning, two threads often share a physical core, which halves their speed.
auto pinToCore(
    int core
) -> void
{
    cpu_set_t cores;

    CPU_ZERO(&cores);

    CPU_SET(core, &cores);

    sched_setaffinity(0, sizeof(cores), &cores);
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

auto physicalCores() -> std::vector<int>
{
    cpu_set_t allowed;

    CPU_ZERO(&allowed);

    sched_getaffinity(0, sizeof(allowed), &allowed);

    std::set<std::string> seen;

    std::vector<int> cores;

    for (auto cpu = 0; cpu < CPU_SETSIZE; ++cpu)
    {
        if (!CPU_ISSET(cpu, &allowed))
        {
            continue;
        }

        std::ifstream file(
            std::format("/sys/devices/system/cpu/cpu{}/topology/thread_siblings_list", cpu)
        );

        auto siblings = std::to_string(cpu);

        std::getline(file, siblings);

        if (seen.insert(siblings).second)
        {
            cores.push_back(cpu);
        }
    }

    return cores;
}

CpuEngine::CpuEngine(
    const Grid& grid, Simd simd, int threadCount
)
    : grids_{grid, grid}
    , simd_(simd)
    , threadCount_(std::clamp(threadCount, 1, grid.height()))
    , cores_(physicalCores())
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
        pinToCore(cores_.at(static_cast<std::size_t>(thread) % cores_.size()));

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

        threads.reserve(static_cast<std::size_t>(threadCount_));

        for (auto thread = 0; thread < threadCount_; ++thread)
        {
            threads.emplace_back(run, thread);
        }
    }

    current_ = (current_ + static_cast<std::size_t>(generations)) % 2;
}

auto CpuEngine::grid() -> const Grid&
{
    return grids_.at(current_);
}

} // namespace Life
