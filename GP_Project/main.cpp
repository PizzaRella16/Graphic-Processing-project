/*
Istrate Oana Georgia Cristiana

Graphic Processing project 2026

group 30432/1
*/

// ============================================================================
// Includes
// ============================================================================

// OpenGL extensions
#if defined (__APPLE__)
#define GLFW_INCLUDE_GLCOREARB
#define GL_SILENCE_DEPRECATION
#else
#define GLEW_STATIC
#include <GL/glew.h>
#endif

// window, keyboard and mouse
#include <GLFW/glfw3.h>

// math (vectors, matrices, transformations)
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

// project classes
#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>

// ============================================================================
// Window, timing and matrices
// ============================================================================

gps::Window myWindow;

// time between two frames, used to keep movement and animations independent of FPS
float deltaTime = 0.0f;
float lastFrame = 0.0f;

glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

float fov = 55.0f;   // vertical field of view in degrees

// uniform locations in the main shader
GLint modelLoc;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;
GLint isNightLoc;
GLint fogColorLoc;
GLint fogDensityLoc;
GLint lightSpaceTrMatrixLoc;
GLint flashlightOnLoc;
GLint flatShadingLoc;

// ============================================================================
// Shaders
// ============================================================================

gps::Shader myBasicShader;      // lighting, shadows, fog (all objects)
gps::Shader skyShader;          // sky dome
gps::Shader rainShader;         // rain lines
gps::Shader depthMapShader;     // sun shadow map
gps::Shader candleDepthShader;  // candle shadow cube maps

// ============================================================================
// Models
// ============================================================================

gps::Model3D ground;         // the whole picnic scene, exported from Blender
gps::Model3D sky_light;      // day sky
gps::Model3D sky_night;      // night sky
gps::Model3D houseDoor;
gps::Model3D mokaPot;
gps::Model3D coffeeStream;
gps::Model3D coffeeSurface;
gps::Model3D gummyBear;

// the scene is drawn 1 unit lower, so every model placed in it uses the same offset
const glm::vec3 sceneOffset = glm::vec3(0.0f, -1.0f, 0.0f);

// ============================================================================
// Camera, movement and collisions
// ============================================================================

// the scene is in Blender units (the house is about 36 units wide and 21 tall),
// so the camera starts back from the house, looking at it
const glm::vec3 cameraStartPosition = glm::vec3(-4.0f, 6.0f, -3.0f);
const glm::vec3 cameraStartTarget   = glm::vec3(21.0f, 4.0f, 22.0f);

gps::Camera myCamera(
    cameraStartPosition,
    cameraStartTarget,
    glm::vec3(0.0f, 1.0f, 0.0f));

// speeds in units per second
float flySpeed = 25.0f;
float walkSpeed = 10.0f;
float groundLevel = -1.0f;

// mouse look: the camera only turns while the left button is held
bool leftMouseDown = false;
double lastX = 0.0, lastY = 0.0;
float mouseSensitivity = 0.15f;

// starting yaw and pitch, taken from the starting direction (inverse of Camera::rotate)
glm::vec3 cameraStartFront = glm::normalize(cameraStartTarget - cameraStartPosition);
float camYaw = glm::degrees(atan2(cameraStartFront.z, cameraStartFront.x));
float camPitch = glm::degrees(asin(cameraStartFront.y));

// keys that are held down (for continuous actions like walking)
GLboolean pressedKeys[1024];

// collision boxes for the objects in the scene
std::vector<gps::AABB> colliders;

// height of the floor under (x, z): the top of the highest box under that point
float getGroundHeight(float x, float z) {
    float h = groundLevel;
    for (const gps::AABB& b : colliders) {
        if (b.inHouseSpace) continue;   // wall boxes are in house space, not world x/z
        if (x >= b.min.x && x <= b.max.x && z >= b.min.z && z <= b.max.z)
            h = std::max(h, b.max.y);
    }
    return h;
}

// ============================================================================
// Intro animation (camera flight at startup)
// ============================================================================

const float INTRO_SECONDS = 12.0f;
float introTime = 0.0f;   // seconds played so far

// points the camera flies through, and where it looks at each of them;
// the last point is the normal starting view, so the player takes over smoothly
const int NR_INTRO_KEYS = 5;
const glm::vec3 introPos[NR_INTRO_KEYS] = {
    glm::vec3(100.0f, 80.0f, 100.0f),
    glm::vec3(-100.0f, 70.0f, 80.0f),
    glm::vec3(-90.0f, 50.0f, -90.0f),
    glm::vec3(-40.0f, 30.0f, -40.0f),
    cameraStartPosition };
const glm::vec3 introTarget[NR_INTRO_KEYS] = {
    glm::vec3(0.0f, 5.0f, 0.0f),
    glm::vec3(0.0f, 5.0f, 0.0f),
    glm::vec3(0.0f, 5.0f, 0.0f),
    glm::vec3(0.0f, 5.0f, 0.0f),
    cameraStartTarget };

bool introPlaying() { return introTime < INTRO_SECONDS; }

// Catmull-Rom spline: smooth curve through p1 and p2, shaped by p0 and p3
glm::vec3 catmullRom(glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, float u) {
    float u2 = u * u, u3 = u2 * u;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * u
        + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * u2
        + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * u3);
}

// view matrix for the current moment of the intro
glm::mat4 getIntroViewMatrix() {
    // 0..1 over the whole intro, slowed down at the start and the end (smoothstep)
    float t = glm::clamp(introTime / INTRO_SECONDS, 0.0f, 1.0f);
    t = t * t * (3.0f - 2.0f * t);

    // current segment (between point i and i+1) and how far along it we are
    float s = t * (NR_INTRO_KEYS - 1);
    int i = std::min((int)s, NR_INTRO_KEYS - 2);
    float u = s - i;

    glm::vec3 p0 = introPos[std::max(i - 1, 0)];
    glm::vec3 p3 = introPos[std::min(i + 2, NR_INTRO_KEYS - 1)];
    glm::vec3 pos = catmullRom(p0, introPos[i], introPos[i + 1], p3, u);
    glm::vec3 target = glm::mix(introTarget[i], introTarget[i + 1], u);

    return glm::lookAt(pos, target, glm::vec3(0.0f, 1.0f, 0.0f));
}

