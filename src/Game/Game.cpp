#include "Game.hpp"
#include <string>
#include <tbb/tick_count.h>
#include <thread>
#include "FPSCounter.hpp"
#include "Error.hpp"
#include "Parameters.hpp"
#include "Logger.hpp"
#include <cmath>

using gol::game::Game;
using gol::graphics::FPSCounter;
using gol::core::Error;
using gol::core::Logger;
using gol::core::WIDTH;
using gol::core::HEIGHT;
using gol::core::FPS_LIMIT;
using gol::core::MIN_SPECIES;
using gol::core::MAX_SPECIES;

void Game::init(const std::string &title, const int numSpecies, std::optional<std::string> patternFile)
{
    _baseTitle = title;
    _numSpecies = numSpecies;

    if (!_app.init(WIDTH, HEIGHT, title)) throw Error(Error::Code::GLInit);
    if (!_rdr.init()) throw Error(Error::Code::RendererInit);
    if (!_sim.init(_rdr, numSpecies, patternFile)) throw Error(Error::Code::SimInit);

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
        Logger::info() << line << std::endl;
}

void Game::showCurrentSettings()
{
    std::vector<std::string> settings = {
        "Current Settings:",
        "Simulation is " + std::string(_sim.isPaused() ? "Paused" : "Running"),
        "Steps per frame: " + std::to_string(_sim.getStepsPerFrame()),
        "Zoom level: " + std::to_string(_rdr.getZoom()),
        "Move speed multiplier: " + std::to_string(_moveSpeedMultiplier),
        "Offset: (" + std::to_string(_rdr.getOffset().first) + ", " + std::to_string(_rdr.getOffset().second) + ")",
        "Selected species for placement: " + std::to_string(_selectedSpecies),
        "Patch size: " + std::to_string(_patchSize),
        "Random placement mode: " + std::string(_randomPlacement ? "ON" : "OFF"),
        "Random species mode: " + std::string(_randomSpecies ? "ON" : "OFF"),
        "Alive cells count display: " + std::string(_showAliveCellsCount ? "ON" : "OFF"),
        "FPS uncap: " + std::string(_uncapFPS ? "ON" : "OFF"),
        "Speedrun mode: " + std::string(_sim.isSpeedrunMode() ? "ON" : "OFF"),
        "Graphics rendering: " + std::string(_noGraphics ? "OFF" : "ON"),
        "Number of species: " + std::to_string(_numSpecies),
        "Last simulation step time: " + std::to_string(_sim.getLastStepTime()) + " ms",
        "Alive cells count: " + std::to_string(_sim.getAliveCellCount()),
        "Current simulation step: " + std::to_string(_sim.getCurrentStep())
    };
    for (const auto& line : settings)
        Logger::info() << line << std::endl;
}

