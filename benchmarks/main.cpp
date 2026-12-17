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
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr auto passCount = 7;

constexpr auto secondsPerRun = 2.0;

constexpr auto warmUpSeconds = 0.5;

constexpr auto gridSizes = std::to_array<std::pair<int, int>>(
    {{1024, 768}, {2048, 1536}, {4096, 3072}, {8192, 6144}, {16384, 12288}}
);

struct Entry
{
    std::string name;

    int width;

    int height;

    std::unique_ptr<Life::Engine> engine;

    int generations = 1;

    std::vector<double> speeds;
};

auto measureSeconds(
    Life::Engine& engine, int generations
) -> double
{
    const auto begin = std::chrono::steady_clock::now();

    engine.advance(generations);

    return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
}

auto generationsPerRun(
    Life::Engine& engine
) -> int
{
    for (auto generations = 1;; generations *= 2)
    {
        const auto seconds = measureSeconds(engine, generations);

        if (seconds > warmUpSeconds)
        {
            return std::max(1, static_cast<int>(generations * secondsPerRun / seconds));
        }
    }
}

auto createEntries() -> std::vector<Entry>
{
    auto options = Life::availableEngines();

    options.push_back(
        {.name = "CPU 64-bit, 1 thread",
         .create = [](const Life::Grid& grid) -> std::unique_ptr<Life::Engine> {
             return std::make_unique<Life::CpuEngine>(grid, Life::Simd::None, 1);
         }}
    );

    std::vector<Entry> entries;

    for (const auto& [width, height] : gridSizes)
    {
        const auto start = Life::Grid::random(width, height, 1);

        for (const auto& [name, create] : options)
        {
            entries.push_back(
                {.name = name,
                 .width = width,
                 .height = height,
                 .engine = create(start),
                 .speeds = {}}
            );
        }
    }

    return entries;
}

auto measure(
    std::vector<Entry>& entries
) -> void
{
    std::vector<Entry*> order;

    for (auto& entry : entries)
    {
        entry.generations = generationsPerRun(*entry.engine);

        order.push_back(&entry);
    }

    std::mt19937 random(std::random_device{}());

    for (auto pass = 1; pass <= passCount; ++pass)
    {
        std::cerr << "Pass " << pass << " of " << passCount << '\n';

        std::ranges::shuffle(order, random);

        for (auto* entry : order)
        {
            // Lets caches and clock speeds settle after the previous engine.
            entry->engine->advance(std::max(1, entry->generations / 8));

            entry->speeds.push_back(
                entry->generations / measureSeconds(*entry->engine, entry->generations)
            );
        }
    }
}

auto run() -> void
{
    auto entries = createEntries();

    measure(entries);

    std::println("engine,width,height,median,minimum,maximum");

    for (auto& entry : entries)
    {
        std::ranges::sort(entry.speeds);

        std::println(
            "\"{}\",{},{},{:.1f},{:.1f},{:.1f}",
            entry.name,
            entry.width,
            entry.height,
            entry.speeds.at(entry.speeds.size() / 2),
            entry.speeds.front(),
            entry.speeds.back()
        );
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
