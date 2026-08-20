#include "ControlThread.hpp"
#include "Error.hpp"
#include "FPSCounter.hpp"
#include "Game.hpp"
#include "Logger.hpp"
#include "Parameters.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <iomanip>
#include <ios>
#include <memory>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <GLFW/glfw3.h>


using gol::game::Game;
using gol::graphics::FPSCounter;
using gol::engine::ControlThread;
using gol::core::Error;
using gol::core::Logger;
using gol::core::WIDTH;
using gol::core::HEIGHT;
using gol::core::FPS_LIMIT;

void Game::init(const std::string &title, const int numSpecies, std::optional<std::string> patternFile)
{
    _baseTitle = title;
    _numSpecies = numSpecies;

    if (!_app.init(WIDTH, HEIGHT, title))
    {
        throw Error(Error::Code::GLInit);
    }

    if (!_rdr.init())
    {
        throw Error(Error::Code::RendererInit);
    }

    if (!_sim.init(_rdr, numSpecies, std::move(patternFile)))
    {
        throw Error(Error::Code::SimInit);
    }

    _controlThread = std::make_unique<ControlThread>();
    _controlThread->start(&_sim);

    _fpsCounter = std::make_unique<FPSCounter>(FPS_LIMIT);

    setupKeyListeners();
    setupMouseListeners();
    setupCursorPosListener();

    _running.set();
}

void Game::showHelp()
{
    std::vector<std::string> helpText = {
        "Help Menu:",
        "ESC: Exit the game",
        "SPACE: Pause/Resume simulation",
        "ENTER: Step simulation",
#ifdef ENABLE_HISTORY
        "BACKSPACE: Backward step (up to 1000)",
#endif
        "Arrow Keys: Move the view",
        "Q: Zoom in",
        "W: Zoom out",
        "E: Reset view",
        "R: Increase move speed",
        "T: Decrease move speed",
        "Y: Reset move speed",
        "U: Randomize simulation",
        "I: Toggle display for performance tests",
        "A: Increase steps per frame",
        "S: Decrease steps per frame",
        "D: Reset steps per frame to 1",
        "F: Toggle alive cells count display in title",
        "G: Toggle FPS uncap",
        "H: Display this help menu",
        "L: Show current settings",
        "N: Speedrun mode (run simulation as fast as possible)",
        "Number keys (1-9,0): Select species for placement",
        "Z: Increase patch size",
        "X: Decrease patch size",
        "C: Reset patch size",
        "V: Toggle random placement mode",
        "B: Toggle random species mode",
        "Mouse Left Click: Place cells of selected species (hold to drag)",
        "Mouse Right Click: Erase cells (hold to drag)"
    };
    for (const auto& line : helpText)
    {
        Logger::info() << line << '\n';
    }
}

void Game::showCurrentSettings()
{
    std::vector<std::string> settings = {
        "Current Settings:",
        "Simulation is " + std::string(_controlThread->isPaused() ? "Paused" : "Running"),
        "Steps per frame: " + std::to_string(_controlThread->getStepsPerFrame()),
        "Zoom level: " + std::to_string(_rdr.getZoom()),
        "Move speed multiplier: " + std::to_string(_moveSpeedMultiplier),
        "Offset: (" + std::to_string(_rdr.getOffset().first) + ", " + std::to_string(_rdr.getOffset().second) + ")",
        "Selected species for placement: " + std::to_string(_selectedSpecies),
        "Patch size: " + std::to_string(_patchSize),
        "Random placement mode: " + std::string(_randomPlacement ? "ON" : "OFF"),
        "Random species mode: " + std::string(_randomSpecies ? "ON" : "OFF"),
        "Alive cells count display: " + std::string(_showAliveCellsCount ? "ON" : "OFF"),
        "FPS uncap: " + std::string(_uncapFPS ? "ON" : "OFF"),
        "Speedrun mode: " + std::string(_controlThread->isSpeedrunMode() ? "ON" : "OFF"),
        "Graphics rendering: " + std::string(_noGraphics ? "OFF" : "ON"),
        "Number of species: " + std::to_string(_numSpecies),
        "Last simulation step time: " + std::to_string(_sim.getLastStepTime()) + " ms",
        "Alive cells count: " + std::to_string(_sim.getAliveCellCount()),
        "Current simulation step: " + std::to_string(_sim.getCurrentStep())
    };
    for (const auto& line : settings)
    {
        Logger::info() << line << '\n';
    }
}

