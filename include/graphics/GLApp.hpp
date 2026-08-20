#pragma once

#include <functional>
#include <string>
#include <vector>

#include <GL/glew.h>
#include <GLFW/glfw3.h>


namespace gol::graphics
{
    class GLApp
    {
        public:
            using KeyCallback = std::function<void(int key, int action)>;
            using MouseCallback = std::function<void(int button, int action, double x, double y)>;
            using CursorPosCallback = std::function<void(double x, double y)>;

            auto init(int w, int h, const std::string &title) -> bool;
            static void poll();
            [[nodiscard]]
            auto shouldClose() const -> bool;
            void close() const;
            void swapBuffers();
            auto window() -> GLFWwindow *;
            [[nodiscard]]
            auto width() const -> int;
            [[nodiscard]]
            auto height() const -> int;
            void setWindowTitle(const std::string &title);
            void terminate();
            void addKeyListener(const KeyCallback &cb);
            void addMouseListener(const MouseCallback &cb);
            void addCursorPosListener(const CursorPosCallback &cb);

        private:
            static void keyCallback(GLFWwindow *window, int key, int scancode, int action, int mods);
            static void mouseButtonCallback(GLFWwindow *window, int button, int action, int mods);
            static void cursorPosCallback(GLFWwindow *window, double x, double y);

            static auto initializeGLFW() -> bool;
            static void setContextHints();
            auto createWindowInternal(int w, int h, const std::string &title) -> bool;
            void makeContextCurrentInternal();
            static auto initializeGLEW() -> bool;
            static void configurePixelStore();
            void destroyWindowInternal();
            static void terminateGLFW();
            static void noopErrorCallback(int, const char*);

            GLFWwindow *_window = nullptr;
            int _width = 0;
            int _height = 0;
            std::vector<KeyCallback> _keyListeners;
            std::vector<MouseCallback> _mouseListeners;
            std::vector<CursorPosCallback> _cursorPosListeners;
    };
}
