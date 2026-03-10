#include "Input.h"
#include <GLFW/glfw3.h>
#include <cstring>

namespace Engine {

static GLFWwindow* s_window = nullptr;

static bool s_keyCurrent[512]  = {};
static bool s_keyPrevious[512] = {};

static bool s_mouseCurrent[8]  = {};
static bool s_mousePrevious[8] = {};

static glm::vec2 s_mousePos      = {0, 0};
static glm::vec2 s_mousePosLast  = {0, 0};
static glm::vec2 s_mouseDelta    = {0, 0};
static float     s_scrollDelta   = 0.0f;
static float     s_scrollAccum   = 0.0f;
static bool      s_cursorLocked  = false;
static bool      s_firstMouse    = true;

void Input::scrollCallback(GLFWwindow* /*window*/, double /*xOffset*/, double yOffset) {
    s_scrollAccum += static_cast<float>(yOffset);
}

void Input::init(GLFWwindow* window) {
    s_window = window;
    glfwSetScrollCallback(window, scrollCallback);
    s_firstMouse = true;
}

void Input::update() {
    // Save previous state
    memcpy(s_keyPrevious, s_keyCurrent, sizeof(s_keyCurrent));
    memcpy(s_mousePrevious, s_mouseCurrent, sizeof(s_mouseCurrent));

    // Poll key state
    for (int i = 0; i < 512; i++) {
        s_keyCurrent[i] = (glfwGetKey(s_window, i) == GLFW_PRESS);
    }

    // Poll mouse buttons
    for (int i = 0; i < 8; i++) {
        s_mouseCurrent[i] = (glfwGetMouseButton(s_window, i) == GLFW_PRESS);
    }

    // Mouse position
    double mx, my;
    glfwGetCursorPos(s_window, &mx, &my);
    s_mousePos = {static_cast<float>(mx), static_cast<float>(my)};

    if (s_firstMouse) {
        s_mousePosLast = s_mousePos;
        s_firstMouse = false;
    }

    s_mouseDelta = s_mousePos - s_mousePosLast;
    s_mousePosLast = s_mousePos;

    // Scroll
    s_scrollDelta = s_scrollAccum;
    s_scrollAccum = 0.0f;
}

bool Input::isKeyDown(int key) {
    return (key >= 0 && key < 512) ? s_keyCurrent[key] : false;
}

bool Input::isKeyPressed(int key) {
    return (key >= 0 && key < 512) ? (s_keyCurrent[key] && !s_keyPrevious[key]) : false;
}

bool Input::isKeyReleased(int key) {
    return (key >= 0 && key < 512) ? (!s_keyCurrent[key] && s_keyPrevious[key]) : false;
}

bool Input::isMouseButtonDown(int button) {
    return (button >= 0 && button < 8) ? s_mouseCurrent[button] : false;
}

bool Input::isMouseButtonPressed(int button) {
    return (button >= 0 && button < 8) ? (s_mouseCurrent[button] && !s_mousePrevious[button]) : false;
}

glm::vec2 Input::getMousePosition() { return s_mousePos; }
glm::vec2 Input::getMouseDelta()    { return s_mouseDelta; }
float     Input::getScrollDelta()   { return s_scrollDelta; }

void Input::setCursorLocked(bool locked) {
    s_cursorLocked = locked;
    glfwSetInputMode(s_window, GLFW_CURSOR,
        locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (locked) s_firstMouse = true;
}

bool Input::isCursorLocked() { return s_cursorLocked; }

} // namespace Engine