void Game::setupKeyListeners()
{
    auto move = [this](int dx, int dy) -> void {
        int moveAmount = std::max(1, static_cast<int>(10 / _rdr.getZoom())) * _moveSpeedMultiplier;
        _rdr.moveBy(dx * moveAmount, dy * moveAmount);
    };

    auto toggleUncapFPS = [this]() -> void {
        if (_controlThread->isSpeedrunMode())
        {
            return;
        }

        _uncapFPS.toggle();
        glfwSwapInterval(_uncapFPS ? 0 : 1);
    };

    _keyActions = {
        {GLFW_KEY_ESCAPE,    [this]() -> void {
            _running.unset();

            if (_controlThread)
            {
                _controlThread->stop();
            }

            _app.close();
        }},
        {GLFW_KEY_SPACE,     [this]() -> void { _controlThread->togglePause(); }},
        {GLFW_KEY_ENTER,     [this]() -> void { _controlThread->executeStep(); }},
#ifdef ENABLE_HISTORY
        {GLFW_KEY_BACKSPACE, [this]() { _controlThread->stepBackward(); }},
#endif
        {GLFW_KEY_UP,        [move]() -> void { move( 0,-1); }},
        {GLFW_KEY_DOWN,      [move]() -> void { move( 0, 1); }},
        {GLFW_KEY_LEFT,      [move]() -> void { move(-1, 0); }},
        {GLFW_KEY_RIGHT,     [move]() -> void { move( 1, 0); }},
        {GLFW_KEY_Q,         [this]() -> void { _rdr.zoomBy(1.0f + _zoomStep); }},
        {GLFW_KEY_W,         [this]() -> void { _rdr.zoomBy(1.0f / (1.0f + _zoomStep)); }},
        {GLFW_KEY_E,         [this]() -> void { _rdr.setZoom(1.0f); _rdr.setOffset(0, 0); }},
        {GLFW_KEY_R,         [this]() -> void { _moveSpeedMultiplier += 1; }},
        {GLFW_KEY_T,         [this]() -> void { _moveSpeedMultiplier = std::max(1, _moveSpeedMultiplier - 1); }},
        {GLFW_KEY_Y,         [this]() -> void { _moveSpeedMultiplier = 1; }},
        {GLFW_KEY_U,         [this]() -> void { _controlThread->randomizeSimulation(); }},
        {GLFW_KEY_I,         [this]() -> void { _noGraphics.toggle(); }},
        {GLFW_KEY_A,         [this]() -> void { _controlThread->setStepsPerFrame(_controlThread->getStepsPerFrame() * 2); }},
        {GLFW_KEY_S,         [this]() -> void { _controlThread->setStepsPerFrame(std::max(1, _controlThread->getStepsPerFrame() / 2)); }},
        {GLFW_KEY_D,         [this]() -> void { _controlThread->setStepsPerFrame(1); }},
        {GLFW_KEY_F,         [this]() -> void { _showAliveCellsCount.toggle(); }},
        {GLFW_KEY_G,         [toggleUncapFPS]() -> void { toggleUncapFPS(); }},
        {GLFW_KEY_H,         []() -> void { showHelp(); }},
        {GLFW_KEY_L,         [this]() -> void { showCurrentSettings(); }},
        {GLFW_KEY_N,         [this, toggleUncapFPS]() -> void {
            if (_uncapFPS)
            {
                toggleUncapFPS();
            }

            _controlThread->toggleSpeedrunMode();
        }},
        {GLFW_KEY_Z,         [this]() -> void { _patchSize = std::min(512, _patchSize * 2); }},
        {GLFW_KEY_X,         [this]() -> void { _patchSize = std::max(1, _patchSize / 2); }},
        {GLFW_KEY_C,         [this]() -> void { _patchSize = 1; }},
        {GLFW_KEY_V,         [this]() -> void { _randomPlacement.toggle(); }},
        {GLFW_KEY_B,         [this]() -> void { _randomSpecies.toggle(); }}
    };

    for (int i = 1; i <= _numSpecies; ++i) {
        int key = GLFW_KEY_0 + (i % 10);
        _keyActions[key] = [this, i]() -> void {
            _selectedSpecies = i;
            Logger::info() << "Selected species: " << _selectedSpecies << '\n';
        };
    }

    _app.addKeyListener([this](int key, int action) -> void {
        if ((action == GLFW_PRESS || action == GLFW_REPEAT) && _keyActions.contains(key))
        {
            _keyActions[key]();
        }
    });
}

