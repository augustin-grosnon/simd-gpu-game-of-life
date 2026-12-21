#include "Life/CpuEngine.hpp"

#include "Cpu/StepRows.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"

#include <algorithm>
#include <barrier>
#include <cstddef>
#include <stdexcept>
#include <thread>
#include <vector>

#ifdef __x86_64__
#include <cpuid.h>
#endif

namespace Life
{

namespace
{

using StepRows = auto (*)(const Rows&) -> void;

constexpr auto mostGenerationsPerPass = 32;

constexpr auto rowsPerTile = 16;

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
    if (simd == Simd::None)
    {
        return true;
    }

    unsigned eax = 0;
    unsigned ebx = 0;
    unsigned ecx = 0;
    unsigned edx = 0;

    if (__get_cpuid_max(0, nullptr) < 7)
    {
        return false;
    }

    __get_cpuid(1, &eax, &ebx, &ecx, &edx);

    constexpr unsigned osxsave = 1U << 27;
    constexpr unsigned avx = 1U << 28;

    if ((ecx & osxsave) == 0 || (ecx & avx) == 0)
    {
        return false;
    }

    // NOLINTBEGIN(misc-const-correctness)
    unsigned xcrLow = 0;
    unsigned xcrHigh = 0;
    __asm__ volatile("xgetbv" : "=a"(xcrLow), "=d"(xcrHigh) : "c"(0));
    // NOLINTEND(misc-const-correctness)

    constexpr unsigned avxState = 0x6;
    constexpr unsigned avx512State = 0xE6;

    __get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx);

    switch (simd)
    {
    case Simd::Avx512:
        return (xcrLow & avx512State) == avx512State && (ebx & (1U << 16)) != 0 &&
               (ecx & (1U << 6)) != 0;

    case Simd::Avx2:
        return (xcrLow & avxState) == avxState && (ebx & (1U << 5)) != 0;

    case Simd::None:
        break;
    }
#endif

    return simd == Simd::None;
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

    const auto height = grids_.front().height();

    const auto generationsPerPass =
        std::clamp(height / threadCount_ / 2, 1, mostGenerationsPerPass);

    std::barrier phaseDone(threadCount_);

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
        pinCurrentThread(cores_.at(static_cast<std::size_t>(thread) % cores_.size()));

        const auto first = height * thread / threadCount_;

        const auto last = height * (thread + 1) / threadCount_;

        const auto hasBandAbove = thread > 0;

        const auto hasBandBelow = thread < threadCount_ - 1;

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