// ============================================================================
// Lights: sun / moon, candles, flashlight
// ============================================================================

bool isNight = false;

// directional light: the sun by day, the moon by night
glm::vec3 lightDir;
glm::vec3 lightColor;

glm::vec3 sunDir = glm::vec3(0.0f, 1.0f, 1.0f);
glm::vec3 sunColor = glm::vec3(1.0f, 1.0f, 1.0f);
glm::vec3 moonDir = glm::vec3(-0.5f, 1.0f, -0.5f);
glm::vec3 moonColor = glm::vec3(0.3f, 0.32f, 0.55f);   // blue

// point lights: candles (only at night)
const int NR_CANDLES = 7;   // must match NR_CANDLES in basic.frag
glm::vec3 candlePositions[NR_CANDLES] = {
    glm::vec3(-3.16f, 37.52f,  42.52f),    // candle bread
    glm::vec3(16.03f, 23.89f,  41.24f),    // candle house
    glm::vec3(12.59f, 28.91f,  52.34f),    // candle other

    glm::vec3(-47.02f, 34.53f, -49.50f),   // candle plates
    glm::vec3(-42.52f, 23.89f, -30.89f),   // candle burger
    glm::vec3(-54.1f, 28.9f, -32.3f),      // candle red roses

    glm::vec3(23.83f, 24.04f, -38.04f)     // candle basket
};
glm::vec3 candleColor = glm::vec3(1.0f, 0.6f, 0.2f) * 1.3f;   // warm orange

// spotlight that follows the camera
bool flashlightOn = false;

// ============================================================================
// Display modes
// ============================================================================

bool wireframe = false;     // solid / wireframe
bool flatShading = false;   // flat / smooth shading

// ============================================================================
// Fog
// ============================================================================

bool fogOn = false;
float fogDensity = 0.012f;
glm::vec3 fogDay = glm::vec3(0.99f, 0.56f, 0.67f);     // pink, same as the day sky
glm::vec3 fogNight = glm::vec3(0.05f, 0.05f, 0.1f);    // dark blue
glm::vec3 fogColor;

// ============================================================================
// Shadows
// ============================================================================

// sun / moon shadow map (rendered every frame)
const unsigned int SHADOW_WIDTH = 4096;
const unsigned int SHADOW_HEIGHT = 4096;
GLuint shadowMapFBO;
GLuint depthMapTexture;
const int SHADOW_TEX_UNIT = 5;

// box seen by the light, big enough to hold the whole scene
const glm::vec3 shadowCenter = glm::vec3(-5.0f, 10.0f, 4.0f);
const float shadowRadius = 120.0f;

// candle shadow cube maps (rendered once at startup)
const unsigned int CANDLE_SHADOW_SIZE = 1024;
const float CANDLE_FAR_PLANE = 200.0f;
const int CANDLE_TEX_UNIT = 6;   // candles use texture units 6 to 12
GLuint candleShadowFBO;
GLuint candleShadowMaps[NR_CANDLES];

// ============================================================================
// Rain and wind
// ============================================================================

bool rainOn = false;
const int NR_DROPS = 3000;
glm::vec3 drops[NR_DROPS];            // top point of each drop (world space)
glm::vec3 rainLines[NR_DROPS * 2];    // sent to the GPU: top and bottom of each drop
GLuint rainVAO, rainVBO;
float rainSpeed = 30.0f, dropLength = 0.6f, rainArea = 30.0f, rainTop = 30.0f;

bool windOn = false;
const glm::vec3 windDir = glm::vec3(1.0f, 0.0f, 0.5f);
const float windStrength = 15.0f;

float randf(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }

// ============================================================================
// House door
// ============================================================================

// hinge in world coordinates (vertical edge on the left of the doorway)
const glm::vec3 doorHinge = glm::vec3(15.23f, 0.0f, 19.38f);

// the same hinge and the door size in house space (s, q), for the collider
const float DOOR_HINGE_S = -2.93f;
const float DOOR_HINGE_Q = 24.48f;
const float DOOR_WIDTH = 4.44f;
const float DOOR_THICKNESS = 0.92f;

bool  doorOpen = false;
float doorAngle = 0.0f;               // degrees, 0 = closed, 90 = open
const float DOOR_MAX_ANGLE = 90.0f;
const float DOOR_SPEED = 120.0f;      // degrees per second

int doorColliderIndex = -1;           // position of the door box in 'colliders'

// collision box of the door at its current angle (in house space, like the walls)
gps::AABB computeDoorCollider() {
    float a = glm::radians(doorAngle);

    // hinge and free end of the door; it opens towards +q (inside the house)
    glm::vec2 h(DOOR_HINGE_S, DOOR_HINGE_Q);
    glm::vec2 e = h + DOOR_WIDTH * glm::vec2(cos(a), sin(a));

    float t = DOOR_THICKNESS * 0.5f;
    gps::AABB box;
    box.min = glm::vec3(std::min(h.x, e.x) - t, -2.0f, std::min(h.y, e.y) - t);
    box.max = glm::vec3(std::max(h.x, e.x) + t, 6.0f, std::max(h.y, e.y) + t);
    box.inHouseSpace = true;
    return box;
}

// ============================================================================
// Coffee pouring animation
// ============================================================================

// pivot points, read from the exported .obj files
const glm::vec3 spoutTip = glm::vec3(0.0f, 29.0f, -21.4f);       // pot pivot and top of the stream
const glm::vec3 coffeeBottom = glm::vec3(0.0f, -0.25f, -20.6f);  // bottom centre of the coffee

enum PourState { POUR_IDLE, POUR_TILTING, POUR_POURING, POUR_RETURNING, POUR_DONE };
PourState pourState = POUR_IDLE;

