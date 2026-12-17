#version 410 core

out vec2 position;

// One triangle that covers the window, with (0, 0) at the top left.
void main()
{
    position = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);

    gl_Position = vec4(position.x * 2.0 - 1.0, 1.0 - position.y * 2.0, 0.0, 1.0);
}
