#pragma once

#include <GL/glew.h>
#include <string>

namespace gol::graphics
{
    class Shader
    {
        public:
            auto create(const std::string &vsSrc, const std::string &fsSrc) -> bool;
            void use() const;
            [[nodiscard]]
            auto id() const -> GLuint;
            void destroy();

        private:
            GLuint _id = 0;
            static auto compile(GLenum type, const std::string &src) -> GLuint;
    };
}
