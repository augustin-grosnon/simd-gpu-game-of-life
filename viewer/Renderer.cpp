#include "Renderer.hpp"

#include "Life/Grid.hpp"
#include "Shaders.hpp"
#include "Vector.hpp"

#include <GL/glew.h>
#include <array>
#include <stdexcept>

namespace Life
{

namespace
{

constexpr auto texelsPerBlock = 2;

auto attachShader(
    GLuint program, GLenum type, const char* source
) -> void
{
    const auto shader = glCreateShader(type);

    glShaderSource(shader, 1, &source, nullptr);

    glCompileShader(shader);

    glAttachShader(program, shader);

    glDeleteShader(shader);
}

auto createProgram() -> GLuint
{
    const auto program = glCreateProgram();

    attachShader(program, GL_VERTEX_SHADER, vertexShader);

    attachShader(program, GL_FRAGMENT_SHADER, fragmentShader);

    glLinkProgram(program);

    auto isLinked = GL_FALSE;

    glGetProgramiv(program, GL_LINK_STATUS, &isLinked);

    if (isLinked == GL_FALSE)
    {
        std::array<char, 1024> log{};

        glGetProgramInfoLog(program, log.size(), nullptr, log.data());

        throw std::runtime_error(log.data());
    }

    return program;
}

} // namespace

Renderer::Renderer(
    const Grid& grid
)
    : program_(createProgram())
    , originLocation_(glGetUniformLocation(program_, "origin"))
    , visibleCellsLocation_(glGetUniformLocation(program_, "visibleCells"))
{
    auto largestSide = 0;

    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &largestSide);

    if (grid.height() > largestSide)
    {
        throw std::runtime_error("The grid is too large for an OpenGL texture");
    }

    glUseProgram(program_);

    glGenVertexArrays(1, &vertexArray_);

    glBindVertexArray(vertexArray_);

    glGenTextures(1, &texture_);

    glBindTexture(GL_TEXTURE_2D, texture_);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glPixelStorei(GL_UNPACK_ROW_LENGTH, grid.stride() * texelsPerBlock);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_R32UI,
        grid.blocksPerRow() * texelsPerBlock,
        grid.height(),
        0,
        GL_RED_INTEGER,
        GL_UNSIGNED_INT,
        nullptr
    );
}

Renderer::~Renderer()
{
    glDeleteTextures(1, &texture_);

    glDeleteVertexArrays(1, &vertexArray_);

    glDeleteProgram(program_);
}

auto Renderer::draw(
    const Grid& grid, Vector origin, Vector visibleCells
) const -> void
{
    glTexSubImage2D(
        GL_TEXTURE_2D,
        0,
        0,
        0,
        grid.blocksPerRow() * texelsPerBlock,
        grid.height(),
        GL_RED_INTEGER,
        GL_UNSIGNED_INT,
        grid.row(0)
    );

    glUniform2f(originLocation_, origin.x, origin.y);

    glUniform2f(visibleCellsLocation_, visibleCells.x, visibleCells.y);

    glDrawArrays(GL_TRIANGLES, 0, 3);
}

} // namespace Life
