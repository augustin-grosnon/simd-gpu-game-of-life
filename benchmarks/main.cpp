#include "Life/CpuEngine.hpp"
#include "Life/Engine.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/Grid.hpp"
#include "Life/System.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <exception>
#include <format>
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

    options.push_back({
        .name = "CPU 64-bit, 1 thread",
        .create = [](const Life::Grid& grid) -> std::unique_ptr<Life::Engine> {
            return std::make_unique<Life::CpuEngine>(grid, Life::Simd::None, 1);
        },
    });

    std::vector<Entry> entries;

    for (const auto& [width, height] : gridSizes)
    {
        const auto start = Life::Grid::random(width, height, 1);

        for (const auto& [name, create] : options)
        {
            entries.push_back({
                .name = name,
                .width = width,
                .height = height,
                .engine = create(start),
                .speeds = {},
            });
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
            entry->engine->advance(std::max(1, entry->generations / 8));

            entry->speeds.push_back(
                entry->generations / measureSeconds(*entry->engine, entry->generations)
            );
        }
    }
}

auto escaped(
    const std::string& text
) -> std::string
{
    std::string result;

    for (const auto letter : text)
    {
        if (letter == '"' || letter == '\\')
        {
            result += '\\';
        }

        result += letter;
    }

    return result;
}

auto printSystem() -> void
{
    const auto system = Life::systemInfo();

    std::println(R"(  "system": {{)");
    std::println(R"(    "os": "{}",)", escaped(system.os));
    std::println(R"(    "cpu": "{}",)", escaped(system.cpu));
    std::println(R"(    "logicalProcessors": {},)", system.logicalProcessors);
    std::println(R"(    "physicalCores": {},)", system.physicalCores);
    std::println(R"(    "l1dBytes": {},)", system.l1dBytes);
    std::println(R"(    "l2Bytes": {},)", system.l2Bytes);
    std::println(R"(    "l3Bytes": {},)", system.l3Bytes);

    std::string gpus;

    for (const auto& name : Life::GpuEngine::deviceNames())
    {
        gpus += std::format(R"({}"{}")", gpus.empty() ? "" : ", ", escaped(name));
    }

    std::println(R"(    "gpus": [{}])", gpus);
    std::println("  }},");
    std::println(R"(  "settings": {{"runs": {}, "secondsPerRun": {}}},)", passCount, secondsPerRun);
}

auto run() -> void
{
    auto entries = createEntries();

    measure(entries);

    std::println("{{");

    printSystem();

    std::println(R"(  "results": [)");

    for (auto position = std::size_t{}; position < entries.size(); ++position)
    {
        auto& entry = entries.at(position);

        std::ranges::sort(entry.speeds);

        std::println(
            R"(    {{"engine": "{}", "width": {}, "height": {}, "median": {:.1f}, )"
            R"("minimum": {:.1f}, "maximum": {:.1f}}}{})",
            escaped(entry.name),
            entry.width,
            entry.height,
            entry.speeds.at(entry.speeds.size() / 2),
            entry.speeds.front(),
            entry.speeds.back(),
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
