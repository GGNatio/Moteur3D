#pragma once

#include <glm/glm.hpp>

struct GLFWwindow;

namespace Engine {

class Input {
public:
    static void init(GLFWwindow* window);
    static void update();

    // Keyboard
    static bool isKeyDown(int key);
    static bool isKeyPressed(int key);   // just pressed this frame
    static bool isKeyReleased(int key);  // just released this frame

    // Mouse buttons
    static bool isMouseButtonDown(int button);
    static bool isMouseButtonPressed(int button);

    // Mouse position & delta
    static glm::vec2 getMousePosition();
    static glm::vec2 getMouseDelta();
    static float     getScrollDelta();

    // Cursor lock
    static void setCursorLocked(bool locked);
    static bool isCursorLocked();

private:
    static void scrollCallback(GLFWwindow* window, double xOffset, double yOffset);
};

} // namespace Engine

