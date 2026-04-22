#pragma once

#include <deque>
#include <tbb/tick_count.h>

namespace gol::graphics
{
    class SPSCounter
    {
        public:
            SPSCounter(double windowSeconds = 5.0);
            void addSteps(size_t steps);
            void reset();
            double getSPS();

        private:
            double _windowSeconds;
            std::deque<std::pair<tbb::tick_count, size_t>> _stepHistory;

            void cleanOldEntries();
    };
}
