#pragma once

#include "ECS/Entity.h"
#include <string>

namespace Engine {

class Scene;
class AssetManager;

class PropertiesPanel {
public:
    PropertiesPanel() = default;

    void onImGui(Scene* scene, Entity* selectedEntity);

    void setAssetManager(AssetManager* am) { m_assetManager = am; }

private:
    template<typename T, typename UIFunc>
    void drawComponent(const std::string& name, Scene* scene,
                       EntityID entityId, UIFunc uiFunc);

    void drawAddComponentMenu(Scene* scene, EntityID entityId);

    // Custom styled vec3 control
    static void drawVec3Control(const std::string& label, float* values,
                                float resetValue = 0.0f, float speed = 0.1f);

    AssetManager* m_assetManager = nullptr;
};

} // namespace Engine

