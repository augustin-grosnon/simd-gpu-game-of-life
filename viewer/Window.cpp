#include "Window.hpp"

#include "Vector.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>

namespace Life
{

namespace
{

auto windowOf(
    GLFWwindow* handle
) -> Window&
{
    return *static_cast<Window*>(glfwGetWindowUserPointer(handle));
}

} // namespace

Window::Window(
    Vector size, const std::string& title
)
{
    if (glfwInit() == GLFW_FALSE)
    {
        throw std::runtime_error("Cannot start GLFW");
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);

    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);

    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    handle_ = glfwCreateWindow(
        static_cast<int>(size.x), static_cast<int>(size.y), title.c_str(), nullptr, nullptr
    );

    if (handle_ == nullptr)
    {
        glfwTerminate();

        throw std::runtime_error("Cannot open a window with OpenGL 4.1");
    }

    glfwMakeContextCurrent(handle_);

    glfwSwapInterval(1);

    glfwSetWindowUserPointer(handle_, this);

    if (const auto result = glewInit(); result != GLEW_OK && result != GLEW_ERROR_NO_GLX_DISPLAY)
    {
        glfwTerminate();

        throw std::runtime_error("Cannot load the OpenGL functions");
    }
}

Window::~Window()
{
    glfwTerminate();
}

auto Window::onKey(
    std::function<void(int key, bool isShifted)> listener
) -> void
{
    keyListener_ = std::move(listener);

    glfwSetKeyCallback(
        handle_, [](GLFWwindow* handle, int key, int, int action, int modifiers) -> void {
            if (action != GLFW_RELEASE)
            {
                windowOf(handle).keyListener_(key, (modifiers & GLFW_MOD_SHIFT) != 0);
            }
        }
    );
}

auto Window::onScroll(
    std::function<void(float amount)> listener
) -> void
{
    scrollListener_ = std::move(listener);

    glfwSetScrollCallback(handle_, [](GLFWwindow* handle, double, double amount) -> void {
        windowOf(handle).scrollListener_(static_cast<float>(amount));
    });
}

auto Window::showFrame() -> void
{
    glfwSwapBuffers(handle_);

    glfwPollEvents();

    auto width = 0;

    auto height = 0;

    glfwGetFramebufferSize(handle_, &width, &height);

    glViewport(0, 0, width, height);
}

auto Window::setTitle(
    const std::string& title
) -> void
{
    glfwSetWindowTitle(handle_, title.c_str());
}

auto Window::close() -> void
{
    glfwSetWindowShouldClose(handle_, GLFW_TRUE);
}

auto Window::isOpen() const -> bool
{
    return glfwWindowShouldClose(handle_) == GLFW_FALSE;
}

auto Window::isDragging() const -> bool
{
    return glfwGetMouseButton(handle_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
}

auto Window::cursor() const -> Vector
{
    auto x = 0.0;

    auto y = 0.0;

    glfwGetCursorPos(handle_, &x, &y);

    return {.x = static_cast<float>(x), .y = static_cast<float>(y)};
}

auto Window::size() const -> Vector
{
    auto width = 0;

    auto height = 0;

    glfwGetWindowSize(handle_, &width, &height);

    return {.x = static_cast<float>(width), .y = static_cast<float>(height)};
}

} // namespace Life
