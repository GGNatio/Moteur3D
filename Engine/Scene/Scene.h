#pragma once

#include "ECS/Entity.h"
#include "ECS/ComponentRegistry.h"
#include "ECS/Components.h"

#include <vector>
#include <memory>
#include <string>
#include <functional>

namespace Engine {

class Scene {
public:
    explicit Scene(const std::string& name = "Untitled Scene");
    ~Scene();

    const std::string& getName() const { return m_name; }
    void setName(const std::string& name) { m_name = name; }

    // ── Entity management ────────────────────────────────────────────────
    Entity& createEntity(const std::string& name = "Entity");
    Entity& createChildEntity(Entity& parent, const std::string& name = "Entity");
    void    destroyEntity(EntityID id);
    Entity* findEntity(EntityID id);

    const std::vector<std::unique_ptr<Entity>>& getAllEntities() const { return m_entities; }

    /// Root entities only (no parent)
    std::vector<Entity*> getRootEntities() const;

    // ── Components ───────────────────────────────────────────────────────
    ComponentRegistry&       getRegistry()       { return m_registry; }
    const ComponentRegistry& getRegistry() const { return m_registry; }

    template<typename T>
    T& addComponent(EntityID id, const T& comp = T{}) {
        m_registry.add<T>(id, comp);
        return m_registry.get<T>(id);
    }

    template<typename T>
    T& getComponent(EntityID id) { return m_registry.get<T>(id); }

    template<typename T>
    const T& getComponent(EntityID id) const { return m_registry.get<T>(id); }

    template<typename T>
    bool hasComponent(EntityID id) const { return m_registry.has<T>(id); }

    template<typename T>
    void removeComponent(EntityID id) { m_registry.remove<T>(id); }

    // ── Update ───────────────────────────────────────────────────────────
    void update(float dt);

private:
    void destroyEntityRecursive(Entity* entity);

    std::string m_name;
    std::vector<std::unique_ptr<Entity>> m_entities;
    ComponentRegistry m_registry;
};

} // namespace Engine

