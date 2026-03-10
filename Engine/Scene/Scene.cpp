#include "Scene.h"
#include "Core/Log.h"
#include <algorithm>

namespace Engine {

Scene::Scene(const std::string& name)
    : m_name(name) {
    LOG_INFO("Scene created: " << m_name);
}

Scene::~Scene() {
    m_entities.clear();
    LOG_INFO("Scene destroyed: " << m_name);
}

Entity& Scene::createEntity(const std::string& name) {
    EntityID id = Entity::generateID();
    auto entity = std::make_unique<Entity>(id, name, this);

    // Automatically add TagComponent and TransformComponent
    m_registry.add<TagComponent>(id, TagComponent{name});
    m_registry.add<TransformComponent>(id, TransformComponent{});

    auto& ref = *entity;
    m_entities.push_back(std::move(entity));
    return ref;
}

Entity& Scene::createChildEntity(Entity& parent, const std::string& name) {
    auto& child = createEntity(name);
    child.setParent(&parent);
    return child;
}

void Scene::destroyEntity(EntityID id) {
    auto* entity = findEntity(id);
    if (!entity) return;

    destroyEntityRecursive(entity);
}

void Scene::destroyEntityRecursive(Entity* entity) {
    // Destroy children first (copy the list since it will be modified)
    auto children = entity->getChildren();
    for (auto* child : children) {
        destroyEntityRecursive(child);
    }

    // Detach from parent
    if (entity->getParent()) {
        entity->getParent()->removeChild(entity);
    }

    // Remove all components
    m_registry.removeAll(entity->getId());

    // Remove from entity list
    auto it = std::find_if(m_entities.begin(), m_entities.end(),
        [entity](const auto& e) { return e.get() == entity; });
    if (it != m_entities.end()) {
        m_entities.erase(it);
    }
}

Entity* Scene::findEntity(EntityID id) {
    for (auto& e : m_entities) {
        if (e->getId() == id) return e.get();
    }
    return nullptr;
}

std::vector<Entity*> Scene::getRootEntities() const {
    std::vector<Entity*> roots;
    for (auto& e : m_entities) {
        if (!e->getParent()) {
            roots.push_back(e.get());
        }
    }
    return roots;
}

void Scene::update(float /*dt*/) {
    // Systems will be called here in the future
}

} // namespace Engine

