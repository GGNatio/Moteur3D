#include "PhysicsWorld.h"
#include "Scene/Scene.h"
#include "ECS/Components.h"
#include "Core/Log.h"

#include <cmath>
#include <algorithm>

namespace Engine {

PhysicsWorld::PhysicsWorld() {
    LOG_INFO("PhysicsWorld initialized (gravity: 0, -9.81, 0)");
}

void PhysicsWorld::update(Scene& scene, float dt) {
    if (dt <= 0.0f) return;

    // Clamp dt to avoid spiral of death
    dt = std::min(dt, 1.0f / 30.0f);

    integrateForces(scene, dt);
    detectCollisions(scene);
    resolveCollisions(scene);
    integrateVelocities(scene, dt);
}

void PhysicsWorld::integrateForces(Scene& scene, float dt) {
    for (auto& entityPtr : scene.getAllEntities()) {
        EntityID id = entityPtr->getId();
        if (!scene.hasComponent<RigidbodyComponent>(id)) continue;

        auto& rb = scene.getComponent<RigidbodyComponent>(id);
        if (rb.type != RigidbodyType::Dynamic) continue;

        // Apply gravity
        if (rb.useGravity) {
            rb.forceAccum += m_gravity * rb.mass;
        }

        // F = ma → a = F/m
        if (rb.mass > 0.0f) {
            rb.acceleration = rb.forceAccum / rb.mass;
        }

        // Integrate acceleration into velocity
        rb.velocity += rb.acceleration * dt;

        // Apply drag
        rb.velocity *= (1.0f - rb.drag * dt);
        rb.angularVelocity *= (1.0f - rb.angularDrag * dt);

        // Clear forces for next frame
        rb.forceAccum = glm::vec3(0.0f);
    }
}

void PhysicsWorld::integrateVelocities(Scene& scene, float dt) {
    for (auto& entityPtr : scene.getAllEntities()) {
        EntityID id = entityPtr->getId();
        if (!scene.hasComponent<RigidbodyComponent>(id)) continue;
        if (!scene.hasComponent<TransformComponent>(id)) continue;

        auto& rb = scene.getComponent<RigidbodyComponent>(id);
        if (rb.type == RigidbodyType::Static) continue;

        auto& transform = scene.getComponent<TransformComponent>(id);

        // Update position
        transform.position += rb.velocity * dt;

        // Update rotation from angular velocity
        if (!rb.freezeRotX) transform.rotation.x += rb.angularVelocity.x * dt;
        if (!rb.freezeRotY) transform.rotation.y += rb.angularVelocity.y * dt;
        if (!rb.freezeRotZ) transform.rotation.z += rb.angularVelocity.z * dt;
    }
}

void PhysicsWorld::detectCollisions(Scene& scene) {
    m_collisions.clear();

    // Collect entities with both Rigidbody and Collider
    struct PhysicsEntity {
        EntityID id;
        glm::vec3 pos;
        ColliderComponent col;
        RigidbodyComponent rb;
    };

    std::vector<PhysicsEntity> physEntities;
    for (auto& entityPtr : scene.getAllEntities()) {
        EntityID id = entityPtr->getId();
        if (!scene.hasComponent<ColliderComponent>(id)) continue;
        if (!scene.hasComponent<TransformComponent>(id)) continue;

        PhysicsEntity pe;
        pe.id  = id;
        pe.pos = scene.getComponent<TransformComponent>(id).position;
        pe.col = scene.getComponent<ColliderComponent>(id);

        if (scene.hasComponent<RigidbodyComponent>(id)) {
            pe.rb = scene.getComponent<RigidbodyComponent>(id);
        } else {
            pe.rb.type = RigidbodyType::Static;
            pe.rb.mass = 0.0f;
        }

        // Offset collider center
        pe.pos += pe.col.center;
        physEntities.push_back(pe);
    }

    // Brute-force N^2 collision detection
    for (size_t i = 0; i < physEntities.size(); i++) {
        for (size_t j = i + 1; j < physEntities.size(); j++) {
            auto& a = physEntities[i];
            auto& b = physEntities[j];

            // Skip static vs static
            if (a.rb.type == RigidbodyType::Static && b.rb.type == RigidbodyType::Static) continue;

            CollisionInfo info;
            info.entityA = a.id;
            info.entityB = b.id;

            bool collided = false;

            if (a.col.shape == ColliderShape::Box && b.col.shape == ColliderShape::Box) {
                collided = testAABBvsAABB(a.pos, a.col.size, b.pos, b.col.size, info);
            } else if (a.col.shape == ColliderShape::Sphere && b.col.shape == ColliderShape::Sphere) {
                collided = testSphereSphere(a.pos, a.col.radius, b.pos, b.col.radius, info);
            } else {
                // Mixed or capsule — fallback to AABB for now
                glm::vec3 halfA = (a.col.shape == ColliderShape::Sphere)
                    ? glm::vec3(a.col.radius) : a.col.size;
                glm::vec3 halfB = (b.col.shape == ColliderShape::Sphere)
                    ? glm::vec3(b.col.radius) : b.col.size;
                collided = testAABBvsAABB(a.pos, halfA, b.pos, halfB, info);
            }

            if (collided) {
                m_collisions.push_back(info);
            }
        }
    }
}

void PhysicsWorld::resolveCollisions(Scene& scene) {
    for (auto& col : m_collisions) {
        bool hasRbA = scene.hasComponent<RigidbodyComponent>(col.entityA);
        bool hasRbB = scene.hasComponent<RigidbodyComponent>(col.entityB);

        // Check triggers
        if (scene.hasComponent<ColliderComponent>(col.entityA) &&
            scene.getComponent<ColliderComponent>(col.entityA).isTrigger) continue;
        if (scene.hasComponent<ColliderComponent>(col.entityB) &&
            scene.getComponent<ColliderComponent>(col.entityB).isTrigger) continue;

        // Simple position correction + velocity reflection
        if (hasRbA && scene.hasComponent<TransformComponent>(col.entityA)) {
            auto& rbA = scene.getComponent<RigidbodyComponent>(col.entityA);
            auto& tA  = scene.getComponent<TransformComponent>(col.entityA);

            if (rbA.type == RigidbodyType::Dynamic) {
                float share = (hasRbB && scene.getComponent<RigidbodyComponent>(col.entityB).type == RigidbodyType::Dynamic) ? 0.5f : 1.0f;
                tA.position += col.contactNormal * col.penetrationDepth * share;

                float dotVel = glm::dot(rbA.velocity, col.contactNormal);
                if (dotVel < 0.0f) {
                    rbA.velocity -= col.contactNormal * dotVel * 1.5f; // bounce factor
                }
            }
        }

        if (hasRbB && scene.hasComponent<TransformComponent>(col.entityB)) {
            auto& rbB = scene.getComponent<RigidbodyComponent>(col.entityB);
            auto& tB  = scene.getComponent<TransformComponent>(col.entityB);

            if (rbB.type == RigidbodyType::Dynamic) {
                float share = (hasRbA && scene.getComponent<RigidbodyComponent>(col.entityA).type == RigidbodyType::Dynamic) ? 0.5f : 1.0f;
                tB.position -= col.contactNormal * col.penetrationDepth * share;

                float dotVel = glm::dot(rbB.velocity, col.contactNormal);
                if (dotVel > 0.0f) {
                    rbB.velocity -= col.contactNormal * dotVel * 1.5f;
                }
            }
        }
    }
}

bool PhysicsWorld::testAABBvsAABB(const glm::vec3& posA, const glm::vec3& halfA,
                                    const glm::vec3& posB, const glm::vec3& halfB,
                                    CollisionInfo& info)
{
    glm::vec3 d = posB - posA;
    glm::vec3 overlap = halfA + halfB - glm::abs(d);

    if (overlap.x <= 0.0f || overlap.y <= 0.0f || overlap.z <= 0.0f) return false;

    // Find minimum overlap axis
    if (overlap.x <= overlap.y && overlap.x <= overlap.z) {
        info.penetrationDepth = overlap.x;
        info.contactNormal = (d.x < 0) ? glm::vec3(-1,0,0) : glm::vec3(1,0,0);
    } else if (overlap.y <= overlap.z) {
        info.penetrationDepth = overlap.y;
        info.contactNormal = (d.y < 0) ? glm::vec3(0,-1,0) : glm::vec3(0,1,0);
    } else {
        info.penetrationDepth = overlap.z;
        info.contactNormal = (d.z < 0) ? glm::vec3(0,0,-1) : glm::vec3(0,0,1);
    }

    info.contactPoint = (posA + posB) * 0.5f;
    return true;
}

bool PhysicsWorld::testSphereSphere(const glm::vec3& posA, float radA,
                                      const glm::vec3& posB, float radB,
                                      CollisionInfo& info)
{
    glm::vec3 d = posB - posA;
    float distSq = glm::dot(d, d);
    float radiusSum = radA + radB;

    if (distSq >= radiusSum * radiusSum) return false;

    float dist = std::sqrt(distSq);
    if (dist > 0.0001f) {
        info.contactNormal = d / dist;
    } else {
        info.contactNormal = glm::vec3(0, 1, 0);
    }

    info.penetrationDepth = radiusSum - dist;
    info.contactPoint = posA + info.contactNormal * radA;
    return true;
}

} // namespace Engine

