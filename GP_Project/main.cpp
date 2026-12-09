/*
Istrate Oana Georgia Cristiana

Graphic Processing project 2026

group 30432/1
*/

//for loading the OpenGL extensions
#if defined (__APPLE__)
#define GLFW_INCLUDE_GLCOREARB
#define GL_SILENCE_DEPRECATION
#else
#define GLEW_STATIC
#include <GL/glew.h>
#endif

//for windowing and keyboard/mouse events
#include <GLFW/glfw3.h>

//for loading the OpenGL mathematics library
#include <glm/glm.hpp> //core glm functionality
#include <glm/gtc/matrix_transform.hpp> //glm extension for generating common transformation matrices
#include <glm/gtc/matrix_inverse.hpp> //glm extension for computing inverse matrices
#include <glm/gtc/type_ptr.hpp> //glm extension for accessing the internal data structure of glm types

//project includes
#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"

#include <iostream>

float deltaTime = 0.0f;
float lastFrame = 0.0f;

// window
gps::Window myWindow;

// matrices
glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

// light parameters
glm::vec3 lightDir;
glm::vec3 lightColor;

// shader uniform locations
GLint modelLoc;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;

// camera
gps::Camera myCamera(
    glm::vec3(0.0f, 2.0f, 5.0f),
    glm::vec3(0.0f, 0.0f, 0.0f),
    glm::vec3(0.0f, 1.0f, 0.0f));

GLfloat cameraSpeed = 20.0f;

//field of fiew
float fov = 55.0f; // vertical FOV in degrees (90 looks stretched; 45-60 is natural)

// keyboard input tracking
GLboolean pressedKeys[1024];

// mouse input tracking
bool leftMouseDown = false;
double lastX = 0.0, lastY = 0.0;
float mouseSensitivity = 0.15f;
// must match the camera's starting direction: looking from (0,2,5) toward (0,0,0)
float camYaw = -90.0f;
float camPitch = glm::degrees(asin(glm::normalize(glm::vec3(0.0f, 0.0f, 0.0f) - glm::vec3(0.0f, 2.0f, 5.0f)).y));

// models
//here you add any other 3D model you want to render
gps::Model3D teapot;
gps::Model3D ground;
gps::Model3D sky_light;
GLfloat angle;

// shaders
gps::Shader myBasicShader;
gps::Shader skyShader;

//for checking OpenGL errors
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
// wrapper for OpenGL calls that checks for errors
#define glCheckError() glCheckError_(__FILE__, __LINE__)

//!!!!!!!!!!!
void windowResizeCallback(GLFWwindow* window, int width, int height) {
    fprintf(stdout, "Window resized! New width: %d , and height: %d\n", width, height);
    //it keeps the scene sharp and not distorted after window resize

    if (width == 0 || height == 0) {
        return;
    }
    //set the viewport dimensions
    glViewport(0, 0, width, height);

    projection = glm::perspective(glm::radians(fov),
        (float)width / (float)height,
        0.5f, 500.0f);

    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
}

//for handling keyboard events
void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GL_TRUE);
    }

    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        }
        else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

// left mouse button pressed/released
void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            leftMouseDown = true;
            // remember where the drag starts, so the view doesn't jump
            glfwGetCursorPos(window, &lastX, &lastY);
        }
        else if (action == GLFW_RELEASE) {
            leftMouseDown = false;
        }
    }
}

// rotate the view only while the left button is held
void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    if (!leftMouseDown) {
        return;
    }

    float xOffset = (float)(xpos - lastX);
    float yOffset = (float)(lastY - ypos); // reversed: screen y grows downward
    lastX = xpos;
    lastY = ypos;

    camYaw += xOffset * mouseSensitivity;
    camPitch += yOffset * mouseSensitivity;

    // avoid flipping the camera over the poles
    if (camPitch > 89.0f)  camPitch = 89.0f;
    if (camPitch < -89.0f) camPitch = -89.0f;

    myCamera.rotate(camPitch, camYaw);
}

void processMovement() {
    if (pressedKeys[GLFW_KEY_W]) {
        myCamera.move(gps::MOVE_FORWARD, cameraSpeed * deltaTime);
    }

    if (pressedKeys[GLFW_KEY_S]) {
        myCamera.move(gps::MOVE_BACKWARD, cameraSpeed * deltaTime);
    }

    if (pressedKeys[GLFW_KEY_A]) {
        myCamera.move(gps::MOVE_LEFT, cameraSpeed * deltaTime);
    }

    if (pressedKeys[GLFW_KEY_D]) {
        myCamera.move(gps::MOVE_RIGHT, cameraSpeed * deltaTime);
    }

    if (pressedKeys[GLFW_KEY_Q]) {
        angle -= 1.0f * deltaTime;
    }

    if (pressedKeys[GLFW_KEY_E]) {
        angle += 1.0f * deltaTime;
    }

    // update model matrix for teapot
    model = glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0, 1, 0));

    // recompute and upload the view once per frame, whatever changed (keys or mouse)
    view = myCamera.getViewMatrix();
    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // update normal matrix for teapot
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
}

