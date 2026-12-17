#include "Life/CpuEngine.hpp"
#include "Life/Engine.hpp"
#include "Life/Grid.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <exception>
#include <iostream>
#include <memory>
#include <print>
#include <utility>
#include <vector>

namespace
{

constexpr auto runCount = 5;

constexpr auto secondsPerRun = 1.0;

constexpr auto gridSizes = std::to_array<std::pair<int, int>>(
    {{1024, 768}, {2048, 1536}, {4096, 3072}, {8192, 6144}, {16384, 12288}}
);

struct Entry
{
    Life::EngineOption option;

    int generations = 1;

    std::vector<double> speeds;
};

auto measureSeconds(
    Life::Engine& engine, const Life::Grid& start, int generations
) -> double
{
    const auto begin = std::chrono::steady_clock::now();

    engine.load(start);

    engine.advance(generations);

    static_cast<void>(engine.grid());

    return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
}

auto chooseGenerations(
    const Life::EngineOption& option, const Life::Grid& start
) -> int
{
    const auto engine = option.create(start);

    auto generations = 16;

    while (true)
    {
        const auto seconds = measureSeconds(*engine, start, generations);

        if (seconds > secondsPerRun / 10.0)
        {
            return std::max(1, static_cast<int>(generations * secondsPerRun / seconds));
        }

        generations *= 4;
    }
}

auto benchmarkedEngines() -> std::vector<Life::EngineOption>
{
    auto options = Life::availableEngines();

    options.push_back(
        {.name = "CPU 64-bit, 1 thread",
         .create = [](const Life::Grid& grid) -> std::unique_ptr<Life::Engine> {
             return std::make_unique<Life::CpuEngine>(grid, Life::Simd::None, 1);
         }}
    );

    return options;
}

auto measure(
    std::vector<Entry>& entries, const Life::Grid& start
) -> void
{
    for (auto& entry : entries)
    {
        entry.generations = chooseGenerations(entry.option, start);
    }

    for (auto run = 0; run < runCount; ++run)
    {
        for (auto& [option, generations, speeds] : entries)
        {
            const auto engine = option.create(start);

            speeds.push_back(generations / measureSeconds(*engine, start, generations));
        }
    }
}

auto run() -> void
{
    std::println("engine,width,height,median,minimum,maximum");

    for (const auto& [width, height] : gridSizes)
    {
        std::cerr << width << 'x' << height << '\n';

        std::vector<Entry> entries;

        for (auto& option : benchmarkedEngines())
        {
            entries.push_back({.option = std::move(option), .speeds = {}});
        }

        measure(entries, Life::Grid::random(width, height, 1));

        for (auto& [option, generations, speeds] : entries)
        {
            std::ranges::sort(speeds);

            std::println(
                "\"{}\",{},{},{:.1f},{:.1f},{:.1f}",
                option.name,
                width,
                height,
                speeds.at(speeds.size() / 2),
                speeds.front(),
                speeds.back()
            );
        }
    }
}

} // namespace

auto main() -> int
{
    try
    {
        run();
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';

        return 1;
    }

    return 0;
}
