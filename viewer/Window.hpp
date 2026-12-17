#ifndef WINDOW_HPP
#define WINDOW_HPP

#include "Vector.hpp"

#include <functional>
#include <string>

struct GLFWwindow;

namespace Life
{

class Window
{
public:

    Window(Vector size, const std::string& title);

    Window(const Window&) = delete;

    Window(Window&&) = delete;

    auto operator=(const Window&) -> Window& = delete;

    auto operator=(Window&&) -> Window& = delete;

    ~Window();

    auto onKey(std::function<void(int key, bool isShifted)> listener) -> void;

    auto onScroll(std::function<void(float amount)> listener) -> void;

    auto showFrame() -> void;

    auto setTitle(const std::string& title) -> void;

    auto close() -> void;

    [[nodiscard]]
    auto isOpen() const -> bool;

    [[nodiscard]]
    auto isDragging() const -> bool;

    [[nodiscard]]
    auto cursor() const -> Vector;

    [[nodiscard]]
    auto size() const -> Vector;

private:

    GLFWwindow* handle_ = nullptr;

    std::function<void(int key, bool isShifted)> keyListener_;

    std::function<void(float amount)> scrollListener_;
};

} // namespace Life

#endif // WINDOW_HPP
