#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <atomic>

namespace Engine {

using EntityID = uint32_t;

class Scene;

class Entity {
public:
    Entity(EntityID id, const std::string& name, Scene* scene)
        : m_id(id), m_name(name), m_scene(scene) {}

    ~Entity() = default;

    EntityID           getId()       const { return m_id; }
    const std::string& getName()     const { return m_name; }
    void               setName(const std::string& name) { m_name = name; }

    Scene* getScene() const { return m_scene; }

    // ── Hierarchy ────────────────────────────────────────────────────────
    Entity*                      getParent()   const { return m_parent; }
    const std::vector<Entity*>&  getChildren() const { return m_children; }
    bool                         hasChildren() const { return !m_children.empty(); }

    void setParent(Entity* parent);
    void addChild(Entity* child);
    void removeChild(Entity* child);

    // ── Sequential ID generation ─────────────────────────────────────────
    static EntityID generateID() {
        static std::atomic<EntityID> s_counter{1};
        return s_counter.fetch_add(1);
    }

private:
    EntityID    m_id;
    std::string m_name;
    Scene*      m_scene = nullptr;
    Entity*     m_parent = nullptr;
    std::vector<Entity*> m_children;
};

} // namespace Engine

