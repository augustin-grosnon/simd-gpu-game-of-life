#ifndef VIEWER_HPP
#define VIEWER_HPP

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Renderer.hpp"
#include "Vector.hpp"
#include "Window.hpp"

#include <chrono>
#include <cstddef>
#include <memory>
#include <vector>

namespace Life
{

class Viewer
{
public:

    explicit Viewer(const Grid& grid);

    auto run() -> void;

private:

    using Clock = std::chrono::steady_clock;

    auto handleKey(int key) -> void;

    auto zoom(float amount) -> void;

    auto drag() -> void;

    auto advance() -> void;

    auto measureSpeed() -> void;

    auto updateTitle() -> void;

    auto selectNextEngine() -> void;

    Window window_;

    Renderer renderer_;

    std::vector<EngineOption> options_;

    std::size_t selected_ = 0;

    std::unique_ptr<Engine> engine_;

    Vector origin_;

    Vector lastCursor_;

    float zoom_;

    bool isPaused_ = false;

    int generationsPerFrame_ = 1;

    int measuredGenerations_ = 0;

    Clock::time_point measureStart_ = Clock::now();

    double generationsPerSecond_ = 0.0;
};

} // namespace Life

#endif // VIEWER_HPP
