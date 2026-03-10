#pragma once

#include "ECS/Entity.h"
#include <string>

namespace Engine {

class Scene;

class SceneHierarchyPanel {
public:
    SceneHierarchyPanel() = default;

    void onImGui(Scene* scene);

    Entity* getSelectedEntity() const { return m_selectedEntity; }
    void    setSelectedEntity(Entity* e) { m_selectedEntity = e; }
    void    clearSelection()          { m_selectedEntity = nullptr; }

    /// Returns the entity that was double-clicked this frame (or nullptr)
    Entity* consumeDoubleClicked() {
        Entity* e = m_doubleClickedEntity;
        m_doubleClickedEntity = nullptr;
        return e;
    }

    void setScriptsDir(const std::string& dir) { m_scriptsDir = dir; }
    void setEntitiesDir(const std::string& dir) { m_entitiesDir = dir; }

private:
    void drawEntityNode(Entity* entity, Scene* scene);
    void syncEntityFilesIfNeeded(Scene* scene);
    const char* getEntityIcon(Scene* scene, EntityID id);

    Entity*     m_selectedEntity      = nullptr;
    Entity*     m_doubleClickedEntity = nullptr;
    std::string m_scriptsDir;
    std::string m_entitiesDir;
};

} // namespace Engine

