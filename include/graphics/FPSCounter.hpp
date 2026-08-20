#pragma once

#include <cstddef>
#include <deque>

namespace gol::graphics
{
    class FPSCounter
    {
        public:
            explicit FPSCounter(std::size_t maxFrames = 30);
            void addFrame(double frameTime);
            [[nodiscard]]
            auto getFPS() const -> double;

        private:
            std::size_t _maxFrames;
            std::deque<double> _frameTimes;
    };
}
