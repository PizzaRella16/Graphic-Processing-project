#version 410 core

in vec2 fTexCoords;
out vec4 fColor;

// Model3D binds your .mtl map_Kd texture to the uniform name "diffuseTexture"
uniform sampler2D diffuseTexture;
uniform float uTime;

void main()
{
    vec2 movingUV = fTexCoords + vec2(uTime * 0.01, uTime * 0.005);
    fColor = texture(diffuseTexture, movingUV);
}