void initOpenGLWindow() {
    myWindow.Create(1024, 768, "OpenGL Project Core");
}

void setWindowCallbacks() {
    glfwSetFramebufferSizeCallback(myWindow.getWindow(), windowResizeCallback); // framebuffer size (pixels), correct under Windows DPI scaling
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetMouseButtonCallback(myWindow.getWindow(), mouseButtonCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
}

void initOpenGLState() {
    glClearColor(0.7f, 0.7f, 0.7f, 1.0f);
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST); // enable depth-testing
    glDepthFunc(GL_LESS); // depth-testing interprets a smaller value as "closer"
    glEnable(GL_CULL_FACE); // cull face
    glCullFace(GL_BACK); // cull back face
    glFrontFace(GL_CCW); // GL_CCW for counter clock-wise
}

void initModels() {
    teapot.LoadModel("models/teapot/teapot20segUT.obj");
    ground.LoadModel("models/ground/biscuit_tiles.obj");
    sky_light.LoadModel("models/sky_light/sky_light.obj");
}

void initShaders() {
    myBasicShader.loadShader(
        "shaders/basic.vert",
        "shaders/basic.frag");

    skyShader.loadShader(
        "shaders/sky.vert",
        "shaders/sky.frag");
}

void initUniforms() {
    myBasicShader.useShaderProgram();

    // create model matrix for teapot
    model = glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0.0f, 1.0f, 0.0f));
    modelLoc = glGetUniformLocation(myBasicShader.shaderProgram, "model");

    // get view matrix for current camera
    view = myCamera.getViewMatrix();
    viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
    // send view matrix to shader
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // compute normal matrix for teapot
    normalMatrix = glm::mat3(glm::inverseTranspose(view * model));
    normalMatrixLoc = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");

    // create projection matrix (far plane 500, same as in the resize callback)
    projection = glm::perspective(glm::radians(fov),
        (float)myWindow.getWindowDimensions().width / (float)myWindow.getWindowDimensions().height,
        0.5f, 500.0f);
    projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
    // send projection matrix to shader
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    //set the light direction (direction towards the light)
    lightDir = glm::vec3(0.0f, 1.0f, 1.0f);
    lightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightDir");
    // send light dir to shader
    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

    //set light color
    lightColor = glm::vec3(1.0f, 1.0f, 1.0f); //white light
    lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");
    // send light color to shader
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));
}

void renderTeapot(gps::Shader shader) {
    // select active shader program
    shader.useShaderProgram();

    //send teapot model matrix data to shader
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));

    //send teapot normal matrix data to shader
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    // draw teapot
    teapot.Draw(shader);
}

void renderGround(gps::Shader shader) {
    shader.useShaderProgram();

    glm::mat4 groundModel = glm::mat4(1.0f);
    groundModel = glm::translate(groundModel, glm::vec3(0.0f, -1.0f, 0.0f));
    groundModel = glm::scale(groundModel, glm::vec3(5.0f, 1.0f, 5.0f));

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(groundModel));

    glm::mat3 groundNormal = glm::mat3(glm::inverseTranspose(view * groundModel));
    glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(groundNormal));

    ground.Draw(shader);
}

void renderSkyLight(gps::Shader shader) {
    shader.useShaderProgram();

    // Draw the sky behind everything at max depth
    glDepthFunc(GL_LEQUAL);

    glm::mat4 skyLightModel = glm::mat4(1.0f);
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(skyLightModel));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

    float currentTime = static_cast<float>(glfwGetTime());
    glUniform1f(glGetUniformLocation(shader.shaderProgram, "uTime"), currentTime);

    sky_light.Draw(shader);

    // Restore default depth function for the rest of the scene
    glDepthFunc(GL_LESS);
}

void renderScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    //render the scene
    renderGround(myBasicShader);
    // render the teapot
    renderTeapot(myBasicShader);

    renderSkyLight(skyShader);
}

void cleanup() {
    myWindow.Delete();
    //cleanup code for your own data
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
    initShaders();
    initUniforms();
    setWindowCallbacks();

    glCheckError();
    // application loop
    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        //cameraspeed * deltatime , deltatime e current frame - last frame, cu float get time
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processMovement();
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(myWindow.getWindow());

        glCheckError();
    }

    cleanup();

    return EXIT_SUCCESS;
}