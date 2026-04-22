#pragma once

#include "Shader.hpp"
#include <GL/glew.h>
#include <string>

namespace gol::graphics
{
    class Renderer
    {
        public:
            bool init();
            void drawTexture(GLuint texture);
            GLuint createTexture(int w, int h);
            void uploadTexture(GLuint tex, const unsigned char *data);
            void destroyTexture(GLuint &tex);
            void setOffset(int x, int y);
            std::pair<int, int> getOffset() const;
            void moveBy(int dx, int dy);
            void setZoom(float z);
            void zoomBy(float factor);
            float getZoom() const;
            void destroy();

        private:
            std::string loadFile(const std::string &path);
            bool loadShaders();
            bool createQuadBuffers();
            void configureVertexAttributes();
            void bindTextureUnitZero() const;
            void unbindTexture() const;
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
