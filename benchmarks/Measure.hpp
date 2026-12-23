#ifndef BENCHMARKS_MEASURE_HPP
#define BENCHMARKS_MEASURE_HPP

#include "Life/Engine.hpp"

#include <string>
#include <vector>

namespace Benchmark
{

[[nodiscard]]
auto generationsPerRun(Life::Engine& engine, double secondsPerRun) -> int;

[[nodiscard]]
auto measureSpeed(Life::Engine& engine, int generations) -> double;

[[nodiscard]]
auto escaped(const std::string& text) -> std::string;

[[nodiscard]]
auto formatSpeeds(std::vector<double> speeds) -> std::string;

auto printSystem(int runs, double secondsPerRun) -> void;

} // namespace Benchmark

#endif // BENCHMARKS_MEASURE_HPP
