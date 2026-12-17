#version 410 core

// Each texel holds 32 cells, the lowest bit is the leftmost cell.
uniform usampler2D cells;
uniform vec2 origin;
uniform vec2 visibleCells;

in vec2 position;

out vec4 color;

const vec3 alive = vec3(0.95, 0.93, 0.86);
const vec3 dead = vec3(0.07, 0.08, 0.10);
const vec3 outside = vec3(0.15, 0.16, 0.19);

void main()
{
    ivec2 gridSize = textureSize(cells, 0) * ivec2(32, 1);

    ivec2 cell = ivec2(floor(origin + position * visibleCells));

    if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, gridSize)))
    {
        color = vec4(outside, 1.0);

        return;
    }

    uint texel = texelFetch(cells, ivec2(cell.x / 32, cell.y), 0).r;

    bool isAlive = ((texel >> (cell.x % 32)) & 1u) != 0u;

    color = vec4(isAlive ? alive : dead, 1.0);
}
