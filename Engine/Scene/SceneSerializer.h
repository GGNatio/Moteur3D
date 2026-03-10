#pragma once

#include <string>

namespace Engine {

class Scene;
struct ProjectInfo;

class SceneSerializer {
public:
    /// Save a scene to a .scene file (JSON-like format)
    static bool save(const Scene& scene, const std::string& filePath);

    /// Load a scene from a .scene file
    static bool load(Scene& scene, const std::string& filePath);

    /// Save entity script files (.hpp/.cpp) for all entities in the project
    static void syncEntityFiles(const Scene& scene, const std::string& entitiesDir);
};

} // namespace Engine

