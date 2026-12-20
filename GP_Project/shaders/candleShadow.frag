#version 410 core

in vec3 fragPosWorld;

uniform vec3 lightPos;
uniform float farPlane;

void main()
{
    // store the distance to the candle, scaled to [0, 1]
    gl_FragDepth = length(fragPosWorld - lightPos) / farPlane;
}
