#version 410 core

// candle shadow cube map: position seen from one face of the cube
layout(location=0) in vec3 vPosition;

uniform mat4 lightSpaceTrMatrix;
uniform mat4 model;

out vec3 fragPosWorld;

void main()
{
    fragPosWorld = vec3(model * vec4(vPosition, 1.0f));
    gl_Position = lightSpaceTrMatrix * vec4(fragPosWorld, 1.0f);
}