void Game::setupMouseListeners()
{
    auto performPlacement = [this](int button, const std::function<void()> &action) -> void {
        const int LARGE_PATCH_THRESHOLD = 512;
        auto now = std::chrono::steady_clock::now();
        if (_patchSize >= LARGE_PATCH_THRESHOLD) {
            auto it = _lastPlacementTimes.find(button);
            if (it != _lastPlacementTimes.end())
            {
                if (now - it->second < _placementCooldown)
                {
                    return;
                }
            }
        }
        action();
        _lastPlacementTimes[button] = now;
    };

/*
    auto performPlacement = [this](int button, const std::function<void()> &action) {
        const int MAX_PATCH = 512;

        double scale = std::sqrt(static_cast<double>(_patchSize) / MAX_PATCH);
        auto cooldown = _placementCooldown * scale;

        auto now = std::chrono::steady_clock::now();
        auto it = _lastPlacementTimes.find(button);
        if (it != _lastPlacementTimes.end() && now - it->second < cooldown) return;
        action();
        _lastPlacementTimes[button] = now;
    };
*/

    _mouseActions = {
        {GLFW_MOUSE_BUTTON_LEFT,  [this, performPlacement](int gridX, int gridY) -> void { performPlacement(GLFW_MOUSE_BUTTON_LEFT, [this, gridX, gridY]() -> void { _controlThread->requestCellPlacement(gridX, gridY, _patchSize, _selectedSpecies, !_randomPlacement, _randomSpecies); }); }},
        {GLFW_MOUSE_BUTTON_RIGHT, [this, performPlacement](int gridX, int gridY) -> void { performPlacement(GLFW_MOUSE_BUTTON_RIGHT, [this, gridX, gridY]() -> void { _controlThread->requestCellPlacement(gridX, gridY, _patchSize, 0, !_randomPlacement, false); }); }}
    };

    _app.addMouseListener([this](int button, int action, [[maybe_unused]] double mx, [[maybe_unused]] double my) -> void {
        if (action == GLFW_PRESS) {
            _mouseButtonsPressed[button] = true;
            if (_mouseActions.contains(button)) {
                auto [gridX, gridY] = screenToGrid(mx, my);
                _mouseActions[button](gridX, gridY);
            }
        } else if (action == GLFW_RELEASE) {
            _mouseButtonsPressed[button] = false;
        }
    });
}

void Game::setupCursorPosListener()
{
    _app.addCursorPosListener([this](double mx, double my) -> void {
        for (const auto& [button, action] : _mouseActions) {
            if (_mouseButtonsPressed[button]) {
                auto [gridX, gridY] = screenToGrid(mx, my);
                action(gridX, gridY);
            }
        }
    });
}

auto Game::screenToGrid(const double screenX, const double screenY) const -> std::pair<int, int>
{
    double normX = screenX / _app.width();
    double normY = screenY / _app.height();

    auto [offsetX, offsetY] = _rdr.getOffset();
    float zoom = _rdr.getZoom();

    int gridX = static_cast<int>(offsetX + (normX * WIDTH / zoom));
    int gridY = static_cast<int>(offsetY + (normY * HEIGHT / zoom));

    gridX = std::clamp(gridX, 0, WIDTH - 1);
    gridY = std::clamp(gridY, 0, HEIGHT - 1);

    return {gridX, gridY};
}

