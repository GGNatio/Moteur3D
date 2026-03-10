#pragma once

#include <string>
#include <filesystem>
#include <functional>

namespace Engine {

class Scene;

class AssetBrowserPanel {
public:
    AssetBrowserPanel();

    void onImGui();

    void setRootPath(const std::string& path);

    /// Callback triggered when user wants to import an asset (type: 0=mesh,1=texture,2=shader,3=entity)
    void setImportCallback(std::function<void(int type)> cb) { m_importCallback = std::move(cb); }

    void setScene(Scene* scene) { m_scene = scene; }
    void setEntitiesDir(const std::string& dir) { m_entitiesDir = dir; }

private:
    std::filesystem::path m_rootPath;
    std::filesystem::path m_currentPath;
    std::function<void(int type)> m_importCallback;
    Scene* m_scene = nullptr;
    std::string m_entitiesDir;
};

} // namespace Engine

