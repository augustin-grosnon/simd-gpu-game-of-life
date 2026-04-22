#pragma once

#include <GL/glew.h>
#include <string>

namespace gol::graphics
{
    class Shader
    {
        public:
            bool create(const std::string &vsSrc, const std::string &fsSrc);
            void use() const;
            GLuint id() const;
            void destroy();

        private:
            GLuint _id = 0;
            GLuint compile(GLenum type, const std::string &src);
    };
}
