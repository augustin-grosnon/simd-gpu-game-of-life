#include "Viewer.hpp"

#include "Life/Engine.hpp"
#include "Life/Grid.hpp"
#include "Vector.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <random>
#include <string>

namespace Life
{

namespace
{

constexpr Vector initialSize{.x = 1024.0F, .y = 768.0F};

constexpr auto highestSpeed = 1 << 20;

} // namespace

Viewer::Viewer(
    const Grid& grid
)
    : window_(initialSize, "Game of Life")
    , renderer_(grid)
    , options_(availableEngines())
    , engine_(options_.front().create(grid))
    , zoom_(
          std::min(
              initialSize.x / static_cast<float>(grid.width()),
              initialSize.y / static_cast<float>(grid.height())
          )
      )
{
    window_.onKey([this](int key) -> void { handleKey(key); });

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
    int key
) -> void
{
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
        generationsPerFrame_ = std::min(generationsPerFrame_ * 2, highestSpeed);
        break;

    case GLFW_KEY_DOWN:
        generationsPerFrame_ = std::max(generationsPerFrame_ / 2, 1);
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
    constexpr std::chrono::milliseconds timeBudget{8};

    if (isPaused_)
    {
        return;
    }

    const auto start = Clock::now();

    auto remaining = generationsPerFrame_;

    for (auto batch = 1; remaining > 0 && Clock::now() - start < timeBudget; batch *= 2)
    {
        const auto generations = std::min(batch, remaining);

        engine_->advance(generations);

        remaining -= generations;

        measuredGenerations_ += generations;
    }
}

auto Viewer::measureSpeed() -> void
{
    constexpr std::chrono::duration<double> period{0.5};

    const std::chrono::duration<double> elapsed = Clock::now() - measureStart_;

    if (elapsed < period)
    {
        return;
    }

    generationsPerSecond_ = measuredGenerations_ / elapsed.count();

    measuredGenerations_ = 0;

    measureStart_ = Clock::now();

    updateTitle();
}

auto Viewer::updateTitle() -> void
{
    const auto speed = isPaused_ ? std::string("Paused")
                                 : std::format("{:.0f} generations/s", generationsPerSecond_);

    window_.setTitle(std::format("Game of Life - {} - {}", speed, options_.at(selected_).name));
}

auto Viewer::selectNextEngine() -> void
{
    selected_ = (selected_ + 1) % options_.size();

    engine_ = options_.at(selected_).create(engine_->grid());
}

} // namespace Life
