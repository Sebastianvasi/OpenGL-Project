#if defined(__APPLE__)
#define GLFW_INCLUDE_GLCOREARB
#define GL_SILENCE_DEPRECATION
#else
#define GLEW_STATIC
#include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"
#include "SkyBox.hpp"

#include <iostream>
#include <cmath>
#include <vector>
#include <random>

gps::Window myWindow;

glm::mat4 view;
glm::mat4 projection;

glm::vec3 lightDir;
glm::vec3 lightColor;

glm::vec3 fillLightDir;
glm::vec3 fillLightColor;

static const int MAX_POINT_LIGHTS = 8;
int pointLightCount = 7;
glm::vec3 pointLightPos[MAX_POINT_LIGHTS];
glm::vec3 pointLightColorArr[MAX_POINT_LIGHTS];
glm::vec3 pointLightAttArr[MAX_POINT_LIGHTS];

float ambientStrengthDay = 0.20f;
float ambientStrengthNight = 0.015f;
float nightFactor = 0.0f;

GLint useTextureLoc = -1;

int renderMode = 4;
bool renderLatch[5] = { false, false, false, false, false };


GLint modelLocBasic;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLocBasic;

GLint lightDirLoc;
GLint lightColorLoc;

GLint fillLightDirLoc;
GLint fillLightColorLoc;

GLint pointLightCountLoc;
GLint pointLightPosLoc;
GLint pointLightColorLoc;
GLint pointLightAttLoc;

GLint ambientDayLoc;
GLint ambientNightLoc;
GLint nightFactorLoc;

GLint lightSpaceTrMatrixLocBasic;
GLint shadowMapLocBasic;

GLint fogEnabledLoc = -1;
GLint fogDensityLoc = -1;
GLint fogColorLoc = -1;

bool fogEnabled = false;
bool fogToggleLatch = false;

gps::Camera myCamera(
    glm::vec3(0.0f, 26.0f, 26.0f),
    glm::vec3(0.0f, 0.0f, 0.0f),
    glm::vec3(0.0f, 1.0f, 0.0f)
);

GLfloat cameraSpeed = 0.20f;
GLboolean pressedKeys[1024];

bool firstMouse = true;
float lastX = 640.0f;
float lastY = 360.0f;
float mouseSensitivity = 0.1f;

gps::Model3D sceneModel;
gps::Model3D catModel;
gps::Model3D dragonModel;

gps::Shader myBasicShader;

const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;

GLuint shadowMapFBO = 0;
GLuint depthMapTexture = 0;

gps::Shader depthMapShader;

GLint modelLocDepth = -1;
GLint lightSpaceTrMatrixLocDepth = -1;

glm::mat4 lightSpaceTrMatrix;

bool nToggleLatch = false;

struct AABB {
    glm::vec3 minV;
    glm::vec3 maxV;
};

std::vector<AABB> colliders;
float cameraRadius = 0.35f;

gps::SkyBox mySkyBox;
gps::Shader skyboxShader;

struct CameraKeyframe {
    glm::vec3 pos;
    glm::vec3 target;
    float duration;
};

struct PresentationTour {
    bool active = false;
    bool pToggleLatch = false;
    std::vector<CameraKeyframe> kf;
    int idx = 0;
    float t = 0.0f;
    glm::vec3 savedPos;
    glm::vec3 savedTarget;
    void reset() { idx = 0; t = 0.0f; }
};

PresentationTour tour;

static float easeInOutCubic(float x)
{
    if (x < 0.5f) return 4.0f * x * x * x;
    float a = -2.0f * x + 2.0f;
    return 1.0f - (a * a * a) / 2.0f;
}

gps::Shader rainShader;
GLint rainViewLoc = -1;
GLint rainProjLoc = -1;
GLint rainColorLoc = -1;

bool rainEnabled = false;
bool rainToggleLatch = false;

GLuint rainVAO = 0;
GLuint rainVBO = 0;

