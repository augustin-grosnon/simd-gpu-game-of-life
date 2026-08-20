#pragma once

#include "Shader.hpp"

#include <string>
#include <utility>

#include <GL/glew.h>


namespace gol::graphics
{
    class Renderer
    {
        public:
            auto init() -> bool;
            void drawTexture(GLuint texture);
            auto createTexture(int w, int h) -> GLuint;
            static void uploadTexture(GLuint tex, const unsigned char *data);
            static void destroyTexture(GLuint &tex);
            void setOffset(int x, int y);
            [[nodiscard]]
            auto getOffset() const -> std::pair<int, int>;
            void moveBy(int dx, int dy);
            void setZoom(float z);
            void zoomBy(float factor);
            [[nodiscard]]
            auto getZoom() const -> float;
            void destroy();

        private:
            static auto loadFile(const std::string &path) -> std::string;
            auto loadShaders() -> bool;
            auto createQuadBuffers() -> bool;
            static void configureVertexAttributes();
            static void bindTextureUnitZero();
            static void unbindTexture();
            void deleteQuadBuffers();
            void updateViewAfterZoomOrMove();

            GLuint _vao = 0;
            GLuint _vbo = 0;
            Shader _shader;
            GLint _locTex = -1;
            GLint _locOffset = -1;
            GLint _locZoom = -1;

            float _zoom = 1.0f;
            const float _maxZoom = 50.0f;
            int _offsetX = 0;
            int _offsetY = 0;
    };
}
