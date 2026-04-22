#pragma once

#include "GLApp.hpp"
#include "Renderer.hpp"
#include "Simulation.hpp"
#include "FPSCounter.hpp"
#include "Flag.hpp"
#include <string>
#include <optional>
#include <unordered_map>
#include <functional>
#include <memory>
#include <tbb/tick_count.h>

namespace gol::game
{
    using gol::graphics::GLApp;
    using gol::graphics::Renderer;
    using gol::graphics::FPSCounter;
    using gol::engine::Simulation;

    class Game
    {
        public:
            void init(const std::string &title, const int numSpecies, std::optional<std::string> patternFile = std::nullopt);
            void run();
            void shutdown();

        private:
            void setupKeyListeners();
            void setupMouseListeners();
            void setupCursorPosListener();
            std::pair<int, int> screenToGrid(const double screenX, const double screenY) const;

            void showHelp();
            void showCurrentSettings();

            void mainLoop();
            void updateWindowTitle(double fps, double sps, const tbb::tick_count &startTime);
            void renderFrame();

            double getFPS() const;

            GLApp _app;
            Renderer _rdr;
            Simulation _sim;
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
            std::unordered_map<int, tbb::tick_count> _lastPlacementTimes;
            double _placementCooldownSeconds{0.02};
    };
}
