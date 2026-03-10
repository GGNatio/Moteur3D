#include "Project.h"
#include "Log.h"

#include <fstream>

namespace Engine {

bool Project::create(const std::string& name, const std::string& parentPath, ProjectInfo& outInfo) {
    namespace fs = std::filesystem;

    fs::path projectDir = fs::path(parentPath) / name;

    // Create directories
    try {
        fs::create_directories(projectDir);
        fs::create_directories(projectDir / "Scenes");
        fs::create_directories(projectDir / "Scripts");
        fs::create_directories(projectDir / "Assets" / "Meshes");
        fs::create_directories(projectDir / "Assets" / "Textures");
        fs::create_directories(projectDir / "Assets" / "Shaders");
        fs::create_directories(projectDir / "Assets" / "Materials");
    } catch (const std::exception& e) {
        LOG_ERROR("Failed to create project directories: " << e.what());
        return false;
    }

    // Write project file
    std::ofstream projFile(projectDir / PROJECT_FILE);
    if (!projFile.is_open()) {
        LOG_ERROR("Failed to create project file.");
        return false;
    }
    projFile << "name=" << name << "\n";
    projFile << "version=1\n";
    projFile << "engine=Moteur3D\n";
    projFile.close();

    // Create a default scene file
    std::ofstream sceneFile(projectDir / "Scenes" / "Default.scene");
    sceneFile << "scene_name=Default Scene\n";
    sceneFile.close();

    // Create a default script header template
    std::ofstream scriptBase(projectDir / "Scripts" / "ScriptBase.h");
    scriptBase << R"(#pragma once

// Base class for entity scripts in Moteur3D.
// Derive from this to create gameplay behavior.
// Your script's onUpdate(dt) will be called every frame during Play mode.

namespace Game {

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

struct Transform {
    Vec3 position;
    Vec3 rotation;  // Euler degrees
    Vec3 scale = {1, 1, 1};
};

// Key codes (same as GLFW)
namespace Key {
    constexpr int W = 87, A = 65, S = 83, D = 68;
    constexpr int Space = 32, LeftShift = 340, LeftControl = 341;
    constexpr int Up = 265, Down = 264, Left = 263, Right = 262;
    constexpr int Escape = 256;
    constexpr int Q = 81, E = 69;
}

class ScriptBase {
public:
    virtual ~ScriptBase() = default;

    /// Called once when Play starts
    virtual void onCreate()          {}
    /// Called every frame with delta time
    virtual void onUpdate(float dt)  {}
    /// Called when Play stops
    virtual void onDestroy()         {}

    // The entity's transform — read/write this to move the entity
    Transform transform;
};

} // namespace Game
)";
    scriptBase.close();

    // Fill output
    outInfo.name        = name;
    outInfo.path        = projectDir.string();
    outInfo.scenesDir   = (projectDir / "Scenes").string();
    outInfo.scriptsDir  = (projectDir / "Scripts").string();
    outInfo.assetsDir   = (projectDir / "Assets").string();
    outInfo.meshesDir   = (projectDir / "Assets" / "Meshes").string();
    outInfo.texturesDir = (projectDir / "Assets" / "Textures").string();
    outInfo.shadersDir  = (projectDir / "Assets" / "Shaders").string();
    outInfo.materialsDir= (projectDir / "Assets" / "Materials").string();

    LOG_INFO("Project created: " << projectDir.string());
    return true;
}

bool Project::open(const std::string& projectPath, ProjectInfo& outInfo) {
    namespace fs = std::filesystem;

    fs::path projDir(projectPath);
    fs::path projFile = projDir / PROJECT_FILE;

    if (!fs::exists(projFile)) {
        LOG_ERROR("Not a valid Moteur3D project: " << projectPath);
        return false;
    }

    // Parse project file
    std::ifstream ifs(projFile);
    std::string line;
    while (std::getline(ifs, line)) {
        auto eq = line.find('=');
        if (eq != std::string::npos) {
            std::string key = line.substr(0, eq);
            std::string val = line.substr(eq + 1);
            if (key == "name") outInfo.name = val;
        }
    }

    if (outInfo.name.empty()) {
        outInfo.name = projDir.filename().string();
    }

    outInfo.path        = projDir.string();
    outInfo.scenesDir   = (projDir / "Scenes").string();
    outInfo.scriptsDir  = (projDir / "Scripts").string();
    outInfo.assetsDir   = (projDir / "Assets").string();
    outInfo.meshesDir   = (projDir / "Assets" / "Meshes").string();
    outInfo.texturesDir = (projDir / "Assets" / "Textures").string();
    outInfo.shadersDir  = (projDir / "Assets" / "Shaders").string();
    outInfo.materialsDir= (projDir / "Assets" / "Materials").string();

    // Ensure directories exist
    fs::create_directories(outInfo.scenesDir);
    fs::create_directories(outInfo.scriptsDir);
    fs::create_directories(outInfo.meshesDir);
    fs::create_directories(outInfo.texturesDir);
    fs::create_directories(outInfo.shadersDir);
    fs::create_directories(outInfo.materialsDir);

    LOG_INFO("Project opened: " << outInfo.name << " at " << outInfo.path);
    return true;
}

bool Project::isValidProject(const std::string& path) {
    return std::filesystem::exists(std::filesystem::path(path) / PROJECT_FILE);
}

} // namespace Engine

