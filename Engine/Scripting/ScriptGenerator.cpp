#include "ScriptGenerator.h"
#include "Core/Log.h"

#include <fstream>
#include <algorithm>
#include <cctype>

namespace Engine {

static std::string sanitizeClassName(const std::string& name) {
    std::string result;
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') {
            result += c;
        } else if (c == ' ') {
            result += '_';
        }
    }
    if (!result.empty() && std::isdigit(static_cast<unsigned char>(result[0]))) {
        result = "_" + result;
    }
    if (result.empty()) result = "MyScript";
    return result;
}

bool ScriptGenerator::generate(const std::string& scriptsDir,
                                const std::string& className)
{
    namespace fs = std::filesystem;

    std::string sanitized = sanitizeClassName(className);
    fs::path hPath  = fs::path(scriptsDir) / (sanitized + ".h");
    fs::path cppPath = fs::path(scriptsDir) / (sanitized + ".cpp");

    // Don't overwrite existing files
    if (fs::exists(hPath) || fs::exists(cppPath)) {
        LOG_WARN("Script files already exist for: " << sanitized);
        return false;
    }

    fs::create_directories(scriptsDir);

    // Write header
    {
        std::ofstream ofs(hPath);
        if (!ofs.is_open()) {
            LOG_ERROR("Failed to create script header: " << hPath.string());
            return false;
        }
        ofs << generateHeader(sanitized);
    }

    // Write source
    {
        std::ofstream ofs(cppPath);
        if (!ofs.is_open()) {
            LOG_ERROR("Failed to create script source: " << cppPath.string());
            return false;
        }
        ofs << generateSource(sanitized);
    }

    LOG_INFO("Script created: " << sanitized << " (.h + .cpp)");
    return true;
}

std::string ScriptGenerator::generateHeader(const std::string& className) {
    return
        "#pragma once\n"
        "\n"
        "#include \"ScriptBase.h\"\n"
        "\n"
        "namespace Game {\n"
        "\n"
        "class " + className + " : public ScriptBase {\n"
        "public:\n"
        "    " + className + "() = default;\n"
        "    ~" + className + "() override = default;\n"
        "\n"
        "    void onCreate() override;\n"
        "    void onUpdate(float dt) override;\n"
        "    void onDestroy() override;\n"
        "\n"
        "private:\n"
        "    float m_speed = 5.0f;\n"
        "};\n"
        "\n"
        "} // namespace Game\n";
}

std::string ScriptGenerator::generateSource(const std::string& className) {
    return
        "#include \"" + className + ".h\"\n"
        "\n"
        "namespace Game {\n"
        "\n"
        "void " + className + "::onCreate() {\n"
        "    // Called once when Play starts\n"
        "}\n"
        "\n"
        "void " + className + "::onUpdate(float dt) {\n"
        "    // Called every frame during Play\n"
        "    // Example: move with WASD\n"
        "    //\n"
        "    // if (Key::W is pressed) — use the GLFW key codes from ScriptBase.h\n"
        "    // transform.position.z -= m_speed * dt;  // forward\n"
        "    // transform.position.x += m_speed * dt;  // right\n"
        "    // transform.position.y += m_speed * dt;  // up\n"
        "}\n"
        "\n"
        "void " + className + "::onDestroy() {\n"
        "    // Called when Play stops\n"
        "}\n"
        "\n"
        "} // namespace Game\n";
}

} // namespace Engine

