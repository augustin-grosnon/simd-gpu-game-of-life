#include "GLApp.hpp"
#include "Parameters.hpp"

using gol::graphics::GLApp;

void GLApp::noopErrorCallback(int, const char*) {}

bool GLApp::init(int w, int h, const std::string &title)
{
    _width = w;
    _height = h;

    if (!initializeGLFW()) return false;
    setContextHints();

    if (!createWindowInternal(w, h, title)) {
        terminateGLFW();
        return false;
    }

    glfwSetWindowUserPointer(_window, this);

    makeContextCurrentInternal();

    if (!initializeGLEW()) {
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

bool GLApp::initializeGLFW()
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
}

bool GLApp::createWindowInternal(int w, int h, const std::string &title)
{
    _window = glfwCreateWindow(w, h, title.c_str(), nullptr, nullptr);
    return _window != nullptr;
}

void GLApp::makeContextCurrentInternal()
{
    if (_window) glfwMakeContextCurrent(_window);
}

bool GLApp::initializeGLEW()
{
    glewExperimental = GL_TRUE;
    return glewInit() == GLEW_OK;
}

void GLApp::configurePixelStore()
{
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
}

void GLApp::poll()
{
    glfwPollEvents();
}

bool GLApp::shouldClose() const
{
    return glfwWindowShouldClose(_window) == GLFW_TRUE;
}

void GLApp::close() const
{
    if (_window)
        glfwSetWindowShouldClose(_window, GLFW_TRUE);
}

void GLApp::swapBuffers()
{
    if (_window) glfwSwapBuffers(_window);
}

GLFWwindow *GLApp::window()
{
    return _window;
}

int GLApp::width() const
{
    return _width;
}

int GLApp::height() const
{
    return _height;
}

void GLApp::setWindowTitle(const std::string &title)
{
    if (_window)
        glfwSetWindowTitle(_window, title.c_str());
}

void GLApp::destroyWindowInternal()
{
    if (_window) {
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
    if (_window)
        glfwSetKeyCallback(_window, keyCallback);
}

void GLApp::addMouseListener(const MouseCallback &cb)
{
    _mouseListeners.push_back(cb);
    if (_window)
        glfwSetMouseButtonCallback(_window, mouseButtonCallback);
}

void GLApp::addCursorPosListener(const CursorPosCallback &cb)
{
    _cursorPosListeners.push_back(cb);
    if (_window)
        glfwSetCursorPosCallback(_window, cursorPosCallback);
}

void GLApp::keyCallback(GLFWwindow *window, int key, [[maybe_unused]] int scancode, int action, [[maybe_unused]] int mods)
{
    GLApp *app = reinterpret_cast<GLApp*>(glfwGetWindowUserPointer(window));
    if (!app) return;
    for (auto &cb : app->_keyListeners)
        cb(key, action);
}

void GLApp::mouseButtonCallback(GLFWwindow *window, int button, int action, [[maybe_unused]] int mods)
{
    GLApp *app = reinterpret_cast<GLApp*>(glfwGetWindowUserPointer(window));
    if (!app) return;
    double x;
    double y;
    glfwGetCursorPos(window, &x, &y);
    for (auto& cb : app->_mouseListeners)
        cb(button, action, x, y);
}

void GLApp::cursorPosCallback(GLFWwindow *window, double x, double y)
{
    GLApp *app = reinterpret_cast<GLApp*>(glfwGetWindowUserPointer(window));
    if (!app) return;
    for (auto& cb : app->_cursorPosListeners)
        cb(x, y);
}
