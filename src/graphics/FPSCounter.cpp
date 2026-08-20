#include "FPSCounter.hpp"
#include <cstddef>

using gol::graphics::FPSCounter;

FPSCounter::FPSCounter(std::size_t maxFrames) : _maxFrames(maxFrames) {}

void FPSCounter::addFrame(double frameTime)
{
    _frameTimes.push_back(frameTime);
    if (_frameTimes.size() > _maxFrames)
    {
        _frameTimes.pop_front();
    }
}

auto FPSCounter::getFPS() const -> double
{
    if (_frameTimes.empty())
    {
        return 0.0;
    }

    double total = 0.0;
    for (double t : _frameTimes)
    {
        total += t;
    }

    return _frameTimes.size() / total;
}
