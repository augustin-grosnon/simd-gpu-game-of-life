#ifndef VIEWER_HPP
#define VIEWER_HPP

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"

#include <cstddef>
#include <memory>
#include <raylib.h>
#include <vector>

namespace Life
{

class Viewer
{
public:

    explicit Viewer(const Grid& grid);

    Viewer(const Viewer&) = delete;

    Viewer(Viewer&&) = delete;

    auto operator=(const Viewer&) -> Viewer& = delete;

    auto operator=(Viewer&&) -> Viewer& = delete;

    ~Viewer();

    auto run() -> void;

private:

    auto handleKeys() -> void;

    auto moveView() -> void;

    auto advance() -> void;

    auto measureSpeed() -> void;

    auto drawGrid() -> void;

    auto drawStatus() const -> void;

    auto selectNextEngine() -> void;

    [[nodiscard]]
    auto visibleCells() const -> Vector2;

    std::vector<EngineOption> options_;

    std::size_t selected_ = 0;

    std::unique_ptr<Engine> engine_;

    Texture2D cells_{};

    Shader shader_{};

    Vector2 origin_{};

    float zoom_ = 1.0F;

    bool isPaused_ = false;

    int generationsPerFrame_ = 1;

    int measuredGenerations_ = 0;

    double measureStart_ = 0.0;

    double generationsPerSecond_ = 0.0;
};

} // namespace Life

#endif // VIEWER_HPP
