#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include "Physics/PhysicsComponents.h"

namespace Engine {

// ── Tag (name) ───────────────────────────────────────────────────────────────
struct TagComponent {
    std::string tag = "Untagged";
};

// ── Transform ────────────────────────────────────────────────────────────────
struct TransformComponent {
    glm::vec3 position = {0.0f, 0.0f, 0.0f};
    glm::vec3 rotation = {0.0f, 0.0f, 0.0f};  // Euler degrees
    glm::vec3 scale    = {1.0f, 1.0f, 1.0f};
};

// ── Camera ───────────────────────────────────────────────────────────────────
struct CameraComponent {
    float fov      = 60.0f;
    float nearClip = 0.1f;
    float farClip  = 1000.0f;
    bool  primary  = true;   // is this the active camera?
};

// ── Light ────────────────────────────────────────────────────────────────────
enum class LightType { Directional, Point, Spot };

struct LightComponent {
    LightType type      = LightType::Directional;
    glm::vec3 color     = {1.0f, 1.0f, 1.0f};
    float     intensity = 1.0f;
    float     range     = 10.0f;      // for point/spot
    float     spotAngle = 30.0f;      // for spot
};

// ── Mesh (placeholder) ──────────────────────────────────────────────────────
struct MeshComponent {
    std::string meshPath;
    bool        visible = true;
};

// ── Material ─────────────────────────────────────────────────────────────────
struct MaterialComponent {
    std::string materialPath;                // path to .mat file or name
    glm::vec3   albedoColor   = {0.8f, 0.8f, 0.8f};
    float       opacity       = 1.0f;
    float       roughness     = 0.5f;
    float       metallic      = 0.0f;
    glm::vec3   emissiveColor = {0.0f, 0.0f, 0.0f};
    float       emissiveStrength = 0.0f;
    std::string albedoTexture;               // texture path
    std::string normalTexture;
};

// ── Script ──────────────────────────────────────────────────────────────────
struct ScriptComponent {
    std::string className;        // e.g. "PlayerController"
    std::string headerPath;       // path to .h
    std::string sourcePath;       // path to .cpp
    bool        generated = false;
};

} // namespace Engine