void Game::run()
{
    if (!_running)
    {
        throw Error(Error::Code::GameNotInitialized);
    }

    mainLoop();
    shutdown();
}

void Game::mainLoop()
{
    auto startTime = std::chrono::high_resolution_clock::now();
    auto lastFPSLogTime = startTime;

    while (!_app.shouldClose() && _running) {
        auto frameStart = std::chrono::high_resolution_clock::now();

        if (_controlThread->isSpeedrunMode()) {
            if (!_noGraphics) {
                _sim.updateTexture();
                renderFrame();
            }

            _app.poll();
        } else {
            _controlThread->waitForRenderReady();

            if (_app.shouldClose() || !_running)
            {
                break;
            }

            if (!_noGraphics) {
                _sim.updateTexture();
                renderFrame();
            }

            _app.poll();

            _controlThread->notifyRenderComplete();
        }

        if (!_uncapFPS) {
            const double targetFrameTime = 1.0 / FPS_LIMIT;
            auto frameEnd = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double> frameDuration = frameEnd - frameStart;
            double sleepTime = targetFrameTime - frameDuration.count();
            if (sleepTime > 0.0)
            {
                std::this_thread::sleep_for(std::chrono::duration<double>(sleepTime));
            }
        }

        auto actualFrameEnd = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> totalFrameDuration = actualFrameEnd - frameStart;
        _fpsCounter->addFrame(totalFrameDuration.count());

        updateWindowTitle(getFPS(), _controlThread->getSPS(), startTime);

        if (_noGraphics) {
            auto now = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double> elapsedSinceLastLog = now - lastFPSLogTime;
            if (elapsedSinceLastLog.count() >= 1.0) {
                Logger::info() << "SPS: " << static_cast<int>(std::round(_controlThread->getSPS())) << '\n';
                lastFPSLogTime = now;
            }
        }

        Logger::flush();
    }
}

void Game::updateWindowTitle(double fps, double sps, const std::chrono::high_resolution_clock::time_point &startTime)
{
    auto currentTime = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsedTime = currentTime - startTime;

    int elapsedSeconds = static_cast<int>(elapsedTime.count());
    int hours = elapsedSeconds / 3600;
    int minutes = (elapsedSeconds % 3600) / 60;
    int seconds = elapsedSeconds % 60;

    std::ostringstream timeStream;
    if (hours > 0)
    {
        timeStream << hours << "h ";
    }
    if (minutes > 0 || hours > 0)
    {
        timeStream << std::setw(2) << std::setfill('0') << minutes << "m ";
    }
    timeStream << std::setw(2) << std::setfill('0') << seconds << "s";
    std::string timeString = timeStream.str();

    std::string fpsString = std::to_string(static_cast<int>(std::round(fps)));
    std::string spsString = std::to_string(static_cast<int>(std::round(sps)));

    std::ostringstream stepTimeStream;
    stepTimeStream << std::fixed << std::setprecision(2) << _sim.getLastStepTime();
    std::string lastStepTimeString = stepTimeStream.str();

    std::string newTitle = _baseTitle
        + " - FPS: " + fpsString
        + " - SPS: " + spsString
        + " - Time: " + timeString
        + " - Last Step Time: " + lastStepTimeString + " ms";

    if (_showAliveCellsCount) {
        int aliveCells = _sim.getAliveCellCount();
        newTitle += " - Alive Cells: " + std::to_string(aliveCells);
    }

    _app.setWindowTitle(newTitle);
}

void Game::renderFrame()
{
    _rdr.drawTexture(_sim.texture());
    _app.swapBuffers();
}

void Game::shutdown()
{
    if (_controlThread) {
        _controlThread->stop();
        _controlThread->join();
        _controlThread.reset();
    }

    _sim.destroy();
    _rdr.destroy();
    _app.terminate();
    _running.set();
}

auto Game::getFPS() const -> double
{
    return _fpsCounter ? _fpsCounter->getFPS() : 0.0;
}
