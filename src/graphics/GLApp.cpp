#include "GLApp.hpp"
#include "Logger.hpp"

#include <iostream>
#include <string>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

using gol::graphics::GLApp;
using gol::core::Logger;

void GLApp::noopErrorCallback(int /*unused*/, const char* /*unused*/) {}

auto GLApp::init(int w, int h, const std::string &title) -> bool
{
    _width = w;
    _height = h;

    if (!initializeGLFW())
    {
        return false;
    }

    setContextHints();

    if (!createWindowInternal(w, h, title))
    {
        terminateGLFW();
        return false;
    }

    glfwSetWindowUserPointer(_window, this);

    makeContextCurrentInternal();

    if (_window == nullptr)
    {
        std::cerr << "No GLFW window/context\n";
        terminateGLFW();
        return false;
    }

    Logger::debug() << "OpenGL version: "
            << glGetString(GL_VERSION)
            << '\n';

    Logger::debug() << "GLSL version: "
            << glGetString(GL_SHADING_LANGUAGE_VERSION)
            << '\n';

    if (!initializeGLEW())
    {
        destroyWindowInternal();
        terminateGLFW();
        return false;
    }

    configurePixelStore();

#ifdef UNCAP_FPS
    glfwSwapInterval(0);
#else
    glfwSwapInterval(1);
#endif

    return true;
}

auto GLApp::initializeGLFW() -> bool
{
    glfwSetErrorCallback(noopErrorCallback);
    return glfwInit() == GLFW_TRUE;
}

void GLApp::setContextHints()
{
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);

    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
}

auto GLApp::createWindowInternal(int w, int h, const std::string &title) -> bool
{
    _window = glfwCreateWindow(w, h, title.c_str(), nullptr, nullptr);
    return _window != nullptr;
}

void GLApp::makeContextCurrentInternal()
{
    if (_window != nullptr)
    {
        glfwMakeContextCurrent(_window);
    }
}

auto GLApp::initializeGLEW() -> bool
{
    glewExperimental = GL_TRUE;

    const GLenum result = glewInit();

    if (result == GLEW_ERROR_NO_GLX_DISPLAY)
    {
        return true;
    }

    if (result != GLEW_OK)
    {
        std::cerr << "GLEW initialization failed: "
                  << static_cast<unsigned int>(result)
                  << ": "
                  << reinterpret_cast<const char*>(glewGetErrorString(result))
                  << '\n';

        return false;
    }

    return true;
}

void GLApp::configurePixelStore()
{
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
}

void GLApp::poll()
{
    glfwPollEvents();
}

auto GLApp::shouldClose() const -> bool
{
    return glfwWindowShouldClose(_window) == GLFW_TRUE;
}

void GLApp::close() const
{
    if (_window != nullptr)
    {
        glfwSetWindowShouldClose(_window, GLFW_TRUE);
    }
}

void GLApp::swapBuffers()
{
    if (_window != nullptr)
    {
        glfwSwapBuffers(_window);
    }
}

auto GLApp::window() -> GLFWwindow *
{
    return _window;
}

auto GLApp::width() const -> int
{
    return _width;
}

auto GLApp::height() const -> int
{
    return _height;
}

void GLApp::setWindowTitle(const std::string &title)
{
    if (_window != nullptr)
    {
        glfwSetWindowTitle(_window, title.c_str());
    }
}

void GLApp::destroyWindowInternal()
{
    if (_window != nullptr)
    {
        glfwDestroyWindow(_window);
        _window = nullptr;
    }
}

void GLApp::terminateGLFW()
{
    glfwTerminate();
}

void GLApp::terminate()
{
    destroyWindowInternal();
    terminateGLFW();
}

void GLApp::addKeyListener(const KeyCallback &cb)
{
    _keyListeners.push_back(cb);

    if (_window != nullptr)
    {
        glfwSetKeyCallback(_window, keyCallback);
    }
}

void GLApp::addMouseListener(const MouseCallback &cb)
{
    _mouseListeners.push_back(cb);

    if (_window != nullptr)
    {
        glfwSetMouseButtonCallback(_window, mouseButtonCallback);
    }
}

void GLApp::addCursorPosListener(const CursorPosCallback &cb)
{
    _cursorPosListeners.push_back(cb);

    if (_window != nullptr)
    {
        glfwSetCursorPosCallback(_window, cursorPosCallback);
    }
}

void GLApp::keyCallback(GLFWwindow *window, int key, [[maybe_unused]] int scancode, int action, [[maybe_unused]] int mods)
{
    auto *app = reinterpret_cast<GLApp*>(glfwGetWindowUserPointer(window));

    if (app == nullptr)
    {
        return;
    }

    for (auto &cb : app->_keyListeners)
    {
        cb(key, action);
    }
}

void GLApp::mouseButtonCallback(GLFWwindow *window, int button, int action, [[maybe_unused]] int mods)
{
    auto *app = reinterpret_cast<GLApp*>(glfwGetWindowUserPointer(window));

    if (app == nullptr)
    {
        return;
    }

    double x{};
    double y{};
    glfwGetCursorPos(window, &x, &y);
    for (auto& cb : app->_mouseListeners)
    {
        cb(button, action, x, y);
    }
}

void GLApp::cursorPosCallback(GLFWwindow *window, double x, double y)
{
    auto *app = reinterpret_cast<GLApp*>(glfwGetWindowUserPointer(window));
    if (app == nullptr)
    {
        return;
    }

    for (auto& cb : app->_cursorPosListeners)
    {
        cb(x, y);
    }
}
