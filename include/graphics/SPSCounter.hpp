#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <utility>

namespace gol::graphics
{
    class SPSCounter
    {
        public:
            explicit SPSCounter(double windowSeconds = 5.0);
            void addSteps(size_t steps);
            void reset();
            auto getSPS() -> double;

        private:
            double _windowSeconds;
            std::deque<std::pair<std::chrono::high_resolution_clock::time_point, size_t>> _stepHistory;

            void cleanOldEntries();
    };
}
