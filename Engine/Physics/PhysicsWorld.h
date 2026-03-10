#pragma once

#include "PhysicsComponents.h"
#include "ECS/Entity.h"
#include <glm/glm.hpp>
#include <vector>
#include <functional>

namespace Engine {

class Scene;

struct CollisionInfo {
    EntityID entityA;
    EntityID entityB;
    glm::vec3 contactPoint;
    glm::vec3 contactNormal;
    float penetrationDepth;
};

class PhysicsWorld {
public:
    PhysicsWorld();
    ~PhysicsWorld() = default;

    void setGravity(const glm::vec3& gravity) { m_gravity = gravity; }
    glm::vec3 getGravity() const { return m_gravity; }

    /// Step the physics simulation
    void update(Scene& scene, float dt);

    /// Get collisions from last frame
    const std::vector<CollisionInfo>& getCollisions() const { return m_collisions; }

private:
    void integrateForces(Scene& scene, float dt);
    void integrateVelocities(Scene& scene, float dt);
    void detectCollisions(Scene& scene);
    void resolveCollisions(Scene& scene);

    // Simple AABB helpers
    static bool testAABBvsAABB(const glm::vec3& posA, const glm::vec3& halfA,
                                const glm::vec3& posB, const glm::vec3& halfB,
                                CollisionInfo& info);
    static bool testSphereSphere(const glm::vec3& posA, float radA,
                                  const glm::vec3& posB, float radB,
                                  CollisionInfo& info);

    glm::vec3 m_gravity = {0.0f, -9.81f, 0.0f};
    std::vector<CollisionInfo> m_collisions;
};

} // namespace Engine