float stateTime = 0.0f;     // seconds spent in the current state
float potTilt = 0.0f;       // degrees
float streamLength = 0.0f;  // 0 = no stream, 1 = reaches the mug
float coffeeLevel = 0.0f;   // 0 = empty mug, 1 = full

const float MAX_TILT = 30.0f;     // degrees
const float TILT_TIME = 1.0f;     // seconds to tilt (and to tilt back)
const float STREAM_TIME = 0.5f;   // seconds for the stream to reach the mug
const float FILL_TIME = 3.0f;     // seconds for the mug to fill

// ============================================================================
// Gummy bear (rotation and scaling)
// ============================================================================

const glm::vec3 bearPivot = glm::vec3(28.47f, 3.73f, 29.30f);   // bottom centre of the bear
float bearAngleY = 0.0f;   // degrees, around the vertical axis
float bearAngleX = 0.0f;   // degrees, tilt forward / backward
float bearScale = 1.0f;
const float BEAR_MIN_SCALE = 0.5f;
const float BEAR_MAX_SCALE = 4.0f;
const float BEAR_ROT_SPEED = 90.0f;    // degrees per second
const float BEAR_SCALE_SPEED = 1.0f;

// rotate and scale around the pivot: T(pivot) * R * S * T(-pivot)
glm::mat4 computeBearModel() {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), sceneOffset);
    m = glm::translate(m, bearPivot);
    m = glm::rotate(m, glm::radians(bearAngleY), glm::vec3(0.0f, 1.0f, 0.0f));
    m = glm::rotate(m, glm::radians(bearAngleX), glm::vec3(1.0f, 0.0f, 0.0f));
    m = glm::scale(m, glm::vec3(bearScale));
    m = glm::translate(m, -bearPivot);
    return m;
}

// ============================================================================
// OpenGL error checking
// ============================================================================

GLenum glCheckError_(const char* file, int line)
{
    GLenum errorCode;
    while ((errorCode = glGetError()) != GL_NO_ERROR) {
        std::string error;
        switch (errorCode) {
        case GL_INVALID_ENUM:
            error = "INVALID_ENUM";
            break;
        case GL_INVALID_VALUE:
            error = "INVALID_VALUE";
            break;
        case GL_INVALID_OPERATION:
            error = "INVALID_OPERATION";
            break;
        case GL_OUT_OF_MEMORY:
            error = "OUT_OF_MEMORY";
            break;
        case GL_INVALID_FRAMEBUFFER_OPERATION:
            error = "INVALID_FRAMEBUFFER_OPERATION";
            break;
        }
        std::cout << error << " | " << file << " (" << line << ")" << std::endl;
    }
    return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)

// ============================================================================
// Scene state
// ============================================================================

// sends the light and fog settings for day or night to the shader
void updateDayNight() {
    myBasicShader.useShaderProgram();

    lightDir = isNight ? moonDir : sunDir;
    lightColor = isNight ? moonColor : sunColor;
    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));
    glUniform1i(isNightLoc, isNight ? 1 : 0);

    fogColor = isNight ? fogNight : fogDay;
    glUniform3fv(fogColorLoc, 1, glm::value_ptr(fogColor));
    glUniform1f(fogDensityLoc, fogOn ? fogDensity : 0.0f);   // density 0 = no fog
    glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);   // background matches the fog
}

// puts the camera, the animations and the effects back to the start (the intro is not replayed)
void resetScene() {
    myCamera = gps::Camera(cameraStartPosition, cameraStartTarget, glm::vec3(0.0f, 1.0f, 0.0f));
    camYaw = glm::degrees(atan2(cameraStartFront.z, cameraStartFront.x));
    camPitch = glm::degrees(asin(cameraStartFront.y));

    pourState = POUR_IDLE;
    stateTime = 0.0f;
    potTilt = 0.0f;
    streamLength = 0.0f;
    coffeeLevel = 0.0f;

    bearAngleY = 0.0f;
    bearAngleX = 0.0f;
    bearScale = 1.0f;

    doorOpen = false;
    doorAngle = 0.0f;
    if (doorColliderIndex >= 0) colliders[doorColliderIndex] = computeDoorCollider();

    fogOn = false;
    rainOn = false;
    windOn = false;
    flashlightOn = false;
    myBasicShader.useShaderProgram();
    glUniform1i(flashlightOnLoc, 0);
    updateDayNight();
}

// ============================================================================
// Window and input callbacks
// ============================================================================

// keeps the image undistorted when the window is resized
void windowResizeCallback(GLFWwindow* window, int width, int height) {
    fprintf(stdout, "Window resized! New width: %d , and height: %d\n", width, height);

    if (width == 0 || height == 0) {
        return;
    }
    glViewport(0, 0, width, height);

    projection = glm::perspective(glm::radians(fov),
        (float)width / (float)height,
        0.5f, 500.0f);

    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
}

