#include "Renderer.hpp"
#include "Parameters.hpp"
#include "Shader.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>


using gol::graphics::Renderer;
using gol::core::WIDTH;
using gol::core::HEIGHT;

auto Renderer::init() -> bool
{
    if (!loadShaders())
    {
        return false;
    }
    if (!createQuadBuffers())
    {
        return false;
    }

    _locTex = glGetUniformLocation(_shader.id(), "tex");
    _locOffset = glGetUniformLocation(_shader.id(), "offset");
    _locZoom = glGetUniformLocation(_shader.id(), "zoom");

    return true;
}

auto Renderer::loadFile(const std::string &path) -> std::string
{
    std::ifstream f(path);

    if (!f.is_open())
    {
        throw std::runtime_error("Cannot open file: " + path);
    }

    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

auto Renderer::loadShaders() -> bool
{
    std::string vs = loadFile("shaders/quad.vert");
    std::string fs = loadFile("shaders/quad.frag");
    return _shader.create(vs, fs);
}

auto Renderer::createQuadBuffers() -> bool
{
    std::array<float, 16> data = {
        -1.0f, -1.0f, 0.0f, 0.0f,
        1.0f, -1.0f, 1.0f, 0.0f,
        -1.0f,  1.0f, 0.0f, 1.0f,
        1.0f,  1.0f, 1.0f, 1.0f
    };

    glGenVertexArrays(1, &_vao);
    glGenBuffers(1, &_vbo);

    glBindVertexArray(_vao);
    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(data), data.data(), GL_STATIC_DRAW);
    configureVertexAttributes();
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    return _vao != 0 && _vbo != 0;
}

void Renderer::configureVertexAttributes()
{
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
}

auto Renderer::createTexture(int w, int h) -> GLuint
{
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, w, h, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    return t;
}

void Renderer::uploadTexture(GLuint tex, const unsigned char *data)
{
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, GL_RED_INTEGER, GL_UNSIGNED_BYTE, data);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::destroyTexture(GLuint &tex)
{
    if (tex != 0u)
    {
        glDeleteTextures(1, &tex);
        tex = 0;
    }
}

void Renderer::setOffset(int x, int y)
{
    _offsetX = x;
    _offsetY = y;
}

auto Renderer::getOffset() const -> std::pair<int, int>
{
    return std::make_pair(_offsetX, _offsetY);
}

void Renderer::moveBy(int dx, int dy)
{
    _offsetX += dx;
    _offsetY += dy;
    updateViewAfterZoomOrMove();
}

void Renderer::setZoom(float z)
{
    _zoom = z;
    updateViewAfterZoomOrMove();
}

void Renderer::zoomBy(float factor)
{
    float oldViewW = static_cast<float>(WIDTH) / _zoom;
    float oldViewH = static_cast<float>(HEIGHT) / _zoom;

    float centerX = _offsetX + (oldViewW * 0.5f);
    float centerY = _offsetY + (oldViewH * 0.5f);

    _zoom *= factor;

    float newViewW = static_cast<float>(WIDTH) / _zoom;
    float newViewH = static_cast<float>(HEIGHT) / _zoom;

    _offsetX = static_cast<int>(centerX - (newViewW * 0.5f));
    _offsetY = static_cast<int>(centerY - (newViewH * 0.5f));

    updateViewAfterZoomOrMove();
}

auto Renderer::getZoom() const -> float
{
    return _zoom;
}

void Renderer::updateViewAfterZoomOrMove()
{
    _zoom = std::clamp(_zoom, 1.0f, _maxZoom);

    int viewW = static_cast<int>(WIDTH / _zoom);
    int viewH = static_cast<int>(HEIGHT / _zoom);
    _offsetX = std::clamp(_offsetX, 0, WIDTH - viewW);
    _offsetY = std::clamp(_offsetY, 0, HEIGHT - viewH);
}

void Renderer::bindTextureUnitZero()
{
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::unbindTexture()
{
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::drawTexture(GLuint texture)
{
    glClear(GL_COLOR_BUFFER_BIT);
    _shader.use();
    bindTextureUnitZero();
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(_locTex, 0);
    glUniform2f(_locOffset, _offsetX, _offsetY);
    glUniform1f(_locZoom, _zoom);
    glBindVertexArray(_vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
    unbindTexture();
}

void Renderer::deleteQuadBuffers()
{
    if (_vbo != 0u)
    {
        glDeleteBuffers(1, &_vbo);
        _vbo = 0;
    }
    if (_vao != 0u)
    {
        glDeleteVertexArrays(1, &_vao);
        _vao = 0;
    }
}

void Renderer::destroy()
{
    _shader.destroy();
    deleteQuadBuffers();
}