static const int RAIN_DROPS = 2500;
float rainArea = 35.0f;
float rainTopY = 35.0f;
float rainBottomY = -2.0f;
float rainSpeedMin = 18.0f;
float rainSpeedMax = 32.0f;
float rainLen = 0.8f;

std::vector<float> rainSpeeds;
std::vector<glm::vec3> rainHeads;
std::vector<glm::vec3> rainVerts;

std::mt19937 rng((unsigned)std::random_device{}());

float rand01()
{
    static std::uniform_real_distribution<float> d(0.0f, 1.0f);
    return d(rng);
}

float randRange(float a, float b)
{
    return a + (b - a) * rand01();
}

bool sphereIntersectsAABB(const glm::vec3& c, float r, const AABB& b)
{
    float x = glm::clamp(c.x, b.minV.x, b.maxV.x);
    float y = glm::clamp(c.y, b.minV.y, b.maxV.y);
    float z = glm::clamp(c.z, b.minV.z, b.maxV.z);
    glm::vec3 closest(x, y, z);
    float d2 = glm::dot(c - closest, c - closest);
    return d2 <= r * r;
}

bool collidesAt(const glm::vec3& pos)
{
    for (const auto& b : colliders) {
        if (sphereIntersectsAABB(pos, cameraRadius, b)) return true;
    }
    return false;
}

glm::vec3 tryMoveWithCollisions(const glm::vec3& oldPos, const glm::vec3& desiredPos)
{
    glm::vec3 p = desiredPos;

    if (!collidesAt(p)) return p;

    p = glm::vec3(desiredPos.x, oldPos.y, oldPos.z);
    if (!collidesAt(p)) return p;

    p = glm::vec3(oldPos.x, oldPos.y, desiredPos.z);
    if (!collidesAt(p)) return p;

    p = glm::vec3(desiredPos.x, oldPos.y, desiredPos.z);
    if (!collidesAt(p)) return p;

    return oldPos;
}

void initColliders()
{
    colliders.clear();

    colliders.push_back({ glm::vec3(-12.5f, -1.0f, -12.5f), glm::vec3(-11.0f, 12.0f, 12.5f) });
    colliders.push_back({ glm::vec3(11.0f, -1.0f, -12.5f), glm::vec3(12.5f, 12.0f, 12.5f) });
    colliders.push_back({ glm::vec3(-12.5f, -1.0f,  11.0f), glm::vec3(12.5f, 12.0f, 12.5f) });
    colliders.push_back({ glm::vec3(-12.5f, -1.0f, -12.5f), glm::vec3(12.5f, 12.0f, -11.0f) });

    colliders.push_back({ glm::vec3(-2.0f, -1.0f, 10.6f), glm::vec3(2.0f, 10.0f, 12.6f) });
}

GLenum glCheckError_(const char* file, int line)
{
    GLenum errorCode;
    while ((errorCode = glGetError()) != GL_NO_ERROR) {
        std::string error;
        switch (errorCode) {
        case GL_INVALID_ENUM: error = "INVALID_ENUM"; break;
        case GL_INVALID_VALUE: error = "INVALID_VALUE"; break;
        case GL_INVALID_OPERATION: error = "INVALID_OPERATION"; break;
        case GL_OUT_OF_MEMORY: error = "OUT_OF_MEMORY"; break;
        case GL_INVALID_FRAMEBUFFER_OPERATION: error = "INVALID_FRAMEBUFFER_OPERATION"; break;
        default: error = "UNKNOWN_ERROR"; break;
        }
        std::cout << error << " | " << file << " (" << line << ")" << std::endl;
    }
    return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)

