#pragma once

#include "Parameters.hpp"
#include "SPSCounter.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>

#include <oneapi/tbb/spin_mutex.h>
#include <oneapi/tbb/task_group.h>
#include <tbb/spin_mutex.h>
#include <tbb/task_arena.h>
#include <tbb/task_group.h>

namespace gol::engine
{
    using gol::core::FPS_LIMIT;
    using gol::graphics::SPSCounter;

    class Simulation;

    class ControlThread
    {
        public:
            ControlThread();
            ~ControlThread();

            void start(Simulation *simulation);
            void stop();
            void join();

            void pause();
            void resume();
            void togglePause();
            auto isPaused() const -> bool;

            void executeStep();
            void stepBackward();
            void randomizeSimulation();


            void setStepsPerFrame(int steps);
            auto getStepsPerFrame() const -> int;

            void setStepsPerFrameAdditional(int steps);
            auto getStepsPerFrameAdditional() const -> int;

            auto getTotalStepsPerFrame() const -> int;


            void toggleSpeedrunMode();
            auto isSpeedrunMode() const -> bool;

            auto getSPS() const -> double;

            void waitForRenderReady();
            void notifyRenderComplete();

        private:
            void controlLoop();
            void processCommands();
            void executeSimulationStep();

            std::unique_ptr<tbb::task_group> _taskGroup;
            std::atomic<bool> _running{false};
            std::atomic<bool> _shouldStop{false};

            Simulation *_simulation = nullptr;

            std::atomic<bool> _paused{false};
            std::atomic<bool> _executeStep{false};
            std::atomic<bool> _stepBackward{false};
            std::atomic<bool> _randomize{false};
            std::atomic<int>  _stepsPerFrame{4096}; // TODO: set back to 1, currently at 4096 for debug
            std::atomic<int>  _stepsPerFrameAdditional{0};
            std::atomic<bool> _speedrunMode{false};

            mutable tbb::spin_mutex _renderMutex;
            mutable std::condition_variable_any _renderCondition;
            std::atomic<bool> _renderReady{false};
            std::atomic<bool> _renderComplete{false};

            std::unique_ptr<SPSCounter> _spsCounter;
    };
}
