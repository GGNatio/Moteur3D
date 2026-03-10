#include "SceneManager.h"
#include "Core/Log.h"

namespace Engine {

SceneManager::SceneManager() {
    LOG_INFO("SceneManager initialized.");
}

Scene& SceneManager::createScene(const std::string& name) {
    auto scene = std::make_shared<Scene>(name);

    // If a scene with the same name exists and is the active scene, update the pointer
    auto it = m_scenes.find(name);
    if (it != m_scenes.end() && m_activeScene == it->second.get()) {
        m_activeScene = scene.get();
    }

    m_scenes[name] = scene;

    if (!m_activeScene) {
        m_activeScene = scene.get();
    }
    return *scene;
}

void SceneManager::removeScene(const std::string& name) {
    auto it = m_scenes.find(name);
    if (it != m_scenes.end()) {
        if (m_activeScene == it->second.get()) {
            m_activeScene = nullptr;
        }
        m_scenes.erase(it);
    }
}

Scene* SceneManager::getScene(const std::string& name) {
    auto it = m_scenes.find(name);
    return (it != m_scenes.end()) ? it->second.get() : nullptr;
}

void SceneManager::setActiveScene(const std::string& name) {
    auto* scene = getScene(name);
    if (scene) {
        m_activeScene = scene;
        LOG_INFO("Active scene set to: " << name);
    } else {
        LOG_WARN("Scene not found: " << name);
    }
}

} // namespace Engine

