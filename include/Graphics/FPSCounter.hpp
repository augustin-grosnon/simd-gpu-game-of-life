#pragma once

#include <deque>

namespace gol::graphics
{
    class FPSCounter
    {
        public:
            FPSCounter(std::size_t maxFrames = 30);
            void addFrame(double frameTime);
            double getFPS() const;

        private:
            std::size_t _maxFrames;
            std::deque<double> _frameTimes;
    };
}
