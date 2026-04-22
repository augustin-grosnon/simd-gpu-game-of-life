#version 410 core

in vec2 TexCoord;
out vec4 FragColor;

uniform usampler2D tex;
uniform vec2 offset;
uniform float zoom;

const vec3 speciesColors[11] = vec3[](
    vec3(0.0, 0.0, 0.0),  // * 0 = dead
    vec3(1.0, 1.0, 1.0),  // * 1 = white
    vec3(1.0, 0.0, 0.0),  // * 2 = red
    vec3(0.0, 1.0, 0.0),  // * 3 = green
    vec3(0.0, 0.0, 1.0),  // * 4 = blue
    vec3(1.0, 1.0, 0.0),  // * 5 = yellow
    vec3(1.0, 0.0, 1.0),  // * 6 = magenta
    vec3(0.0, 1.0, 1.0),  // * 7 = cyan
    vec3(1.0, 0.5, 0.0),  // * 8 = orange
    vec3(0.5, 0.0, 1.0),  // * 9 = purple
    vec3(0.5, 0.5, 0.5)   // * 10 = gray
);

void main()
{
    ivec2 texSize = textureSize(tex, 0);
    vec2 simCoord = offset + TexCoord * vec2(texSize) / zoom;
    ivec2 cellCoord = ivec2(floor(simCoord));

    cellCoord = clamp(cellCoord, ivec2(0), texSize - ivec2(1));

    uint speciesID = texelFetch(tex, cellCoord, 0).r;
    speciesID = clamp(speciesID, 0u, 10u);

    FragColor = vec4(speciesColors[speciesID], 1.0);
}
