#version 410 core

in vec2 fTexCoords;
out vec4 fColor;

// the sky texture (map_Kd in the .mtl file)
uniform sampler2D diffuseTexture;
uniform float uTime;

uniform vec3 fogColor;
uniform float skyFogAmount;   // 0 = clear sky, 1 = only fog color

void main()
{
    // the texture slides slowly over time, so the clouds move
    vec2 movingUV = fTexCoords + vec2(uTime * 0.01, uTime * 0.005);

    vec4 sky = texture(diffuseTexture, movingUV);
    fColor = vec4(mix(sky.rgb, fogColor, skyFogAmount), sky.a);
}
