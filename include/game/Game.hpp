#pragma once

#include "GLApp.hpp"
#include "ControlThread.hpp"
#include "FPSCounter.hpp"
#include "Flag.hpp"
#include "Renderer.hpp"
#include "Simulation.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace gol::game
{
    using gol::graphics::GLApp;
    using gol::graphics::Renderer;
    using gol::graphics::FPSCounter;
    using gol::engine::Simulation;
    using gol::engine::ControlThread;

    class Game
    {
        public:
            void init(const std::string &title, int numSpecies, std::optional<std::string> patternFile = std::nullopt);
            void run();
            void shutdown();

        private:
            void setupKeyListeners();
            void setupMouseListeners();
            void setupCursorPosListener();
            auto screenToGrid(double screenX, double screenY) const -> std::pair<int, int>;

            static void showHelp();
            void showCurrentSettings();

            void mainLoop();
            void updateWindowTitle(double fps, double sps, const std::chrono::high_resolution_clock::time_point &startTime);
            void renderFrame();

            auto getFPS() const -> double;

            GLApp _app;
            Renderer _rdr;
            Simulation _sim;
            std::unique_ptr<ControlThread> _controlThread;
            std::unique_ptr<FPSCounter> _fpsCounter;

            std::unordered_map<int, std::function<void()>> _keyActions;
            std::unordered_map<int, std::function<void(int, int)>> _mouseActions;
            std::unordered_map<int, bool> _mouseButtonsPressed;

            std::string _baseTitle;
            int _numSpecies = 0;
            Flag _running{};
            const float _zoomStep = 0.2f;
            int _moveSpeedMultiplier = 1;
            Flag _showAliveCellsCount{};
            Flag _uncapFPS{};
            Flag _noGraphics{};

            int _selectedSpecies = 1;
            int _patchSize = 1;
            Flag _randomPlacement{};
            Flag _randomSpecies{};
            std::unordered_map<int, std::chrono::steady_clock::time_point> _lastPlacementTimes;
            std::chrono::milliseconds _placementCooldown{20};
    };
}
