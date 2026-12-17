#ifndef RENDERER_HPP
#define RENDERER_HPP

#include "Life/Grid.hpp"
#include "Vector.hpp"

#include <GL/glew.h>

namespace Life
{

class Renderer
{
public:

    explicit Renderer(const Grid& grid);

    Renderer(const Renderer&) = delete;

    Renderer(Renderer&&) = delete;

    auto operator=(const Renderer&) -> Renderer& = delete;

    auto operator=(Renderer&&) -> Renderer& = delete;

    ~Renderer();

    auto draw(const Grid& grid, Vector origin, Vector visibleCells) const -> void;

private:

    GLuint program_;

    GLint originLocation_;

    GLint visibleCellsLocation_;

    GLuint vertexArray_ = 0;

    GLuint texture_ = 0;
};

} // namespace Life

#endif // RENDERER_HPP
