#include "ControlThread.hpp"
#include "Logger.hpp"
#include "SPSCounter.hpp"
#include "Simulation.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>

#include <oneapi/tbb/spin_mutex.h>
#include <oneapi/tbb/task_group.h>
#include <tbb/global_control.h>


using gol::engine::ControlThread;
using gol::engine::Simulation;
using gol::graphics::SPSCounter;
using gol::core::Logger;

ControlThread::ControlThread()
    : _spsCounter(std::make_unique<SPSCounter>(3.0))
{
    _taskGroup = std::make_unique<tbb::task_group>();
}

ControlThread::~ControlThread()
{
    stop();
    join();
}

void ControlThread::start(Simulation *simulation)
{
    if (_running.load(std::memory_order_relaxed)) {
        Logger::warn() << "ControlThread already running\n";
        return;
    }

    _simulation = simulation;
    _running.store(true, std::memory_order_relaxed);
    _shouldStop.store(false, std::memory_order_relaxed);

    _taskGroup->run([this]() -> void { controlLoop(); });

    Logger::info() << "ControlThread started\n";
}

void ControlThread::stop()
{
    _shouldStop.store(true, std::memory_order_release);
    _running.store(false, std::memory_order_release);
    {
        std::lock_guard<tbb::spin_mutex> lock(_renderMutex);
        _renderReady.store(true, std::memory_order_release);
        _renderComplete.store(true, std::memory_order_release);
    }
    _renderCondition.notify_all();
}

void ControlThread::join()
{
    if (_taskGroup)
    {
        _taskGroup->wait();
    }
}

void ControlThread::pause()
{
    _paused.store(true, std::memory_order_relaxed);
    Logger::info() << "Simulation paused by control thread\n";
}

void ControlThread::resume()
{
    _paused.store(false, std::memory_order_relaxed);
    Logger::info() << "Simulation resumed by control thread\n";
}

void ControlThread::togglePause()
{
    bool currentState = _paused.load(std::memory_order_relaxed);
    _paused.store(!currentState, std::memory_order_relaxed);
    Logger::info() << "Simulation " << (_paused.load(std::memory_order_relaxed) ? "paused" : "resumed") << " by control thread\n";
}

auto ControlThread::isPaused() const -> bool
{
    return _paused.load(std::memory_order_relaxed);
}

void ControlThread::executeStep()
{
    _executeStep.store(true, std::memory_order_relaxed);
}

void ControlThread::stepBackward()
{
    _stepBackward.store(true, std::memory_order_relaxed);
}

void ControlThread::randomizeSimulation()
{
    _randomize.store(true, std::memory_order_relaxed);
}

void ControlThread::requestCellPlacement(const int centerX, const int centerY, const int patchSize, const uint8_t species, const bool dense, const bool randomSpecies)
{
    if (_simulation == nullptr)
    {
        return;
    }

    _simulation->placeCells(centerX, centerY, patchSize, species, dense, randomSpecies);
}

void ControlThread::setStepsPerFrame(const int steps)
{
    _stepsPerFrame.store(std::max(1, steps), std::memory_order_relaxed);
}

auto ControlThread::getStepsPerFrame() const -> int
{
    return _stepsPerFrame.load(std::memory_order_relaxed);
}

void ControlThread::toggleSpeedrunMode()
{
    bool currentState = _speedrunMode.load(std::memory_order_relaxed);
    _speedrunMode.store(!currentState, std::memory_order_relaxed);
    Logger::info() << "Speedrun mode " << (_speedrunMode.load(std::memory_order_relaxed) ? "enabled" : "disabled") << "\n";
}

auto ControlThread::isSpeedrunMode() const -> bool
{
    return _speedrunMode.load(std::memory_order_relaxed);
}

auto ControlThread::getSPS() const -> double
{
    return _spsCounter->getSPS();
}

void ControlThread::waitForRenderReady()
{
    std::unique_lock<tbb::spin_mutex> lock(_renderMutex);
    _renderCondition.wait(lock, [this] -> bool {
        return _renderReady.load(std::memory_order_acquire) || _shouldStop.load(std::memory_order_acquire);
    });

    if (_shouldStop.load(std::memory_order_acquire))
    {
        return;
    }

    _renderReady.store(false, std::memory_order_relaxed);
}

void ControlThread::notifyRenderComplete()
{
    {
        std::lock_guard<tbb::spin_mutex> lock(_renderMutex);
        _renderComplete.store(true, std::memory_order_release);
    }
    _renderCondition.notify_one();
}

void ControlThread::controlLoop()
{
    Logger::info() << "ControlThread main loop started\n";

    while (_running.load(std::memory_order_relaxed) && !_shouldStop.load(std::memory_order_acquire)) {
        processCommands();

        if (!_paused.load(std::memory_order_relaxed) || _executeStep.exchange(false, std::memory_order_acq_rel))
        {
            executeSimulationStep();
        }

        if (_speedrunMode.load(std::memory_order_relaxed))
        {
            continue;
        }

        {
            std::unique_lock<tbb::spin_mutex> lock(_renderMutex);

            _renderReady.store(true, std::memory_order_release);
            _renderCondition.notify_one();

            _renderCondition.wait(lock, [this] -> bool {
                return _renderComplete.load(std::memory_order_acquire) || _shouldStop.load(std::memory_order_acquire);
            });

            _renderComplete.store(false, std::memory_order_relaxed);
        }
    }

    _running.store(false, std::memory_order_release);
    Logger::info() << "ControlThread main loop ended\n";
}

void ControlThread::processCommands()
{
    if (_simulation == nullptr)
    {
        return;
    }

    _simulation->processPendingCellPlacements();

    if (_randomize.exchange(false, std::memory_order_acq_rel)) {
        _simulation->randomizeGrid();
        _spsCounter->reset();
        Logger::info() << "Simulation randomized by control thread\n";
    }

#ifdef ENABLE_HISTORY
    if (_stepBackward.exchange(false, std::memory_order_acq_rel)) {
        _simulation->stepBackBy(_stepsPerFrame.load(std::memory_order_relaxed));
        Logger::info() << "Stepped backward by " << _stepsPerFrame.load(std::memory_order_relaxed) << " steps\n";
    }
#endif
}

void ControlThread::executeSimulationStep()
{
    if (_simulation == nullptr)
    {
        return;
    }

    int steps = _stepsPerFrame.load();
    _simulation->stepBy(steps);
    _spsCounter->addSteps(steps);
}
