#version 410 core

in vec3 fPosition;
in vec3 fNormal;
in vec2 fTexCoords;
in vec4 fragPosLightSpace;

out vec4 fColor;

// matrices
uniform mat4 model;
uniform mat4 view;
uniform mat3 normalMatrix;

// directional light: sun by day, moon by night
uniform vec3 lightDir;
uniform vec3 lightColor;
uniform int isNight;                  // 0 = day, 1 = night

// point lights: candles
#define NR_CANDLES 7
uniform vec3 candlePos[NR_CANDLES];
uniform vec3 candleColor;

// spotlight from the camera
uniform int flashlightOn;

// 0 = smooth shading, 1 = flat shading
uniform int flatShading;

// textures
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;

// shadow maps
uniform sampler2D shadowMap;                         // sun / moon
uniform samplerCube candleShadowMaps[NR_CANDLES];    // one cube map per candle
uniform float candleFarPlane;

// fog
uniform vec3 fogColor;
uniform float fogDensity;
float fogBottom = -1.0f;   // ground level (the scene is moved down by 1)
float fogTop    = 8.0f;    // no fog above this height

float specularStrength = 0.5f;
float shininess = 32.0f;

// attenuation, Lab 8 Table 1, row d = 32
float constant  = 1.0f;
float linear    = 0.014f;
float quadratic = 0.0007f;

// eye space values shared by all the light functions
vec3 fPosEye;
vec3 normalEye;
vec3 viewDir;

vec3 ambient  = vec3(0.0f);
vec3 diffuse  = vec3(0.0f);
vec3 specular = vec3(0.0f);

// ---------------------------------------------------------------------------
// Shadows
// ---------------------------------------------------------------------------

// sun / moon shadow: 0 = lit, 1 = in shadow (soft edges from averaging 3x3 samples)
float computeShadow()
{
    // to [0, 1], like the values stored in the shadow map
    vec3 normalizedCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    normalizedCoords = normalizedCoords * 0.5f + 0.5f;

    // outside the light's box: not in shadow
    if (normalizedCoords.z > 1.0f)
        return 0.0f;

    float currentDepth = normalizedCoords.z;

    // small bias against shadow acne, bigger on surfaces at a steep angle to the light
    vec3 lightDirN = normalize(vec3(view * vec4(lightDir, 0.0f)));
    float bias = max(0.002f * (1.0f - dot(normalEye, lightDirN)), 0.0003f);

    float shadow = 0.0f;
    vec2 texelSize = 1.0f / vec2(textureSize(shadowMap, 0));
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            float closestDepth = texture(shadowMap, normalizedCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (currentDepth - bias > closestDepth) ? 1.0f : 0.0f;
        }
    }
    return shadow / 9.0f;
}

// candle shadow: compares the distance to the candle with the closest distance stored in its cube map
float computeCandleShadow(int i)
{
    vec3 fragPosWorld = vec3(model * vec4(fPosition, 1.0f));
    vec3 fromLight = fragPosWorld - candlePos[i];
    float currentDepth = length(fromLight);
    if (currentDepth > candleFarPlane)
        return 0.0f;

    float closestDepth = texture(candleShadowMaps[i], fromLight).r * candleFarPlane;
    float bias = 0.3f;
    return (currentDepth - bias > closestDepth) ? 1.0f : 0.0f;
}

// ---------------------------------------------------------------------------
// Lights
// ---------------------------------------------------------------------------

// sun or moon; the shadow only darkens the diffuse and specular parts
void addDirLight(float ambientStrength, float shadow)
{
    vec3 lightDirN = normalize(vec3(view * vec4(lightDir, 0.0f)));

    ambient += ambientStrength * lightColor;
    diffuse += (1.0f - shadow) * max(dot(normalEye, lightDirN), 0.0f) * lightColor;

    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    specular += (1.0f - shadow) * specularStrength * specCoeff * lightColor;
}

// candle i, with attenuation
void addPointLight(int i, float shadow)
{
    vec3 lightPosEye = vec3(view * vec4(candlePos[i], 1.0f));   // w = 1: it's a point
    vec3 lightDirN = normalize(lightPosEye - fPosEye);

    float dist = length(lightPosEye - fPosEye);
    float att = 1.0f / (constant + linear * dist + quadratic * dist * dist);

    ambient  += att * 0.1f * candleColor;
    diffuse  += (1.0f - shadow) * att * max(dot(normalEye, lightDirN), 0.0f) * candleColor;

    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    specular += (1.0f - shadow) * att * specularStrength * specCoeff * candleColor;
}

// flashlight: spotlight at the camera; in eye space it sits at the origin, looking down -z
void addFlashlight()
{
    vec3 flashColor = vec3(1.0f, 0.95f, 0.8f);
    vec3 spotDir    = vec3(0.0f, 0.0f, -1.0f);
    float innerCut  = cos(radians(12.0f));   // full light inside this cone
    float outerCut  = cos(radians(18.0f));   // no light outside this cone

    vec3 lightDirN = normalize(-fPosEye);
    float theta = dot(-lightDirN, spotDir);
    float intensity = clamp((theta - outerCut) / (innerCut - outerCut), 0.0f, 1.0f);
    if (intensity <= 0.0f)
        return;

    float dist = length(fPosEye);
    float att = 1.0f / (constant + linear * dist + quadratic * dist * dist);

    diffuse  += intensity * att * max(dot(normalEye, lightDirN), 0.0f) * flashColor;

    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    specular += intensity * att * specularStrength * specCoeff * flashColor;
}

// ---------------------------------------------------------------------------
// Fog
// ---------------------------------------------------------------------------

float computeFog()
{
    // distance part
    float fragmentDistance = length(fPosEye);
    float distFog = 1.0f - exp(-pow(fragmentDistance * fogDensity, 2));   // 0 near, ~1 far

    // height part: world space y of this fragment
    float worldY = vec3(model * vec4(fPosition, 1.0f)).y;
    float heightFog = clamp((fogTop - worldY) / (fogTop - fogBottom), 0.0f, 1.0f);   // 1 at ground, 0 at fogTop

    return distFog * heightFog;   // fog only where it is both far enough and low enough
}

// ---------------------------------------------------------------------------

void main()
{
    fPosEye = vec3(view * model * vec4(fPosition, 1.0f));

    if (flatShading == 1) {
        // one normal per triangle, from how the position changes between neighbouring pixels
        normalEye = normalize(cross(dFdx(fPosEye), dFdy(fPosEye)));
    } else {
        // vertex normals interpolated over the triangle
        normalEye = normalize(normalMatrix * fNormal);
    }
    viewDir = normalize(-fPosEye);

    float shadow = computeShadow();

    if (isNight == 0) {
        addDirLight(0.2f, shadow);               // sun
    } else {
        addDirLight(0.05f, shadow);              // weak moonlight
        for (int i = 0; i < NR_CANDLES; i++)
            addPointLight(i, computeCandleShadow(i));   // lights add up
    }

    if (flashlightOn == 1)
        addFlashlight();

    vec3 color = min((ambient + diffuse) * texture(diffuseTexture, fTexCoords).rgb
                     + specular * texture(specularTexture, fTexCoords).rgb, 1.0f);

    float fogAmount = computeFog();
    fColor = vec4(mix(color, fogColor, fogAmount), 1.0f);
}
