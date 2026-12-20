#version 410 core

// rain drops are lines already in world space, so there is no model matrix
layout(location = 0) in vec3 vPosition;

uniform mat4 view;
uniform mat4 projection;

void main()
{
    gl_Position = projection * view * vec4(vPosition, 1.0);
}
