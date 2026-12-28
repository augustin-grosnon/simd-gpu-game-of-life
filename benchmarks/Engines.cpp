#include "Life/CpuEngine.hpp"
#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Measure.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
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

constexpr auto gridSizes = std::to_array<std::pair<int, int>>({
    {512, 512},
    {1024, 1024},
    {2048, 2048},
    {4096, 4096},
    {8192, 8192},
    {16384, 16384},
    {32768, 32768},
    {65536, 65536},
});

struct Entry
{
    std::string name;

    int width;

    int height;

    std::unique_ptr<Life::Engine> engine;

    int generations = 1;

    std::vector<double> speeds;
};

auto createEntries() -> std::vector<Entry>
{
    auto options = Life::availableEngines();

    options.push_back({
        .name = "CPU 64-bit, 1 thread",
        .create = [](const Life::Grid& grid) -> std::unique_ptr<Life::Engine> {
            return std::make_unique<Life::CpuEngine>(grid, Life::CpuOptions{});
        },
    });

    std::vector<Entry> entries;

    for (const auto& [width, height] : gridSizes)
    {
        const auto start = Life::Grid::random(width, height, 1);

        for (const auto& [name, create] : options)
        {
            try
            {
                auto engine = create(start);

                const auto generations = Benchmark::generationsPerRun(*engine, secondsPerRun);

                entries.push_back({
                    .name = name,
                    .width = width,
                    .height = height,
                    .engine = std::move(engine),
                    .generations = generations,
                    .speeds = {},
                });
            }
            catch (const std::exception& exception)
            {
                std::cerr << "Skipping " << name << " on " << width << 'x' << height << ": "
                          << exception.what() << '\n';
            }
        }
    }

    return entries;
}

auto measure(
    std::vector<Entry>& entries
) -> void
{
    std::vector<Entry*> order;

    order.reserve(entries.size());

    for (auto& entry : entries)
    {
        order.push_back(&entry);
    }

    std::mt19937 random(std::random_device{}());

    for (auto pass = 1; pass <= passCount; ++pass)
    {
        std::cerr << "Pass " << pass << " of " << passCount << '\n';

        std::ranges::shuffle(order, random);

        for (auto* entry : order)
        {
            entry->engine->advance(std::max(1, entry->generations / 8));

            entry->speeds.push_back(Benchmark::measureSpeed(*entry->engine, entry->generations));
        }
    }
}

auto run() -> void
{
    auto entries = createEntries();

    measure(entries);

    std::println("{{");

    Benchmark::printSystem(passCount, secondsPerRun);

    std::println(R"(  "results": [)");

    for (auto position = std::size_t{}; position < entries.size(); ++position)
    {
        const auto& entry = entries.at(position);

        std::println(
            R"(    {{"engine": "{}", "width": {}, "height": {}, {}}}{})",
            Benchmark::escaped(entry.name),
            entry.width,
            entry.height,
            Benchmark::formatSpeeds(entry.speeds),
            position + 1 < entries.size() ? "," : ""
        );
    }

    std::println("  ]");
    std::println("}}");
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