// Keyboard controls
//
//   General      ESC     exit
//                Enter   skip the intro
//                R       reset the scene
//   Movement     W/A/S/D move (in processMovement)
//                T       start / stop flying
//                Space / Left Shift  fly up / down (in processMovement)
//                C       sit down / stand up
//   Objects      Q/E     rotate the gummy bear (in processMovement)
//                Z/X     tilt the gummy bear (in processMovement)
//                + / -   scale the gummy bear (in processMovement)
//                O       open / close the door
//                P       pour the coffee
//   Environment  3       day / night
//                4       fog on / off
//                5       rain on / off
//                6       wind on / off
//                F       flashlight on / off
//   View         1       solid / wireframe
//                2       flat / smooth shading
void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {

    // during the intro only ESC and Enter work
    if (introPlaying()) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) glfwSetWindowShouldClose(window, GL_TRUE);
        if (key == GLFW_KEY_ENTER && action == GLFW_PRESS) introTime = INTRO_SECONDS;
        return;
    }

    if (action == GLFW_PRESS) {
        switch (key) {
        // general
        case GLFW_KEY_ESCAPE:
            glfwSetWindowShouldClose(window, GL_TRUE);
            break;
        case GLFW_KEY_R:
            resetScene();
            break;

        // movement
        case GLFW_KEY_T:
            myCamera.toggleFlight();
            break;
        case GLFW_KEY_C:
            myCamera.toggleSit();
            break;

        // objects
        case GLFW_KEY_O:
            doorOpen = !doorOpen;
            break;
        case GLFW_KEY_P:
            // start pouring only if it is not already running
            if (pourState == POUR_IDLE || pourState == POUR_DONE) {
                pourState = POUR_TILTING;
                stateTime = 0.0f;
                coffeeLevel = 0.0f;   // replaying empties the mug first
            }
            break;

        // environment
        case GLFW_KEY_3:
            isNight = !isNight;
            updateDayNight();
            break;
        case GLFW_KEY_4:
            fogOn = !fogOn;
            updateDayNight();
            break;
        case GLFW_KEY_5:
            rainOn = !rainOn;
            break;
        case GLFW_KEY_6:
            windOn = !windOn;
            break;
        case GLFW_KEY_F:
            flashlightOn = !flashlightOn;
            myBasicShader.useShaderProgram();
            glUniform1i(flashlightOnLoc, flashlightOn ? 1 : 0);
            break;

        // view
        case GLFW_KEY_1:
            wireframe = !wireframe;
            glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
            break;
        case GLFW_KEY_2:
            flatShading = !flatShading;
            myBasicShader.useShaderProgram();
            glUniform1i(flatShadingLoc, flatShading ? 1 : 0);
            break;
        }
    }

    // remember which keys are held down (used every frame in processMovement)
    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        }
        else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

// left mouse button pressed / released
void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (introPlaying()) return;
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            leftMouseDown = true;
            // start the drag from the current position, so the view does not jump
            glfwGetCursorPos(window, &lastX, &lastY);
        }
        else if (action == GLFW_RELEASE) {
            leftMouseDown = false;
        }
    }
}

// turns the camera while the left button is held
void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    if (!leftMouseDown) {
        return;
    }

    float xOffset = (float)(xpos - lastX);
    float yOffset = (float)(lastY - ypos);   // reversed: screen y grows downward
    lastX = xpos;
    lastY = ypos;

    camYaw += xOffset * mouseSensitivity;
    camPitch += yOffset * mouseSensitivity;

    // do not let the camera flip over
    if (camPitch > 89.0f)  camPitch = 89.0f;
    if (camPitch < -89.0f) camPitch = -89.0f;

    myCamera.rotate(camPitch, camYaw);
}

// ============================================================================
// Per-frame movement (held keys)
// ============================================================================

void processMovement() {
    // during the intro the camera follows the intro path
    if (introPlaying()) {
        model = computeBearModel();
        view = getIntroViewMatrix();
        myBasicShader.useShaderProgram();
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
        return;
    }

    // walking / flying (no walking while sitting, mouse look still works)
    float speed = (myCamera.isFlying() ? flySpeed : walkSpeed) * deltaTime;
    if (!myCamera.isSitting()) {
        if (pressedKeys[GLFW_KEY_W]) myCamera.move(gps::MOVE_FORWARD, speed, colliders);
        if (pressedKeys[GLFW_KEY_S]) myCamera.move(gps::MOVE_BACKWARD, speed, colliders);
        if (pressedKeys[GLFW_KEY_A]) myCamera.move(gps::MOVE_LEFT, speed, colliders);
        if (pressedKeys[GLFW_KEY_D]) myCamera.move(gps::MOVE_RIGHT, speed, colliders);
    }
    if (pressedKeys[GLFW_KEY_SPACE])      myCamera.move(gps::MOVE_UP, speed, colliders);
    if (pressedKeys[GLFW_KEY_LEFT_SHIFT]) myCamera.move(gps::MOVE_DOWN, speed, colliders);

    // keep the camera on the floor (must come before getViewMatrix)
    glm::vec3 p = myCamera.getPosition();
    myCamera.update(deltaTime, getGroundHeight(p.x, p.z));

    // gummy bear rotation
    if (pressedKeys[GLFW_KEY_Q]) bearAngleY -= BEAR_ROT_SPEED * deltaTime;
    if (pressedKeys[GLFW_KEY_E]) bearAngleY += BEAR_ROT_SPEED * deltaTime;
    if (pressedKeys[GLFW_KEY_Z]) bearAngleX -= BEAR_ROT_SPEED * deltaTime;
    if (pressedKeys[GLFW_KEY_X]) bearAngleX += BEAR_ROT_SPEED * deltaTime;

    // gummy bear scaling, kept between the min and max size
    if (pressedKeys[GLFW_KEY_EQUAL] || pressedKeys[GLFW_KEY_KP_ADD])
        bearScale *= 1.0f + BEAR_SCALE_SPEED * deltaTime;
    if (pressedKeys[GLFW_KEY_MINUS] || pressedKeys[GLFW_KEY_KP_SUBTRACT])
        bearScale /= 1.0f + BEAR_SCALE_SPEED * deltaTime;
    bearScale = glm::clamp(bearScale, BEAR_MIN_SCALE, BEAR_MAX_SCALE);

    // update model matrix for the gummy bear
    model = computeBearModel();

    // send the new view matrix to the shader
    view = myCamera.getViewMatrix();
    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // update normal matrix for the gummy bear
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
}

// ============================================================================
// Initialization
// ============================================================================

void initOpenGLWindow() {
    myWindow.Create(1024, 768, "OpenGL Project Core");
}

void setWindowCallbacks() {
    glfwSetFramebufferSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetMouseButtonCallback(myWindow.getWindow(), mouseButtonCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
}

void initOpenGLState() {
    glClearColor(0.7f, 0.7f, 0.7f, 1.0f);
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST);   // enable depth testing
    glDepthFunc(GL_LESS);      // smaller depth = closer
    glEnable(GL_CULL_FACE);    // skip the back faces
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);       // front faces are counter-clockwise
}

