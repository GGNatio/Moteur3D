#pragma once

#include "ECS/Entity.h"
#include <string>
#include <vector>

namespace Engine {

class Scene;

class BlueprintPanel {
public:
    BlueprintPanel() = default;

    /// Open the blueprint view for an entity
    void open(Entity* entity, Scene* scene, const std::string& entitiesDir);

    /// Close and go back to scene view
    void close();

    /// Draw the panel
    void onImGui();

    bool isOpen() const { return m_isOpen; }
    Entity* getEntity() const { return m_entity; }

private:
    void loadScript();
    void saveScript();

    Entity*     m_entity = nullptr;
    Scene*      m_scene  = nullptr;
    bool        m_isOpen = false;
    bool        m_dirty  = false;
    std::string m_scriptPath;
    std::string m_headerPath;
    std::string m_className;
    std::string m_entitiesDir;

    // Script editor buffer
    std::vector<char> m_textBuffer;
    static constexpr size_t TEXT_BUFFER_SIZE = 64 * 1024; // 64KB
};

} // namespace Engine

