#include "SPSCounter.hpp"

using gol::graphics::SPSCounter;

SPSCounter::SPSCounter(double windowSeconds) : _windowSeconds(windowSeconds) {}

void SPSCounter::addSteps(size_t steps)
{
    auto now = tbb::tick_count::now();
    _stepHistory.emplace_back(now, steps);
    cleanOldEntries();
}

void SPSCounter::reset()
{
    _stepHistory.clear();
}

double SPSCounter::getSPS()
{
    cleanOldEntries();

    if (_stepHistory.empty())
        return 0.0;
    size_t totalSteps = 0;
    for (const auto& entry : _stepHistory)
        totalSteps += entry.second;

    auto oldestTime = _stepHistory.front().first;
    auto newestTime = _stepHistory.back().first;
    double windowDuration = (newestTime - oldestTime).seconds();

    if (windowDuration <= 0.0)
        return 0.0;

    return totalSteps / windowDuration;
}

void SPSCounter::cleanOldEntries()
{
    auto now = tbb::tick_count::now();

    while (!_stepHistory.empty() && (now - _stepHistory.front().first).seconds() > _windowSeconds)
        _stepHistory.pop_front();
}