void initModels() {
    gummyBear.LoadModel("models/gummy_bear/gummy_bear.obj");
    ground.LoadModel("models/ground/ground.obj");
    sky_light.LoadModel("models/sky_light/sky_light.obj");
    mokaPot.LoadModel("models/moka_pot/moka_pot.obj");
    coffeeStream.LoadModel("models/coffee_stream/coffee_stream.obj");
    coffeeSurface.LoadModel("models/coffee_surface/coffee_surface.obj");
    houseDoor.LoadModel("models/door/house_door.obj");
    sky_night.LoadModel("models/sky_night/sky_night.obj");
}

void initColliders() {
    // house walls, in house space (s, y, q), because the house is rotated 45 degrees
    colliders.push_back({ glm::vec3(-11.5f, -2.0f, 23.5f), glm::vec3(-3.5f, 19.7f, 25.5f), true }); // front wall, left of the door
    colliders.push_back({ glm::vec3(2.0f, -2.0f, 23.5f), glm::vec3(10.5f, 19.7f, 25.5f), true });   // front wall, right of the door
    colliders.push_back({ glm::vec3(-11.5f, -2.0f, 23.5f), glm::vec3(-9.0f, 19.7f, 45.5f), true }); // left wall
    colliders.push_back({ glm::vec3(7.5f, -2.0f, 23.5f), glm::vec3(10.5f, 19.7f, 45.5f), true });   // right wall
    colliders.push_back({ glm::vec3(-11.5f, -2.0f, 43.5f), glm::vec3(10.5f, 19.7f, 45.5f), true }); // back wall

    // objects on the picnic blanket, in world space
    colliders.push_back({ glm::vec3(-41.2f, -1.2f,  13.5f), glm::vec3(-12.8f, 14.4f,  42.0f) }); // pancake
    colliders.push_back({ glm::vec3(-40.2f, -1.8f, -38.1f), glm::vec3(-17.2f, 13.0f, -16.1f) }); // burger
    colliders.push_back({ glm::vec3(-20.3f, -0.7f, -38.4f), glm::vec3(-5.8f,  13.5f, -24.0f) }); // ice cream
    colliders.push_back({ glm::vec3(-34.4f, -0.1f,   5.6f), glm::vec3(-22.2f, 17.7f,  17.9f) }); // fruits.064
    colliders.push_back({ glm::vec3(-27.7f,  0.8f,   1.6f), glm::vec3(-19.2f, 12.4f,   9.9f) }); // fruits.165
    colliders.push_back({ glm::vec3(7.2f,   -1.5f, -37.9f), glm::vec3(21.3f,   8.7f, -22.5f) }); // fruits.069
    colliders.push_back({ glm::vec3(19.2f,  -2.6f, -37.0f), glm::vec3(36.7f,  26.8f, -18.5f) }); // fruits.211
    colliders.push_back({ glm::vec3(22.9f,  -0.9f, -21.3f), glm::vec3(55.5f,  16.7f,  -0.5f) }); // ham 1
    colliders.push_back({ glm::vec3(15.5f,  -0.7f, -17.4f), glm::vec3(28.8f,   4.2f,   0.6f) }); // ham 2
    colliders.push_back({ glm::vec3(-0.8f,  -1.4f,  25.8f), glm::vec3(12.6f,   5.7f,  37.5f) }); // cheese
    colliders.push_back({ glm::vec3(-3.3f,   3.7f,  30.3f), glm::vec3(4.1f,   30.2f,  35.0f) }); // fork
    colliders.push_back({ glm::vec3(-7.7f,  -1.0f, -48.0f), glm::vec3(8.7f,   34.5f, -21.6f) }); // moka pot
    colliders.push_back({ glm::vec3(-7.1f,  -1.3f, -24.3f), glm::vec3(3.7f,    3.8f, -16.9f) }); // coffee mug
    colliders.push_back({ glm::vec3(-18.6f, -1.0f,  18.6f), glm::vec3(-0.5f,   7.5f,  39.2f) }); // croissant
    colliders.push_back({ glm::vec3(20.6f,  -1.3f,   0.7f), glm::vec3(30.7f,  13.9f,  10.8f) }); // part0..part3, next to the house
    colliders.push_back({ glm::vec3(-42.2f, -1.3f, -17.8f), glm::vec3(-18.8f,  9.6f,   6.3f) }); // part0.001
    colliders.push_back({ glm::vec3(-42.7f, -2.1f, -74.1f), glm::vec3(-8.8f,  14.5f, -40.1f) }); // plates
    colliders.push_back({ glm::vec3(-7.9f,  -1.3f,  36.6f), glm::vec3(20.6f,  48.3f,  57.1f) }); // candles
    colliders.push_back({ glm::vec3(-58.6f, -1.3f, -54.1f), glm::vec3(-38.2f, 48.3f, -26.5f) }); // candles.001
    colliders.push_back({ glm::vec3(19.3f,  -1.3f, -42.6f), glm::vec3(28.2f,  33.0f, -33.7f) }); // candles.104
    colliders.push_back({ glm::vec3(17.7f,  -2.3f,  37.6f), glm::vec3(61.0f,  24.2f,  72.5f) }); // teapot
    colliders.push_back({ glm::vec3(-52.1f, -8.5f,  38.4f), glm::vec3(1.3f,   33.2f,  86.3f) }); // bread basket
    colliders.push_back({ glm::vec3(10.7f,  -2.6f, -79.2f), glm::vec3(70.7f,  40.7f, -24.8f) }); // basket 2
    colliders.push_back({ glm::vec3(-81.0f, -3.9f,  -1.6f), glm::vec3(-34.0f, 52.7f,  46.8f) }); // cake stand
    colliders.push_back({ glm::vec3(-61.1f,-17.5f, -23.5f), glm::vec3(-34.4f, 36.4f,  -0.1f) }); // rose
    colliders.push_back({ glm::vec3(40.0f,  -9.7f,   0.5f), glm::vec3(64.0f,  60.1f,  23.5f) }); // flowers (vase)

    // the door box moves with the door, so remember where it is in the list
    doorColliderIndex = (int)colliders.size();
    colliders.push_back(computeDoorCollider());
}

