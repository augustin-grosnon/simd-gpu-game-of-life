#version 330

// Each texel holds 32 cells, 8 in each channel.
uniform sampler2D texture0;
uniform vec2 origin;
uniform vec2 visibleCells;
uniform ivec2 gridSize;
uniform int paddingTexels;

in vec2 fragTexCoord;

out vec4 finalColor;

const vec3 alive = vec3(0.95, 0.93, 0.86);
const vec3 dead = vec3(0.07, 0.08, 0.10);
const vec3 outside = vec3(0.15, 0.16, 0.19);

void main()
{
    ivec2 cell = ivec2(floor(origin + fragTexCoord * visibleCells));

    if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, gridSize)))
    {
        finalColor = vec4(outside, 1.0);

        return;
    }

    vec4 texel = texelFetch(texture0, ivec2(paddingTexels + cell.x / 32, cell.y), 0);

    int bits = int(texel[(cell.x % 32) / 8] * 255.0 + 0.5);

    bool isAlive = ((bits >> (cell.x % 8)) & 1) != 0;

    finalColor = vec4(isAlive ? alive : dead, 1.0);
}