void Game::setupKeyListeners()
{
    auto move = [this](int dx, int dy) {
        int moveAmount = std::max(1, int(10 / _rdr.getZoom())) * _moveSpeedMultiplier;
        _rdr.moveBy(dx * moveAmount, dy * moveAmount);
    };

    auto toggleUncapFPS = [this]() {
        if (_sim.isSpeedrunMode()) return;
        _uncapFPS.toggle();
        glfwSwapInterval(_uncapFPS ? 0 : 1);
    };

    _keyActions = {
        {GLFW_KEY_ESCAPE,    [this]() {
            _running.unset();
            _app.close();
        }},
        {GLFW_KEY_SPACE,     [this]() { _sim.togglePause(); }},
        {GLFW_KEY_ENTER,     [this]() { _sim.executeStep(); }},
        {GLFW_KEY_UP,        [move]() { move( 0,-1); }},
        {GLFW_KEY_DOWN,      [move]() { move( 0, 1); }},
        {GLFW_KEY_LEFT,      [move]() { move(-1, 0); }},
        {GLFW_KEY_RIGHT,     [move]() { move( 1, 0); }},
        {GLFW_KEY_Q,         [this]() { _rdr.zoomBy(1.0f + _zoomStep); }},
        {GLFW_KEY_W,         [this]() { _rdr.zoomBy(1.0f / (1.0f + _zoomStep)); }},
        {GLFW_KEY_E,         [this]() { _rdr.setZoom(1.0f); _rdr.setOffset(0, 0); }},
        {GLFW_KEY_R,         [this]() { _moveSpeedMultiplier += 1; }},
        {GLFW_KEY_T,         [this]() { _moveSpeedMultiplier = std::max(1, _moveSpeedMultiplier - 1); }},
        {GLFW_KEY_Y,         [this]() { _moveSpeedMultiplier = 1; }},
        {GLFW_KEY_U,         [this]() { _sim.randomizeGrid(); }},
        {GLFW_KEY_I,         [this]() { _noGraphics.toggle(); }},
        {GLFW_KEY_A,         [this]() { _sim.setStepsPerFrame(_sim.getStepsPerFrame() * 2); }},
        {GLFW_KEY_S,         [this]() { _sim.setStepsPerFrame(std::max(1, _sim.getStepsPerFrame() / 2)); }},
        {GLFW_KEY_D,         [this]() { _sim.setStepsPerFrame(1); }},
        {GLFW_KEY_F,         [this]() { _showAliveCellsCount.toggle(); }},
        {GLFW_KEY_G,         [toggleUncapFPS]() { toggleUncapFPS(); }},
        {GLFW_KEY_H,         [this]() { showHelp(); }},
        {GLFW_KEY_L,         [this]() { showCurrentSettings(); }},
        {GLFW_KEY_N,         [this, toggleUncapFPS]() {
            if (_uncapFPS) toggleUncapFPS();
            _sim.setSpeedrunMode(!_sim.isSpeedrunMode());
        }},
        {GLFW_KEY_Z,         [this]() { _patchSize = std::min(512, _patchSize * 2); }},
        {GLFW_KEY_X,         [this]() { _patchSize = std::max(1, _patchSize / 2); }},
        {GLFW_KEY_C,         [this]() { _patchSize = 1; }},
        {GLFW_KEY_V,         [this]() { _randomPlacement.toggle(); }},
        {GLFW_KEY_B,         [this]() { _randomSpecies.toggle(); }}
    };

    for (int i = 1; i <= _numSpecies; ++i) {
        int key = GLFW_KEY_0 + (i % 10);
        _keyActions[key] = [this, i]() {
            _selectedSpecies = i;
            Logger::info() << "Selected species: " << _selectedSpecies << std::endl;
        };
    }

    _app.addKeyListener([this](int key, int action) {
        if ((action == GLFW_PRESS || action == GLFW_REPEAT) && _keyActions.contains(key))
            _keyActions[key]();
    });
}