glm::mat4 computeLightSpaceTrMatrix()
{
    glm::vec3 target(0.0f, 0.0f, 0.0f);
    glm::vec3 lightPos = target - lightDir * 55.0f;
    glm::mat4 lightView = glm::lookAt(lightPos, target, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 lightProjection = glm::ortho(-55.0f, 55.0f, -55.0f, 55.0f, 0.1f, 170.0f);
    return lightProjection * lightView;
}

void updateViewUniform()
{
    myBasicShader.useShaderProgram();
    view = myCamera.getViewMatrix();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
}

void windowResizeCallback(GLFWwindow* window, int width, int height)
{
    if (height == 0) height = 1;
    glViewport(0, 0, width, height);

    projection = glm::perspective(glm::radians(45.0f),
        (float)width / (float)height,
        0.1f, 300.0f);

    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    myWindow.setWindowDimensions({ width, height });
}

void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode)
{
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GL_TRUE);
    }

    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) pressedKeys[key] = true;
        else if (action == GLFW_RELEASE) pressedKeys[key] = false;
    }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos)
{
    if (firstMouse) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
        return;
    }

    if (tour.active) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        return;
    }

    float xoffset = (float)xpos - lastX;
    float yoffset = lastY - (float)ypos;

    lastX = (float)xpos;
    lastY = (float)ypos;

    xoffset *= mouseSensitivity;
    yoffset *= mouseSensitivity;

    myCamera.rotate(yoffset, xoffset);
    updateViewUniform();
}

void initPresentationTour()
{
    tour.kf.clear();
    glm::vec3 target(0.0f, 4.5f, 0.0f);
    tour.kf.push_back({ glm::vec3(0.0f, 26.0f, 26.0f), target, 3.5f });
    tour.kf.push_back({ glm::vec3(26.0f, 18.0f, 10.0f), target, 4.0f });
    tour.kf.push_back({ glm::vec3(22.0f, 10.0f, -22.0f), target, 4.0f });
    tour.kf.push_back({ glm::vec3(-26.0f, 14.0f, -6.0f), target, 4.0f });
    tour.kf.push_back({ glm::vec3(-16.0f, 9.0f, 24.0f), target, 4.0f });
    tour.kf.push_back({ glm::vec3(0.0f, 30.0f, 0.0f), target, 3.5f });
    tour.reset();
}

void updatePresentation(float dt)
{
    if (!tour.active) return;
    if (tour.kf.size() < 2) return;

    int a = tour.idx;
    int b = (tour.idx + 1) % (int)tour.kf.size();

    float dur = tour.kf[a].duration;
    if (dur < 0.0001f) dur = 0.0001f;

    tour.t += dt;

    while (tour.t >= dur) {
        tour.t -= dur;
        tour.idx = (tour.idx + 1) % (int)tour.kf.size();
        a = tour.idx;
        b = (tour.idx + 1) % (int)tour.kf.size();
        dur = tour.kf[a].duration;
        if (dur < 0.0001f) dur = 0.0001f;
    }

    float u = glm::clamp(tour.t / dur, 0.0f, 1.0f);
    float e = easeInOutCubic(u);

    glm::vec3 pos = glm::mix(tour.kf[a].pos, tour.kf[b].pos, e);
    glm::vec3 tgt = glm::mix(tour.kf[a].target, tour.kf[b].target, e);

    myCamera.setLookAt(pos, tgt);
}

