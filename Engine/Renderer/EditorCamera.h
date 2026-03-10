#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace Engine {

class EditorCamera {
public:
    EditorCamera() = default;

    void update(float dt);

    glm::mat4 getViewMatrix() const;
    glm::mat4 getProjectionMatrix(float aspectRatio) const;
    /// Projection without Vulkan Y-flip (for ImGuizmo / OpenGL-style tools)
    glm::mat4 getProjectionMatrixNoFlip(float aspectRatio) const;

    glm::vec3 getPosition() const { return m_position; }
    void setPosition(const glm::vec3& pos) { m_position = pos; }

    float getFOV() const { return m_fov; }
    void  setFOV(float fov) { m_fov = fov; }

    float getSpeed() const { return m_speed; }
    void  setSpeed(float s) { m_speed = s; }

    glm::vec3 getForward() const;
    glm::vec3 getRight() const;
    glm::vec3 getUp() const;

    void setViewportHovered(bool h) { m_viewportHovered = h; }

private:
    glm::vec3 m_position = {0.0f, 2.0f, 5.0f};
    float m_yaw   = -90.0f;
    float m_pitch = -15.0f;

    float m_fov       = 60.0f;
    float m_nearClip  = 0.1f;
    float m_farClip   = 1000.0f;
    float m_speed     = 5.0f;
    float m_sensitivity = 0.15f;

    bool m_viewportHovered = false;
};

} // namespace Engine