void initShaders() {
    myBasicShader.loadShader("shaders/basic.vert", "shaders/basic.frag");
    skyShader.loadShader("shaders/sky.vert", "shaders/sky.frag");
    rainShader.loadShader("shaders/rain.vert", "shaders/rain.frag");
    depthMapShader.loadShader("shaders/shadow.vert", "shaders/shadow.frag");
    candleDepthShader.loadShader("shaders/candleShadow.vert", "shaders/candleShadow.frag");
}

void initUniforms() {
    myBasicShader.useShaderProgram();
    GLuint prog = myBasicShader.shaderProgram;

    // matrices
    model = computeBearModel();
    modelLoc = glGetUniformLocation(prog, "model");

    view = myCamera.getViewMatrix();
    viewLoc = glGetUniformLocation(prog, "view");
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    normalMatrixLoc = glGetUniformLocation(prog, "normalMatrix");

    projection = glm::perspective(glm::radians(fov),
        (float)myWindow.getWindowDimensions().width / (float)myWindow.getWindowDimensions().height,
        0.5f, 500.0f);
    projectionLoc = glGetUniformLocation(prog, "projection");
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    // directional light (direction towards the light)
    lightDir = glm::vec3(0.0f, 1.0f, 1.0f);
    lightDirLoc = glGetUniformLocation(prog, "lightDir");
    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

    lightColor = glm::vec3(1.0f, 1.0f, 1.0f);   // white light
    lightColorLoc = glGetUniformLocation(prog, "lightColor");
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

    isNightLoc = glGetUniformLocation(prog, "isNight");

    // candles: the whole position array is sent at once
    glUniform3fv(glGetUniformLocation(prog, "candlePos"), NR_CANDLES,
        glm::value_ptr(candlePositions[0]));
    glUniform3fv(glGetUniformLocation(prog, "candleColor"), 1,
        glm::value_ptr(candleColor));

    // fog
    fogColorLoc = glGetUniformLocation(prog, "fogColor");
    fogDensityLoc = glGetUniformLocation(prog, "fogDensity");

    // shadow maps: which texture unit each sampler reads
    glUniform1i(glGetUniformLocation(prog, "shadowMap"), SHADOW_TEX_UNIT);
    lightSpaceTrMatrixLoc = glGetUniformLocation(prog, "lightSpaceTrMatrix");

    for (int i = 0; i < NR_CANDLES; i++) {
        std::string name = "candleShadowMaps[" + std::to_string(i) + "]";
        glUniform1i(glGetUniformLocation(prog, name.c_str()), CANDLE_TEX_UNIT + i);
    }
    glUniform1f(glGetUniformLocation(prog, "candleFarPlane"), CANDLE_FAR_PLANE);

    // flashlight off, smooth shading
    flashlightOnLoc = glGetUniformLocation(prog, "flashlightOn");
    glUniform1i(flashlightOnLoc, 0);

    flatShadingLoc = glGetUniformLocation(prog, "flatShading");
    glUniform1i(flatShadingLoc, 0);

    updateDayNight();   // start in day mode
}

// framebuffer and depth texture for the sun / moon shadow map
void initFBO() {
    glGenTextures(1, &depthMapTexture);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,
        SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    // outside the map the depth is 1 (far away), so nothing there is in shadow
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glBindTexture(GL_TEXTURE_2D, 0);

    // only a depth attachment, no color
    glGenFramebuffers(1, &shadowMapFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cout << "Shadow framebuffer is not complete!" << std::endl;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// rain drops start at random heights around the camera
void initRain() {
    glm::vec3 cam = myCamera.getPosition();
    for (int i = 0; i < NR_DROPS; i++)
        drops[i] = glm::vec3(cam.x + randf(-rainArea, rainArea),
            randf(groundLevel, rainTop),
            cam.z + randf(-rainArea, rainArea));
    glGenVertexArrays(1, &rainVAO);
    glGenBuffers(1, &rainVBO);
    glBindVertexArray(rainVAO);
    glBindBuffer(GL_ARRAY_BUFFER, rainVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(rainLines), nullptr, GL_DYNAMIC_DRAW);   // filled every frame
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
    glBindVertexArray(0);
}

// ============================================================================
// Rendering of the objects
// ============================================================================

// draws a model with the given model matrix (also sets its normal matrix)
void drawWithModel(gps::Model3D& obj, gps::Shader shader, const glm::mat4& m) {
    shader.useShaderProgram();
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(m));
    glm::mat3 n = glm::mat3(glm::inverseTranspose(view * m));
    glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(n));
    obj.Draw(shader);
}

void renderGround(gps::Shader shader) {
    shader.useShaderProgram();

    glm::mat4 groundModel = glm::mat4(1.0f);
    groundModel = glm::translate(groundModel, glm::vec3(0.0f, -1.0f, 0.0f));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(groundModel));

    glm::mat3 groundNormal = glm::mat3(glm::inverseTranspose(view * groundModel));
    glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(groundNormal));

    ground.Draw(shader);
}

