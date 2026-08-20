#version 410 core

in vec2 TexCoord;
out vec4 FragColor;

uniform usampler2D tex;
uniform vec2 offset;
uniform float zoom;

const vec3 stateColors[2] = vec3[](
    vec3(0.0, 0.0, 0.0),  // * black (dead)
    vec3(1.0, 1.0, 1.0)   // * white (alive)
);

void main()
{
    ivec2 texSize = textureSize(tex, 0);
    vec2 simCoord = offset + TexCoord * vec2(texSize) / zoom;
    ivec2 cellCoord = ivec2(floor(simCoord));

    cellCoord = clamp(cellCoord, ivec2(0), texSize - ivec2(1));

    uint cellState = texelFetch(tex, cellCoord, 0).r;
    cellState = clamp(cellState, 0u, 1u);

    FragColor = vec4(stateColors[cellState], 1.0);
}
