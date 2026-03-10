#pragma once

#include <glm/glm.hpp>
#include <string>

namespace Engine {

// ── Rigidbody ────────────────────────────────────────────────────────────────
enum class RigidbodyType { Static, Dynamic, Kinematic };

struct RigidbodyComponent {
    RigidbodyType type        = RigidbodyType::Dynamic;
    float         mass        = 1.0f;
    float         drag        = 0.01f;
    float         angularDrag = 0.05f;
    bool          useGravity  = true;
    bool          freezeRotX  = false;
    bool          freezeRotY  = false;
    bool          freezeRotZ  = false;

    // Runtime state
    glm::vec3 velocity        = {0.0f, 0.0f, 0.0f};
    glm::vec3 angularVelocity = {0.0f, 0.0f, 0.0f};
    glm::vec3 acceleration    = {0.0f, 0.0f, 0.0f};
    glm::vec3 forceAccum      = {0.0f, 0.0f, 0.0f};
};

// ── Collider shapes ──────────────────────────────────────────────────────────
enum class ColliderShape { Box, Sphere, Capsule };

struct ColliderComponent {
    ColliderShape shape  = ColliderShape::Box;
    glm::vec3     center = {0.0f, 0.0f, 0.0f};
    glm::vec3     size   = {1.0f, 1.0f, 1.0f};  // half-extents for box
    float         radius = 0.5f;                   // for sphere/capsule
    float         height = 1.0f;                   // for capsule
    bool          isTrigger = false;
};

} // namespace Engine