void renderGummyBear(gps::Shader shader) {
    shader.useShaderProgram();

    // send the gummy bear model matrix and normal matrix to the shader
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
    glUniformMatrix3fv(glGetUniformLocation(shader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(normalMatrix));

    gummyBear.Draw(shader);
}

// moka pot, coffee stream and coffee in the mug
void renderPouring(gps::Shader shader) {
    glm::mat4 base = glm::translate(glm::mat4(1.0f), sceneOffset);

    // moka pot: rotate around the spout tip, T(p) * R * T(-p); the spout points to +z, so the axis is x
    glm::mat4 pot = base;
    pot = glm::translate(pot, spoutTip);
    pot = glm::rotate(pot, glm::radians(potTilt), glm::vec3(1.0f, 0.0f, 0.0f));
    pot = glm::translate(pot, -spoutTip);
    drawWithModel(mokaPot, shader, pot);

    // stream: scale y around its top (the spout tip), so it grows downward
    if (streamLength > 0.0f) {
        glm::mat4 stream = base;
        stream = glm::translate(stream, spoutTip);
        stream = glm::scale(stream, glm::vec3(1.0f, streamLength, 1.0f));
        stream = glm::translate(stream, -spoutTip);
        drawWithModel(coffeeStream, shader, stream);
    }

    // coffee in the mug: scale y around its bottom, so it rises
    if (coffeeLevel > 0.0f) {
        glm::mat4 coffee = base;
        coffee = glm::translate(coffee, coffeeBottom);
        coffee = glm::scale(coffee, glm::vec3(1.0f, coffeeLevel, 1.0f));
        coffee = glm::translate(coffee, -coffeeBottom);
        drawWithModel(coffeeSurface, shader, coffee);
    }
}

// door: rotate around the hinge, T(hinge) * R * T(-hinge)
void renderDoor(gps::Shader shader) {
    glm::mat4 door = glm::translate(glm::mat4(1.0f), sceneOffset);
    door = glm::translate(door, doorHinge);
    door = glm::rotate(door, glm::radians(-doorAngle), glm::vec3(0.0f, 1.0f, 0.0f));   // opens inwards
    door = glm::translate(door, -doorHinge);
    drawWithModel(houseDoor, shader, door);
}

// sky dome, drawn behind everything; the texture slowly moves to look like clouds
void renderSkyLight(gps::Shader shader) {
    shader.useShaderProgram();

    // the sky sits at the maximum depth, so it needs LEQUAL to pass the depth test
    glDepthFunc(GL_LEQUAL);

    glm::mat4 skyLightModel = glm::mat4(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(skyLightModel));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

    float currentTime = static_cast<float>(glfwGetTime());
    glUniform1f(glGetUniformLocation(shader.shaderProgram, "uTime"), currentTime);

    glUniform3fv(glGetUniformLocation(shader.shaderProgram, "fogColor"), 1, glm::value_ptr(fogColor));
    glUniform1f(glGetUniformLocation(shader.shaderProgram, "skyFogAmount"), fogOn ? 0.15f : 0.0f);

    if (isNight) sky_night.Draw(shader);
    else         sky_light.Draw(shader);

    glDepthFunc(GL_LESS);
}

// rain: semi-transparent lines, they do not write depth
void renderRain() {
    if (!rainOn) return;
    rainShader.useShaderProgram();
    glUniformMatrix4fv(glGetUniformLocation(rainShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(rainShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBindVertexArray(rainVAO);
    glDrawArrays(GL_LINES, 0, NR_DROPS * 2);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

// everything that casts shadows (no sky, no rain)
void renderShadowCasters(gps::Shader shader) {
    renderGround(shader);
    renderGummyBear(shader);
    renderPouring(shader);
    renderDoor(shader);
}

// ============================================================================
// Shadows
// ============================================================================

// light space matrix of the sun / moon: an orthographic box around the scene, seen from the light
glm::mat4 computeLightSpaceTrMatrix() {
    glm::vec3 lightEye = shadowCenter + glm::normalize(lightDir) * 200.0f;
    glm::mat4 lightView = glm::lookAt(lightEye, shadowCenter, glm::vec3(0.0f, 1.0f, 0.0f));

    const float near_plane = 1.0f, far_plane = 400.0f;
    glm::mat4 lightProjection = glm::ortho(-shadowRadius, shadowRadius,
        -shadowRadius, shadowRadius, near_plane, far_plane);

    return lightProjection * lightView;
}

// candle shadows: one cube map per candle (6 views of 90 degrees), rendered once at startup
void initCandleShadows() {
    glGenFramebuffers(1, &candleShadowFBO);
    glGenTextures(NR_CANDLES, candleShadowMaps);

    glm::mat4 cubeProjection = glm::perspective(glm::radians(90.0f), 1.0f, 1.0f, CANDLE_FAR_PLANE);
    // directions and up vectors of the 6 faces (+x, -x, +y, -y, +z, -z)
    const glm::vec3 faceDir[6] = {
        glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0),
        glm::vec3(0, -1, 0), glm::vec3(0, 0, 1), glm::vec3(0, 0, -1) };
    const glm::vec3 faceUp[6] = {
        glm::vec3(0, -1, 0), glm::vec3(0, -1, 0), glm::vec3(0, 0, 1),
        glm::vec3(0, 0, -1), glm::vec3(0, -1, 0), glm::vec3(0, -1, 0) };

    candleDepthShader.useShaderProgram();
    glUniform1f(glGetUniformLocation(candleDepthShader.shaderProgram, "farPlane"), CANDLE_FAR_PLANE);
    glViewport(0, 0, CANDLE_SHADOW_SIZE, CANDLE_SHADOW_SIZE);
    glBindFramebuffer(GL_FRAMEBUFFER, candleShadowFBO);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    for (int c = 0; c < NR_CANDLES; c++) {
        // empty cube map for this candle
        glBindTexture(GL_TEXTURE_CUBE_MAP, candleShadowMaps[c]);
        for (int f = 0; f < 6; f++)
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_DEPTH_COMPONENT,
                CANDLE_SHADOW_SIZE, CANDLE_SHADOW_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

        glUniform3fv(glGetUniformLocation(candleDepthShader.shaderProgram, "lightPos"), 1,
            glm::value_ptr(candlePositions[c]));

        // render the scene once for each face
        for (int f = 0; f < 6; f++) {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, candleShadowMaps[c], 0);
            glClear(GL_DEPTH_BUFFER_BIT);

            glm::vec3 p = candlePositions[c];
            glm::mat4 faceMatrix = cubeProjection * glm::lookAt(p, p + faceDir[f], faceUp[f]);
            candleDepthShader.useShaderProgram();
            glUniformMatrix4fv(glGetUniformLocation(candleDepthShader.shaderProgram, "lightSpaceTrMatrix"),
                1, GL_FALSE, glm::value_ptr(faceMatrix));
            renderShadowCasters(candleDepthShader);
        }
    }
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ============================================================================
// Frame rendering (2 passes)
// ============================================================================

void renderScene() {
    glm::mat4 lightSpaceTrMatrix = computeLightSpaceTrMatrix();

    // pass 1: depth of the scene seen from the sun / moon, into the shadow map
    depthMapShader.useShaderProgram();
    glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix"),
        1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);   // the shadow map is always solid
    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);
    renderShadowCasters(depthMapShader);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

    // pass 2: the normal image, from the camera
    int fbWidth, fbHeight;
    glfwGetFramebufferSize(myWindow.getWindow(), &fbWidth, &fbHeight);
    glViewport(0, 0, fbWidth, fbHeight);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // shadow maps for the main shader
    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(lightSpaceTrMatrixLoc, 1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));
    glActiveTexture(GL_TEXTURE0 + SHADOW_TEX_UNIT);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    for (int i = 0; i < NR_CANDLES; i++) {
        glActiveTexture(GL_TEXTURE0 + CANDLE_TEX_UNIT + i);
        glBindTexture(GL_TEXTURE_CUBE_MAP, candleShadowMaps[i]);
    }
    glActiveTexture(GL_TEXTURE0);

    renderGround(myBasicShader);
    renderGummyBear(myBasicShader);
    renderPouring(myBasicShader);
    renderDoor(myBasicShader);
    renderSkyLight(skyShader);
    renderRain();
}

// ============================================================================
// Animations (updated every frame)
// ============================================================================

// coffee pouring: tilt the pot, pour (stream + filling mug), tilt back
void updatePourAnimation(float dt) {
    if (pourState == POUR_IDLE || pourState == POUR_DONE) return;

    stateTime += dt;

    switch (pourState) {
    case POUR_TILTING:
        potTilt = MAX_TILT * std::min(stateTime / TILT_TIME, 1.0f);
        if (stateTime >= TILT_TIME) {
            pourState = POUR_POURING;
            stateTime = 0.0f;
        }
        break;

    case POUR_POURING:
        streamLength = std::min(stateTime / STREAM_TIME, 1.0f);
        coffeeLevel = std::min(stateTime / FILL_TIME, 1.0f);
        if (stateTime >= FILL_TIME) {
            pourState = POUR_RETURNING;
            stateTime = 0.0f;
            streamLength = 0.0f;   // the stream disappears
        }
        break;

    case POUR_RETURNING:
        potTilt = MAX_TILT * (1.0f - std::min(stateTime / TILT_TIME, 1.0f));
        if (stateTime >= TILT_TIME) {
            pourState = POUR_DONE;
            potTilt = 0.0f;   // the coffee stays in the mug
        }
        break;

    default:
        break;
    }
}

// door: turns towards open or closed at a constant speed; its collider follows it
void updateDoor(float dt) {
    float target = doorOpen ? DOOR_MAX_ANGLE : 0.0f;

    if (doorAngle < target) doorAngle = std::min(doorAngle + DOOR_SPEED * dt, target);
    if (doorAngle > target) doorAngle = std::max(doorAngle - DOOR_SPEED * dt, target);

    if (doorColliderIndex >= 0)
        colliders[doorColliderIndex] = computeDoorCollider();
}

// rain: drops fall (and drift with the wind); a drop that hits the ground starts again at the top
void updateRain(float dt) {
    if (!rainOn) return;
    glm::vec3 cam = myCamera.getPosition();

    // wind blows in gusts: its strength goes slowly up and down
    glm::vec3 wind(0.0f);
    if (windOn) {
        float gust = 0.75f + 0.25f * sin((float)glfwGetTime() * 0.8f);
        wind = glm::normalize(windDir) * windStrength * gust;
    }
    glm::vec3 velocity = wind + glm::vec3(0.0f, -rainSpeed, 0.0f);
    glm::vec3 streak = glm::normalize(velocity) * dropLength;   // drops lean in the direction they move

    // new drops start a bit upwind, so they land around the camera
    float fallTime = (rainTop - groundLevel) / rainSpeed;
    glm::vec3 upwind = -wind * fallTime * 0.5f;

    for (int i = 0; i < NR_DROPS; i++) {
        drops[i] += velocity * dt;
        if (drops[i].y < groundLevel)
            drops[i] = glm::vec3(cam.x + upwind.x + randf(-rainArea, rainArea), rainTop,
                cam.z + upwind.z + randf(-rainArea, rainArea));
        rainLines[2 * i] = drops[i];
        rainLines[2 * i + 1] = drops[i] + streak;
    }
    glBindBuffer(GL_ARRAY_BUFFER, rainVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(rainLines), rainLines);
}

// ============================================================================
// Main
// ============================================================================

void cleanup() {
    myWindow.Delete();
}

int main(int argc, const char* argv[]) {

    try {
        initOpenGLWindow();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    initOpenGLState();
    initModels();
    initColliders();
    initShaders();
    initUniforms();
    initFBO();
    initCandleShadows();
    initRain();
    setWindowCallbacks();

    glCheckError();

    // application loop
    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        // time since the last frame (capped, so a slow frame does not make things jump)
        float currentFrame = (float)glfwGetTime();
        deltaTime = std::min(currentFrame - lastFrame, 0.1f);
        lastFrame = currentFrame;

        introTime += deltaTime;
        processMovement();
        updatePourAnimation(deltaTime);
        updateDoor(deltaTime);
        updateRain(deltaTime);
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(myWindow.getWindow());

        glCheckError();
    }

    cleanup();

    return EXIT_SUCCESS;
}
