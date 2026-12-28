#include "Measure.hpp"

#include "Life/Engine.hpp"
#include "Life/GpuEngine.hpp"
#include "Life/System.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <print>
#include <string>
#include <vector>

namespace Benchmark
{

namespace
{

auto measureSeconds(
    Life::Engine& engine, int generations
) -> double
{
    const auto begin = std::chrono::steady_clock::now();

    engine.advance(generations);

    return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
}

} // namespace

auto generationsPerRun(
    Life::Engine& engine, double secondsPerRun
) -> int
{
    const auto warmUpSeconds = secondsPerRun / 4;

    for (auto generations = 1;; generations *= 2)
    {
        const auto seconds = measureSeconds(engine, generations);

        if (seconds > warmUpSeconds)
        {
            return std::max(1, static_cast<int>(generations * secondsPerRun / seconds));
        }
    }
}

auto measureSpeed(
    Life::Engine& engine, int generations
) -> double
{
    return generations / measureSeconds(engine, generations);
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

auto formatSpeeds(
    std::vector<double> speeds
) -> std::string
{
    std::ranges::sort(speeds);

    return std::format(
        R"("median": {:.3f}, "minimum": {:.3f}, "maximum": {:.3f})",
        speeds.at(speeds.size() / 2),
        speeds.front(),
        speeds.back()
    );
}

auto printSystem(
    int runs, double secondsPerRun
) -> void
{
    const auto system = Life::systemInfo();

    std::println(R"(  "system": {{)");
    std::println(R"(    "os": "{}",)", escaped(system.os));
    std::println(R"(    "cpu": "{}",)", escaped(system.cpu));
    std::println(R"(    "logicalProcessors": {},)", system.logicalProcessors);
    std::println(R"(    "physicalCores": {},)", system.physicalCores);
    std::println(R"(    "efficiencyCores": {},)", system.efficiencyCores);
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
    std::println(R"(  "settings": {{"runs": {}, "secondsPerRun": {}}},)", runs, secondsPerRun);
}

} // namespace Benchmark
