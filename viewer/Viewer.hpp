#ifndef VIEWER_HPP
#define VIEWER_HPP

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Renderer.hpp"
#include "Vector.hpp"
#include "Window.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace Life
{

class Viewer
{
public:

    Viewer(const Grid& grid, std::vector<EngineOption> engines, std::size_t selected);

    auto run() -> void;

private:

    using Clock = std::chrono::steady_clock;

    auto handleKey(int key, bool isShifted) -> void;

    auto zoom(float amount) -> void;

    auto drag() -> void;

    auto advance() -> void;

    [[nodiscard]]
    auto dueGenerations() -> int;

    auto measureSpeed() -> void;

    auto updateTitle() -> void;

    auto selectNextEngine() -> void;

    Window window_;

    Renderer renderer_;

    std::vector<EngineOption> options_;

    std::size_t selected_;

    std::unique_ptr<Engine> engine_;

    Vector origin_;

    Vector lastCursor_;

    float zoom_;

    bool isPaused_ = false;

    bool isUnlimited_ = false;

    double targetSpeed_ = 60.0;

    double dueGenerations_ = 0.0;

    double generationsPerBudget_ = 1.0;

    Clock::time_point lastFrame_ = Clock::now();

    std::int64_t measuredGenerations_ = 0;

    Clock::time_point measureStart_ = Clock::now();

    double generationsPerSecond_ = 0.0;
};

} // namespace Life

#endif // VIEWER_HPP
