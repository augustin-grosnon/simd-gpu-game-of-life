#include "SPSCounter.hpp"

#include <chrono>
#include <cstddef>


using gol::graphics::SPSCounter;

SPSCounter::SPSCounter(double windowSeconds) : _windowSeconds(windowSeconds) {}

void SPSCounter::addSteps(size_t steps)
{
    auto now = std::chrono::high_resolution_clock::now();
    _stepHistory.emplace_back(now, steps);
    cleanOldEntries();
}

void SPSCounter::reset()
{
    _stepHistory.clear();
}

auto SPSCounter::getSPS() -> double
{
    cleanOldEntries();

    if (_stepHistory.empty())
    {
        return 0.0;
    }
    size_t totalSteps = 0;
    for (const auto& entry : _stepHistory)
    {
        totalSteps += entry.second;
    }

    auto oldestTime = _stepHistory.front().first;
    auto newestTime = _stepHistory.back().first;
    std::chrono::duration<double> windowDuration = newestTime - oldestTime;

    if (windowDuration.count() <= 0.0)
    {
        return 0.0;
    }

    return totalSteps / windowDuration.count();
}

void SPSCounter::cleanOldEntries()
{
    auto now = std::chrono::high_resolution_clock::now();
    auto cutoffTime = now - std::chrono::duration<double>(_windowSeconds);

    while (!_stepHistory.empty() && _stepHistory.front().first < cutoffTime)
    {
        _stepHistory.pop_front();
    }
}
