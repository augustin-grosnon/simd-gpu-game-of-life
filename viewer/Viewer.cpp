#include "Viewer.hpp"

#include "GridShader.hpp"
#include "Life/Engine.hpp"
#include "Life/Grid.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <random>
#include <raylib.h>
#include <raymath.h>
#include <string>

namespace Life
{

namespace
{

constexpr auto texelsPerBlock = 2;

constexpr auto highestSpeed = 1 << 20;

auto formatSpeed(
    double generationsPerSecond
) -> std::string
{
    return generationsPerSecond < 10'000.0 ? std::format("{:.0f}", generationsPerSecond)
                                           : std::format("{:.0f}k", generationsPerSecond / 1000.0);
}

} // namespace

Viewer::Viewer(
    const Grid& grid
)
    : options_(availableEngines())
    , engine_(options_.front().create(grid))
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);

    InitWindow(1024, 768, "gosperf");

    const Image image{
        .data = nullptr,
        .width = grid.stride() * texelsPerBlock,
        .height = grid.height(),
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};

    cells_ = LoadTextureFromImage(image);

    shader_ = LoadShaderFromMemory(nullptr, gridShader);

    const std::array gridSize{grid.width(), grid.height()};

    SetShaderValue(
        shader_, GetShaderLocation(shader_, "gridSize"), gridSize.data(), SHADER_UNIFORM_IVEC2
    );

    constexpr auto paddingTexels = Grid::padding * texelsPerBlock;

    SetShaderValue(
        shader_, GetShaderLocation(shader_, "paddingTexels"), &paddingTexels, SHADER_UNIFORM_INT
    );

    zoom_ = std::min(
        static_cast<float>(GetScreenWidth()) / static_cast<float>(grid.width()),
        static_cast<float>(GetScreenHeight()) / static_cast<float>(grid.height())
    );
}

Viewer::~Viewer()
{
    UnloadShader(shader_);

    UnloadTexture(cells_);

    CloseWindow();
}

auto Viewer::run() -> void
{
    while (!WindowShouldClose())
    {
        handleKeys();

        moveView();

        advance();

        measureSpeed();

        BeginDrawing();

        drawGrid();

        drawStatus();

        EndDrawing();
    }
}

auto Viewer::handleKeys() -> void
{
    if (IsKeyPressed(KEY_SPACE))
    {
        isPaused_ = !isPaused_;
    }

    if (IsKeyPressed(KEY_RIGHT))
    {
        isPaused_ = true;

        engine_->advance(1);
    }

    if (IsKeyPressed(KEY_UP))
    {
        generationsPerFrame_ = std::min(generationsPerFrame_ * 2, highestSpeed);
    }

    if (IsKeyPressed(KEY_DOWN))
    {
        generationsPerFrame_ = std::max(generationsPerFrame_ / 2, 1);
    }

    if (IsKeyPressed(KEY_R))
    {
        const auto& grid = engine_->grid();

        engine_->load(Grid::random(grid.width(), grid.height(), std::random_device{}()));
    }

    if (IsKeyPressed(KEY_TAB))
    {
        selectNextEngine();
    }
}

auto Viewer::moveView() -> void
{
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        origin_ -= GetMouseDelta() / zoom_;
    }

    const auto wheel = GetMouseWheelMove();

    if (wheel == 0.0F)
    {
        return;
    }

    const auto target = origin_ + (GetMousePosition() / zoom_);

    zoom_ = std::clamp(zoom_ * std::exp2(wheel / 2.0F), 1.0F / 64.0F, 64.0F);

    origin_ = target - (GetMousePosition() / zoom_);
}

auto Viewer::advance() -> void
{
    constexpr auto timeBudget = 1.0 / 120.0;

    if (isPaused_)
    {
        return;
    }

    const auto start = GetTime();

    auto remaining = generationsPerFrame_;

    for (auto batch = 1; remaining > 0 && GetTime() - start < timeBudget; batch *= 2)
    {
        const auto generations = std::min(batch, remaining);

        engine_->advance(generations);

        remaining -= generations;

        measuredGenerations_ += generations;
    }
}

auto Viewer::measureSpeed() -> void
{
    constexpr auto period = 0.5;

    const auto elapsed = GetTime() - measureStart_;

    if (elapsed < period)
    {
        return;
    }

    generationsPerSecond_ = measuredGenerations_ / elapsed;

    measuredGenerations_ = 0;

    measureStart_ = GetTime();
}

auto Viewer::drawGrid() -> void
{
    UpdateTexture(cells_, engine_->grid().row(0) - Grid::padding);

    const auto visible = visibleCells();

    SetShaderValue(shader_, GetShaderLocation(shader_, "origin"), &origin_, SHADER_UNIFORM_VEC2);

    SetShaderValue(
        shader_, GetShaderLocation(shader_, "visibleCells"), &visible, SHADER_UNIFORM_VEC2
    );

    BeginShaderMode(shader_);

    DrawTexturePro(
        cells_,
        {.x = 0.0F,
         .y = 0.0F,
         .width = static_cast<float>(cells_.width),
         .height = static_cast<float>(cells_.height)},
        {.x = 0.0F,
         .y = 0.0F,
         .width = static_cast<float>(GetScreenWidth()),
         .height = static_cast<float>(GetScreenHeight())},
        {},
        0.0F,
        WHITE
    );

    EndShaderMode();
}

auto Viewer::drawStatus() const -> void
{
    constexpr Color background{.r = 18, .g = 20, .b = 26, .a = 230};

    constexpr Color text{.r = 242, .g = 237, .b = 219, .a = 255};

    const auto speed = isPaused_ ? std::string("Paused") : formatSpeed(generationsPerSecond_);

    const auto detail =
        std::format("{}{}", isPaused_ ? "" : "generations/s   ", options_.at(selected_).name);

    const auto speedWidth = MeasureText(speed.c_str(), 30);

    const auto y = GetScreenHeight() - 46;

    DrawRectangle(0, y, speedWidth + MeasureText(detail.c_str(), 20) + 42, 46, background);

    DrawText(speed.c_str(), 16, y + 9, 30, text);

    DrawText(detail.c_str(), speedWidth + 26, y + 16, 20, text);
}

auto Viewer::selectNextEngine() -> void
{
    selected_ = (selected_ + 1) % options_.size();

    engine_ = options_.at(selected_).create(engine_->grid());
}

auto Viewer::visibleCells() const -> Vector2
{
    return {
        .x = static_cast<float>(GetScreenWidth()) / zoom_,
        .y = static_cast<float>(GetScreenHeight()) / zoom_};
}

} // namespace Life
