#include "Viewer.hpp"

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Vector.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace Life
{

namespace
{

constexpr Vector initialSize{.x = 1024.0F, .y = 1024.0F};

constexpr auto highestSpeed = 1e6;

constexpr auto fineSpeedFactor = 1.1;

} // namespace

Viewer::Viewer(
    const Grid& grid, std::vector<EngineOption> engines, std::size_t selected
)
    : window_(initialSize, "Game of Life")
    , renderer_(grid)
    , options_(std::move(engines))
    , selected_(selected)
    , engine_(options_.at(selected).create(grid))
    , zoom_(
          std::min(
              window_.size().x / static_cast<float>(grid.width()),
              window_.size().y / static_cast<float>(grid.height())
          )
      )
{
    window_.onKey([this](int key, bool isShifted) -> void { handleKey(key, isShifted); });

    window_.onScroll([this](float amount) -> void { zoom(amount); });

    updateTitle();
}

auto Viewer::run() -> void
{
    while (window_.isOpen())
    {
        drag();

        advance();

        measureSpeed();

        renderer_.draw(engine_->grid(), origin_, window_.size() / zoom_);

        window_.showFrame();
    }
}

auto Viewer::handleKey(
    int key, bool isShifted
) -> void
{
    const auto speedFactor = isShifted ? fineSpeedFactor : 2.0;

    switch (key)
    {
    case GLFW_KEY_SPACE:
        isPaused_ = !isPaused_;
        break;

    case GLFW_KEY_RIGHT:
        isPaused_ = true;

        engine_->advance(1);
        break;

    case GLFW_KEY_UP:
        isUnlimited_ = false;

        targetSpeed_ = std::min(targetSpeed_ * speedFactor, highestSpeed);
        break;

    case GLFW_KEY_DOWN:
        isUnlimited_ = false;

        targetSpeed_ = std::max(targetSpeed_ / speedFactor, 1.0);
        break;

    case GLFW_KEY_F:
        isUnlimited_ = !isUnlimited_;
        break;

    case GLFW_KEY_ESCAPE:
        window_.close();
        break;

    case GLFW_KEY_R:
        engine_->load(
            Grid::random(engine_->grid().width(), engine_->grid().height(), std::random_device{}())
        );
        break;

    case GLFW_KEY_TAB:
        selectNextEngine();
        break;

    default:
        return;
    }

    updateTitle();
}

auto Viewer::zoom(
    float amount
) -> void
{
    const auto target = origin_ + (window_.cursor() / zoom_);

    zoom_ = std::clamp(zoom_ * std::exp2(amount / 2.0F), 1.0F / 64.0F, 64.0F);

    origin_ = target - (window_.cursor() / zoom_);
}

auto Viewer::drag() -> void
{
    const auto cursor = window_.cursor();

    if (window_.isDragging())
    {
        origin_ = origin_ - ((cursor - lastCursor_) / zoom_);
    }

    lastCursor_ = cursor;
}

auto Viewer::advance() -> void
{
    const auto budget = isUnlimited_ ? 0.040 : 0.012;

    const auto generations = dueGenerations();

    if (generations == 0)
    {
        return;
    }

    const auto start = Clock::now();

    engine_->advance(generations);

    const std::chrono::duration<double> elapsed = Clock::now() - start;

    const auto fitting = generations * budget / elapsed.count();

    generationsPerBudget_ = std::clamp(fitting, 1.0, generationsPerBudget_ * 2.0);

    measuredGenerations_ += generations;
}

auto Viewer::dueGenerations() -> int
{
    const auto now = Clock::now();

    const std::chrono::duration<double> elapsed = now - std::exchange(lastFrame_, now);

    if (isPaused_)
    {
        return 0;
    }

    if (isUnlimited_)
    {
        return static_cast<int>(generationsPerBudget_);
    }

    dueGenerations_ = std::min(
        dueGenerations_ + (targetSpeed_ * elapsed.count()), std::floor(generationsPerBudget_)
    );

    const auto whole = std::floor(dueGenerations_);

    dueGenerations_ -= whole;

    return static_cast<int>(whole);
}

auto Viewer::measureSpeed() -> void
{
    constexpr std::chrono::duration<double> period{0.5};

    const std::chrono::duration<double> elapsed = Clock::now() - measureStart_;

    if (elapsed < period)
    {
        return;
    }

    generationsPerSecond_ = static_cast<double>(measuredGenerations_) / elapsed.count();

    measuredGenerations_ = 0;

    measureStart_ = Clock::now();

    updateTitle();
}

auto Viewer::updateTitle() -> void
{
    const auto measured = std::format("{:.0f} generations/s", generationsPerSecond_);

    const auto target =
        isUnlimited_ ? std::string("fastest") : std::format("target {:.0f}", targetSpeed_);

    window_.setTitle(
        std::format(
            "{} | {} | {}", isPaused_ ? "Paused" : measured, target, options_.at(selected_).name
        )
    );
}

auto Viewer::selectNextEngine() -> void
{
    selected_ = (selected_ + 1) % options_.size();

    engine_ = options_.at(selected_).create(engine_->grid());

    generationsPerBudget_ = 1.0;
}

} // namespace Life
