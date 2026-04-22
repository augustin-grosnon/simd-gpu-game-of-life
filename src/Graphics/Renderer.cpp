#include "Renderer.hpp"
#include "Parameters.hpp"
#include <array>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

using gol::graphics::Renderer;
using gol::core::WIDTH;
using gol::core::HEIGHT;

bool Renderer::init()
{
    if (!loadShaders()) return false;
    if (!createQuadBuffers()) return false;

    _locTex = glGetUniformLocation(_shader.id(), "tex");
    _locOffset = glGetUniformLocation(_shader.id(), "offset");
    _locZoom = glGetUniformLocation(_shader.id(), "zoom");

    return true;
}

std::string Renderer::loadFile(const std::string &path)
{
    std::ifstream f(path);
    if (!f.is_open()) throw std::runtime_error("Cannot open file: " + path);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

bool Renderer::loadShaders()
{
    std::string vs = loadFile("shaders/quad.vert");
    std::string fs = loadFile("shaders/quad.frag");
    return _shader.create(vs, fs);
}

bool Renderer::createQuadBuffers()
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
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
}

GLuint Renderer::createTexture(int w, int h)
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
    if (tex) {
        glDeleteTextures(1, &tex);
        tex = 0;
    }
}

void Renderer::setOffset(int x, int y)
{
    _offsetX = x;
    _offsetY = y;
}

std::pair<int, int> Renderer::getOffset() const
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
    float oldViewW = float(WIDTH) / _zoom;
    float oldViewH = float(HEIGHT) / _zoom;

    float centerX = _offsetX + oldViewW * 0.5f;
    float centerY = _offsetY + oldViewH * 0.5f;

    _zoom *= factor;

    float newViewW = float(WIDTH) / _zoom;
    float newViewH = float(HEIGHT) / _zoom;

    _offsetX = int(centerX - newViewW * 0.5f);
    _offsetY = int(centerY - newViewH * 0.5f);

    updateViewAfterZoomOrMove();
}

float Renderer::getZoom() const
{
    return _zoom;
}

void Renderer::updateViewAfterZoomOrMove()
{
    _zoom = std::clamp(_zoom, 1.0f, _maxZoom);

    int viewW = int(WIDTH / _zoom);
    int viewH = int(HEIGHT / _zoom);
    _offsetX = std::clamp(_offsetX, 0, WIDTH - viewW);
    _offsetY = std::clamp(_offsetY, 0, HEIGHT - viewH);
}

void Renderer::bindTextureUnitZero() const
{
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::unbindTexture() const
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
    if (_vbo) {
        glDeleteBuffers(1, &_vbo);
        _vbo = 0;
    }
    if (_vao) {
        glDeleteVertexArrays(1, &_vao);
        _vao = 0;
    }
}

void Renderer::destroy()
{
    _shader.destroy();
    deleteQuadBuffers();
}
