#include "EditorCamera.h"
#include "Input/Input.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace Engine {

glm::vec3 EditorCamera::getForward() const {
    float yawRad   = glm::radians(m_yaw);
    float pitchRad = glm::radians(m_pitch);
    return glm::normalize(glm::vec3(
        cos(pitchRad) * cos(yawRad),
        sin(pitchRad),
        cos(pitchRad) * sin(yawRad)
    ));
}

glm::vec3 EditorCamera::getRight() const {
    return glm::normalize(glm::cross(getForward(), glm::vec3(0, 1, 0)));
}

glm::vec3 EditorCamera::getUp() const {
    return glm::normalize(glm::cross(getRight(), getForward()));
}

glm::mat4 EditorCamera::getViewMatrix() const {
    return glm::lookAt(m_position, m_position + getForward(), glm::vec3(0, 1, 0));
}

glm::mat4 EditorCamera::getProjectionMatrix(float aspectRatio) const {
    auto proj = glm::perspective(glm::radians(m_fov), aspectRatio, m_nearClip, m_farClip);
    proj[1][1] *= -1; // Vulkan Y-flip
    return proj;
}

glm::mat4 EditorCamera::getProjectionMatrixNoFlip(float aspectRatio) const {
    return glm::perspective(glm::radians(m_fov), aspectRatio, m_nearClip, m_farClip);
}

void EditorCamera::update(float dt) {
    if (!m_viewportHovered) return;

    // Speed adjustment with scroll
    float scroll = Input::getScrollDelta();
    if (scroll != 0.0f) {
        m_speed = std::clamp(m_speed + scroll * 1.0f, 0.5f, 100.0f);
    }

    // Right-click to enable look-around
    if (Input::isMouseButtonDown(GLFW_MOUSE_BUTTON_RIGHT)) {
        // Mouse look
        glm::vec2 delta = Input::getMouseDelta();
        m_yaw   += delta.x * m_sensitivity;
        m_pitch -= delta.y * m_sensitivity;
        m_pitch = std::clamp(m_pitch, -89.0f, 89.0f);

        // WASD movement
        float velocity = m_speed * dt;
        glm::vec3 forward = getForward();
        glm::vec3 right   = getRight();

        if (Input::isKeyDown(GLFW_KEY_W)) m_position += forward * velocity;
        if (Input::isKeyDown(GLFW_KEY_S)) m_position -= forward * velocity;
        if (Input::isKeyDown(GLFW_KEY_A)) m_position -= right * velocity;
        if (Input::isKeyDown(GLFW_KEY_D)) m_position += right * velocity;
        if (Input::isKeyDown(GLFW_KEY_E) || Input::isKeyDown(GLFW_KEY_SPACE))
            m_position.y += velocity;
        if (Input::isKeyDown(GLFW_KEY_Q) || Input::isKeyDown(GLFW_KEY_LEFT_SHIFT))
            m_position.y -= velocity;

        // Faster with Ctrl
        if (Input::isKeyDown(GLFW_KEY_LEFT_CONTROL)) {
            float boost = m_speed * 2.0f * dt;
            // re-apply with boost
        }
    }
}

} // namespace Engine