void initRain()
{
    rainSpeeds.resize(RAIN_DROPS);
    rainHeads.resize(RAIN_DROPS);
    rainVerts.resize(RAIN_DROPS * 2);

    for (int i = 0; i < RAIN_DROPS; i++) {
        float x = randRange(-rainArea, rainArea);
        float z = randRange(-rainArea, rainArea);
        float y = randRange(0.0f, rainTopY);
        rainHeads[i] = glm::vec3(x, y, z);
        rainSpeeds[i] = randRange(rainSpeedMin, rainSpeedMax);
    }

    glGenVertexArrays(1, &rainVAO);
    glGenBuffers(1, &rainVBO);

    glBindVertexArray(rainVAO);
    glBindBuffer(GL_ARRAY_BUFFER, rainVBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(rainVerts.size() * sizeof(glm::vec3)), nullptr, GL_STREAM_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void updateRain(float dt)
{
    if (!rainEnabled) return;

    for (int i = 0; i < RAIN_DROPS; i++) {
        rainHeads[i].y -= rainSpeeds[i] * dt;
        if (rainHeads[i].y < rainBottomY) {
            rainHeads[i].x = randRange(-rainArea, rainArea);
            rainHeads[i].z = randRange(-rainArea, rainArea);
            rainHeads[i].y = rainTopY + randRange(0.0f, 10.0f);
            rainSpeeds[i] = randRange(rainSpeedMin, rainSpeedMax);
        }

        glm::vec3 head = rainHeads[i];
        glm::vec3 tail = head + glm::vec3(0.0f, rainLen, 0.0f);

        rainVerts[i * 2 + 0] = head;
        rainVerts[i * 2 + 1] = tail;
    }

    glBindBuffer(GL_ARRAY_BUFFER, rainVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(rainVerts.size() * sizeof(glm::vec3)), rainVerts.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void drawRain()
{
    if (!rainEnabled) return;

    rainShader.useShaderProgram();
    glUniformMatrix4fv(rainViewLoc, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(rainProjLoc, 1, GL_FALSE, glm::value_ptr(projection));

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDepthMask(GL_FALSE);

    glBindVertexArray(rainVAO);
    glDrawArrays(GL_LINES, 0, RAIN_DROPS * 2);
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);

    glDisable(GL_BLEND);
}

void applyRenderMode()
{
    myBasicShader.useShaderProgram();

    if (renderMode == 1) {
        glUniform1i(useTextureLoc, 0);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
    }
    else if (renderMode == 2) {
        glUniform1i(useTextureLoc, 0);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glDisable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
    }
    else if (renderMode == 3) {
        glUniform1i(useTextureLoc, 0);
        glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
        glPointSize(2.5f);
        glDisable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
    }
    else if (renderMode == 4) {
        glUniform1i(useTextureLoc, 1);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
    }
}



void processMovement()
{
    if (pressedKeys[GLFW_KEY_P]) {
        if (!tour.pToggleLatch) {
            tour.active = !tour.active;
            if (tour.active) {
                tour.savedPos = myCamera.getPosition();
                tour.savedTarget = myCamera.getPosition() + myCamera.getFrontDirection();
                tour.reset();
                if (!tour.kf.empty()) {
                    myCamera.setLookAt(tour.kf[0].pos, tour.kf[0].target);
                }
            }
            else {
                myCamera.setLookAt(tour.savedPos, tour.savedTarget);
            }
            updateViewUniform();
            tour.pToggleLatch = true;
        }
    }
    else {
        tour.pToggleLatch = false;
    }

    if (pressedKeys[GLFW_KEY_F]) {
        if (!fogToggleLatch) {
            fogEnabled = !fogEnabled;
            myBasicShader.useShaderProgram();
            glUniform1i(fogEnabledLoc, (int)fogEnabled);
            if (fogEnabled) glClearColor(0.5f, 0.5f, 0.5f, 1.0f);
            else glClearColor(0.7f, 0.7f, 0.7f, 1.0f);
            fogToggleLatch = true;
        }
    }
    else {
        fogToggleLatch = false;
    }

    if (pressedKeys[GLFW_KEY_R]) {
        if (!rainToggleLatch) {
            rainEnabled = !rainEnabled;
            rainToggleLatch = true;
        }
    }
    else {
        rainToggleLatch = false;
    }

    if (tour.active) return;

    glm::vec3 oldPos = myCamera.getPosition();

    if (pressedKeys[GLFW_KEY_W]) myCamera.move(gps::MOVE_FORWARD, cameraSpeed);
    if (pressedKeys[GLFW_KEY_S]) myCamera.move(gps::MOVE_BACKWARD, cameraSpeed);
    if (pressedKeys[GLFW_KEY_A]) myCamera.move(gps::MOVE_LEFT, cameraSpeed);
    if (pressedKeys[GLFW_KEY_D]) myCamera.move(gps::MOVE_RIGHT, cameraSpeed);

    glm::vec3 desiredPos = myCamera.getPosition();
    glm::vec3 corrected = tryMoveWithCollisions(oldPos, desiredPos);
    if (corrected != desiredPos) {
        myCamera.setPosition(corrected);
        updateViewUniform();
    }

    if (pressedKeys[GLFW_KEY_1]) {
        if (!renderLatch[1]) { renderMode = 1; applyRenderMode(); renderLatch[1] = true; }
    }
    else renderLatch[1] = false;

    if (pressedKeys[GLFW_KEY_2]) {
        if (!renderLatch[2]) { renderMode = 2; applyRenderMode(); renderLatch[2] = true; }
    }
    else renderLatch[2] = false;

    if (pressedKeys[GLFW_KEY_3]) {
        if (!renderLatch[3]) { renderMode = 3; applyRenderMode(); renderLatch[3] = true; }
    }
    else renderLatch[3] = false;

    if (pressedKeys[GLFW_KEY_4]) {
        if (!renderLatch[4]) { renderMode = 4; applyRenderMode(); renderLatch[4] = true; }
    }
    else renderLatch[4] = false;

    if (pressedKeys[GLFW_KEY_N]) {
        if (!nToggleLatch) {
            nightFactor = (nightFactor > 0.5f) ? 0.0f : 1.0f;
            myBasicShader.useShaderProgram();
            glUniform1f(nightFactorLoc, nightFactor);
            nToggleLatch = true;
        }
    }
    else {
        nToggleLatch = false;
    }
}

void initOpenGLWindow()
{
    myWindow.Create(1280, 720, "OpenGL Project");
}

void setWindowCallbacks()
{
    glfwSetWindowSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
    glfwSetInputMode(myWindow.getWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(myWindow.getWindow(), GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
}

void initOpenGLState()
{
    glClearColor(0.7f, 0.7f, 0.7f, 1.0f);
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glEnable(GL_MULTISAMPLE);
    renderMode = 1;
    applyRenderMode();
}

void initModels()
{
    sceneModel.LoadModel("Models/scene/MedievalScene.obj");
    catModel.LoadModel("Models/cat/Cat.obj");
    dragonModel.LoadModel("Models/dragon/dragon.obj");
}

void initShaders()
{
    myBasicShader.loadShader("shaders/basic.vert", "shaders/basic.frag");
    depthMapShader.loadShader("shaders/depthMap.vert", "shaders/depthMap.frag");
    skyboxShader.loadShader("shaders/skyboxShader.vert", "shaders/skyboxShader.frag");
    rainShader.loadShader("shaders/rain.vert", "shaders/rain.frag");
}

void initShadowMap()
{
    glGenFramebuffers(1, &shadowMapFBO);

    glGenTextures(1, &depthMapTexture);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void initSkyBox()
{
    std::vector<const GLchar*> faces;
    faces.push_back("skybox/right.tga");
    faces.push_back("skybox/left.tga");
    faces.push_back("skybox/top.tga");
    faces.push_back("skybox/bottom.tga");
    faces.push_back("skybox/back.tga");
    faces.push_back("skybox/front.tga");
    mySkyBox.Load(faces);
}

void initUniforms()
{
    myBasicShader.useShaderProgram();

    useTextureLoc = glGetUniformLocation(myBasicShader.shaderProgram, "useTexture");
    glUniform1i(useTextureLoc, 1);

    modelLocBasic = glGetUniformLocation(myBasicShader.shaderProgram, "model");
    viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
    projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
    normalMatrixLocBasic = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");

    lightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightDir");
    lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");

    fillLightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "fillLightDir");
    fillLightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "fillLightColor");

    pointLightCountLoc = glGetUniformLocation(myBasicShader.shaderProgram, "pointLightCount");
    pointLightPosLoc = glGetUniformLocation(myBasicShader.shaderProgram, "pointLightPos");
    pointLightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "pointLightColor");
    pointLightAttLoc = glGetUniformLocation(myBasicShader.shaderProgram, "pointLightAtt");

    ambientDayLoc = glGetUniformLocation(myBasicShader.shaderProgram, "ambientStrengthDay");
    ambientNightLoc = glGetUniformLocation(myBasicShader.shaderProgram, "ambientStrengthNight");
    nightFactorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "nightFactor");

    lightSpaceTrMatrixLocBasic = glGetUniformLocation(myBasicShader.shaderProgram, "lightSpaceTrMatrix");
    shadowMapLocBasic = glGetUniformLocation(myBasicShader.shaderProgram, "shadowMap");

    fogEnabledLoc = glGetUniformLocation(myBasicShader.shaderProgram, "fogEnabled");
    fogDensityLoc = glGetUniformLocation(myBasicShader.shaderProgram, "fogDensity");
    fogColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "fogColor");

    projection = glm::perspective(glm::radians(45.0f), (float)1280 / (float)720, 0.1f, 300.0f);
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

    lightDir = glm::normalize(glm::vec3(-0.15f, -1.0f, -0.10f));
    lightColor = glm::vec3(1.0f, 1.0f, 1.0f);
    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

    fillLightDir = glm::normalize(glm::vec3(0.25f, -1.0f, 0.20f));
    fillLightColor = glm::vec3(0.18f, 0.18f, 0.18f);
    glUniform3fv(fillLightDirLoc, 1, glm::value_ptr(fillLightDir));
    glUniform3fv(fillLightColorLoc, 1, glm::value_ptr(fillLightColor));

    glUniform1f(ambientDayLoc, ambientStrengthDay);
    glUniform1f(ambientNightLoc, ambientStrengthNight);
    glUniform1f(nightFactorLoc, nightFactor);

    pointLightPos[0] = glm::vec3(-4.4778f, 1.0406f, 7.7046f);
    pointLightPos[1] = glm::vec3(-4.7387f, 1.0406f, 2.1965f);
    pointLightPos[2] = glm::vec3(-9.5695f, 1.0406f, -2.9009f);
    pointLightPos[3] = glm::vec3(-3.0094f, 1.0406f, -8.1018f);
    pointLightPos[4] = glm::vec3(2.8262f, 1.0406f, -8.1018f);
    pointLightPos[5] = glm::vec3(7.7044f, 1.0406f, -2.2920f);
    pointLightPos[6] = glm::vec3(4.7406f, 0.10583f, 11.0420f);

    for (int i = 0; i < pointLightCount; i++) {
        pointLightColorArr[i] = glm::vec3(1.0f, 0.78f, 0.45f);
        pointLightAttArr[i] = glm::vec3(1.0f, 0.14f, 0.07f);
    }
    for (int i = pointLightCount; i < MAX_POINT_LIGHTS; i++) {
        pointLightPos[i] = glm::vec3(0.0f);
        pointLightColorArr[i] = glm::vec3(0.0f);
        pointLightAttArr[i] = glm::vec3(1.0f, 1.0f, 1.0f);
    }

    glUniform1i(pointLightCountLoc, pointLightCount);
    glUniform3fv(pointLightPosLoc, MAX_POINT_LIGHTS, glm::value_ptr(pointLightPos[0]));
    glUniform3fv(pointLightColorLoc, MAX_POINT_LIGHTS, glm::value_ptr(pointLightColorArr[0]));
    glUniform3fv(pointLightAttLoc, MAX_POINT_LIGHTS, glm::value_ptr(pointLightAttArr[0]));

    lightSpaceTrMatrix = computeLightSpaceTrMatrix();
    glUniformMatrix4fv(lightSpaceTrMatrixLocBasic, 1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));

    glUniform1i(shadowMapLocBasic, 10);

    view = myCamera.getViewMatrix();
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    glUniform1i(fogEnabledLoc, (int)fogEnabled);
    glUniform1f(fogDensityLoc, 0.0125f);
    glUniform4f(fogColorLoc, 0.5f, 0.5f, 0.5f, 1.0f);

    depthMapShader.useShaderProgram();
    modelLocDepth = glGetUniformLocation(depthMapShader.shaderProgram, "model");
    lightSpaceTrMatrixLocDepth = glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix");

    rainShader.useShaderProgram();
    rainViewLoc = glGetUniformLocation(rainShader.shaderProgram, "view");
    rainProjLoc = glGetUniformLocation(rainShader.shaderProgram, "projection");
    rainColorLoc = glGetUniformLocation(rainShader.shaderProgram, "rainColor");
    glUniform4f(rainColorLoc, 0.65f, 0.70f, 0.75f, 0.55f);
}

glm::mat4 spinAroundWorldPivot(const glm::vec3& pivotWorld, float angleRad, const glm::vec3& axis)
{
    glm::mat4 M(1.0f);
    M = glm::translate(M, pivotWorld);
    M = glm::rotate(M, angleRad, axis);
    M = glm::translate(M, -pivotWorld);
    return M;
}

glm::mat4 catModelMatrix(float t)
{
    glm::vec3 catPivotWorld(4.52f, 0.95f, 9.15f);
    return spinAroundWorldPivot(catPivotWorld, t * 1.8f, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 dragonModelMatrix(float t)
{
    float ang = t * 0.6f;
    float x = 12.0f * cosf(ang);
    float z = 12.0f * sinf(ang);
    float y = 10.0f + 0.8f * sinf(t * 1.8f);

    glm::mat4 M = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z));
    M = glm::rotate(M, -(ang + glm::radians(90.0f)) + glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    return M;
}

void drawModelBasic(gps::Model3D& m, const glm::mat4& modelMat)
{
    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(modelLocBasic, 1, GL_FALSE, glm::value_ptr(modelMat));
    glm::mat3 nm = glm::mat3(glm::inverseTranspose(view * modelMat));
    glUniformMatrix3fv(normalMatrixLocBasic, 1, GL_FALSE, glm::value_ptr(nm));
    m.Draw(myBasicShader);
}

void drawModelDepth(gps::Model3D& m, const glm::mat4& modelMat)
{
    depthMapShader.useShaderProgram();
    glUniformMatrix4fv(modelLocDepth, 1, GL_FALSE, glm::value_ptr(modelMat));
    m.Draw(depthMapShader);
}

void renderAllObjectsBasic(float t)
{
    drawModelBasic(sceneModel, glm::mat4(1.0f));
    drawModelBasic(catModel, catModelMatrix(t));
    drawModelBasic(dragonModel, dragonModelMatrix(t));
}

void renderAllObjectsDepth(float t)
{
    drawModelDepth(sceneModel, glm::mat4(1.0f));
    drawModelDepth(catModel, catModelMatrix(t));
    drawModelDepth(dragonModel, dragonModelMatrix(t));
}

void renderScene()
{
    float t = (float)glfwGetTime();

    lightSpaceTrMatrix = computeLightSpaceTrMatrix();

    depthMapShader.useShaderProgram();
    glUniformMatrix4fv(lightSpaceTrMatrixLocDepth, 1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));

    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);
    renderAllObjectsDepth(t);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    myBasicShader.useShaderProgram();
    glUniformMatrix4fv(lightSpaceTrMatrixLocBasic, 1, GL_FALSE, glm::value_ptr(lightSpaceTrMatrix));

    glActiveTexture(GL_TEXTURE10);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);

    renderAllObjectsBasic(t);

    mySkyBox.Draw(skyboxShader, view, projection);

    drawRain();
}

int main(int argc, const char* argv[])
{
    try {
        initOpenGLWindow();
    }
    catch (const std::exception&) {
        return EXIT_FAILURE;
    }

    initOpenGLState();
    initShaders();
    initModels();
    initShadowMap();
    initSkyBox();
    initUniforms();
    initColliders();
    initPresentationTour();
    initRain();
    setWindowCallbacks();
    updateViewUniform();

    float lastFrame = (float)glfwGetTime();

    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        glfwPollEvents();
        processMovement();
        updatePresentation(dt);
        updateRain(dt);
        updateViewUniform();
        renderScene();
        glfwSwapBuffers(myWindow.getWindow());
        glCheckError();
    }

    myWindow.Delete();
    return EXIT_SUCCESS;
}