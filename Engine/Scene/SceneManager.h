#pragma once

#include "Scene.h"
#include <unordered_map>
#include <memory>
#include <string>

namespace Engine {

class SceneManager {
public:
    SceneManager();
    ~SceneManager() = default;

    Scene& createScene(const std::string& name);
    void   removeScene(const std::string& name);
    Scene* getScene(const std::string& name);

    void   setActiveScene(const std::string& name);
    Scene* getActiveScene() { return m_activeScene; }
    const Scene* getActiveScene() const { return m_activeScene; }

    const auto& getAllScenes() const { return m_scenes; }

private:
    std::unordered_map<std::string, std::shared_ptr<Scene>> m_scenes;
    Scene* m_activeScene = nullptr;
};

} // namespace Engine

