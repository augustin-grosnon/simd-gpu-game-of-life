#include "engine/Simulation.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <numeric>
#include <optional>
#include <ratio>
#include <string>
#include <vector>


auto main(int argc, char **argv) -> int
{
    int iterations = argc > 1 ? std::stoi(argv[1]) : 10000;
    int species = argc > 2 ? std::stoi(argv[2]) : 10;

    gol::engine::Simulation sim;
    if (!sim.initHeadless(species, std::nullopt)) {
        std::cerr << "Simulation init failed" << '\n';
        return 1;
    }

    std::vector<double> times;
    for (int i = 0; i < iterations; ++i) {
        auto start = std::chrono::steady_clock::now();
        sim.step();
        auto end = std::chrono::steady_clock::now();
        std::chrono::duration<double, std::milli> dur = end - start;
        times.push_back(dur.count());
    }

    std::ranges::sort(times);

    double median = times[times.size() / 2];
    double mean = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
    int meanSPS = 1000 / mean;
    int medianSPS = 1000 / median;

    std::cout << "median_sps=" << medianSPS << '\n';
    std::cout << "mean_sps=" << meanSPS << '\n';

    sim.destroy();
    return 0;
}