void Game::setupMouseListeners()
{
    auto performPlacement = [this](int button, const std::function<void()> &action) {
        const int MAX_PATCH = 512;

        double scale = std::sqrt(static_cast<double>(_patchSize) / MAX_PATCH);
        double cooldown = _placementCooldownSeconds * scale;

        auto now = tbb::tick_count::now();
        auto it = _lastPlacementTimes.find(button);
        if (it != _lastPlacementTimes.end() && (now - it->second).seconds() < cooldown) return;
        action();
        _lastPlacementTimes[button] = now;
    };

    _mouseActions = {
        {GLFW_MOUSE_BUTTON_LEFT,  [this, performPlacement](int gridX, int gridY) { performPlacement(GLFW_MOUSE_BUTTON_LEFT, [this, gridX, gridY]() { _sim.placeCells(gridX, gridY, _patchSize, _selectedSpecies, !_randomPlacement, _randomSpecies); }); }},
        {GLFW_MOUSE_BUTTON_RIGHT, [this, performPlacement](int gridX, int gridY) { performPlacement(GLFW_MOUSE_BUTTON_RIGHT, [this, gridX, gridY]() { _sim.placeCells(gridX, gridY, _patchSize, 0, !_randomPlacement, false); }); }}
    };

    _app.addMouseListener([this](int button, int action, [[maybe_unused]] double mx, [[maybe_unused]] double my) {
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
    _app.addCursorPosListener([this](double mx, double my) {
        for (const auto& [button, action] : _mouseActions) {
            if (_mouseButtonsPressed[button]) {
                auto [gridX, gridY] = screenToGrid(mx, my);
                action(gridX, gridY);
            }
        }
    });
}

std::pair<int, int> Game::screenToGrid(const double screenX, const double screenY) const
{
    double normX = screenX / _app.width();
    double normY = screenY / _app.height();

    auto [offsetX, offsetY] = _rdr.getOffset();
    float zoom = _rdr.getZoom();

    int gridX = static_cast<int>(offsetX + normX * WIDTH / zoom);
    int gridY = static_cast<int>(offsetY + normY * HEIGHT / zoom);

    gridX = std::clamp(gridX, 0, WIDTH - 1);
    gridY = std::clamp(gridY, 0, HEIGHT - 1);

    return {gridX, gridY};
}

void Game::run()
{
    if (!_running) throw Error(Error::Code::GameNotInitialized);
    mainLoop();
    shutdown();
}

void Game::mainLoop()
{
    auto startTime = tbb::tick_count::now();
    auto lastFPSLogTime = startTime;
    auto lastTitleUpdate = startTime;
    constexpr double TITLE_UPDATE_INTERVAL = 0.1;

    while (!_app.shouldClose() && _running) {
        auto frameStart = tbb::tick_count::now();

        _sim.processPendingCellPlacements();

        _sim.stepBy(_sim.getStepsPerFrame());

        if (!_noGraphics) {
            _sim.updateTexture();
            renderFrame();
        }

        _app.poll();

        auto frameEnd = tbb::tick_count::now();
        double totalFrameDuration = (frameEnd - frameStart).seconds();
        _fpsCounter->addFrame(totalFrameDuration);

        double timeSinceLastTitle = (frameEnd - lastTitleUpdate).seconds();
        if (timeSinceLastTitle >= TITLE_UPDATE_INTERVAL) {
            updateWindowTitle(getFPS(), _sim.getSPS(), startTime);
            lastTitleUpdate = frameEnd;
        }

        if (_noGraphics) {
            auto now = tbb::tick_count::now();
            double elapsedSinceLastLog = (now - lastFPSLogTime).seconds();
            if (elapsedSinceLastLog >= 1.0) {
                Logger::info() << "SPS: " << static_cast<int>(std::round(_sim.getSPS())) << std::endl;
                lastFPSLogTime = now;
            }
        }

        Logger::flush();
    }
}

void Game::updateWindowTitle(double fps, double sps, const tbb::tick_count &startTime)
{
    auto currentTime = tbb::tick_count::now();
    double elapsedTime = (currentTime - startTime).seconds();

    int elapsedSeconds = static_cast<int>(elapsedTime);
    int hours = elapsedSeconds / 3600;
    int minutes = (elapsedSeconds % 3600) / 60;
    int seconds = elapsedSeconds % 60;

    std::ostringstream timeStream;
    if (hours > 0) timeStream << hours << "h ";
    if (minutes > 0 || hours > 0) timeStream << std::setw(2) << std::setfill('0') << minutes << "m ";
    timeStream << std::setw(2) << std::setfill('0') << seconds << "s";
    std::string timeString = timeStream.str();

    std::string fpsString = std::to_string(static_cast<int>(std::round(fps)));
    std::string spsString = std::to_string(static_cast<int>(std::round(sps)));

#ifdef DEBUG
    std::ostringstream stepTimeStream;
    stepTimeStream << std::fixed << std::setprecision(2) << _sim.getLastStepTime();
    std::string lastStepTimeString = stepTimeStream.str();

    std::string newTitle = _baseTitle
        + " - FPS: " + fpsString
        + " - SPS: " + spsString
        + " - Time: " + timeString
        + " - Last Step Time: " + lastStepTimeString + " ms";
#else
    std::string newTitle = _baseTitle
        + " - FPS: " + fpsString
        + " - SPS: " + spsString
        + " - Time: " + timeString;
#endif

    if (_showAliveCellsCount) {
        int aliveCells = _sim.getAliveCellCount();
        newTitle += " - Alive Cells: " + std::to_string(aliveCells);
    }

    _app.setWindowTitle(newTitle.c_str());
}

void Game::renderFrame()
{
    _rdr.drawTexture(_sim.texture());
    _app.swapBuffers();
}

void Game::shutdown()
{
    _sim.destroy();
    _rdr.destroy();
    _app.terminate();
    _running.set();
}

double Game::getFPS() const
{
    return _fpsCounter ? _fpsCounter->getFPS() : 0.0;
}
