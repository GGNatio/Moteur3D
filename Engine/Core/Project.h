#pragma once

#include <string>
#include <filesystem>

namespace Engine {

struct ProjectInfo {
    std::string name;
    std::string path;           // Full path to the project directory
    std::string scenesDir;
    std::string scriptsDir;
    std::string assetsDir;
    std::string meshesDir;
    std::string texturesDir;
    std::string shadersDir;
    std::string materialsDir;
};

class Project {
public:
    Project() = default;

    /// Create a new project on disk
    static bool create(const std::string& name, const std::string& parentPath, ProjectInfo& outInfo);

    /// Open an existing project from a directory
    static bool open(const std::string& projectPath, ProjectInfo& outInfo);

    /// Check if a directory is a valid Moteur3D project
    static bool isValidProject(const std::string& path);

    static constexpr const char* PROJECT_FILE = "project.m3d";
};

} // namespace Engine

