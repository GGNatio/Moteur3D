#include "ScriptRuntime.h"
#include "Scene/Scene.h"
#include "ECS/Components.h"
#include "Core/Log.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdlib>

#ifdef _WIN32
    #include <windows.h>
    #define DYNLIB_LOAD(path)       LoadLibraryA(path)
    #define DYNLIB_SYM(handle, sym) GetProcAddress((HMODULE)handle, sym)
    #define DYNLIB_UNLOAD(handle)   FreeLibrary((HMODULE)handle)
    #define DYNLIB_EXT              ".dll"
#else
    #include <dlfcn.h>
    #define DYNLIB_LOAD(path)       dlopen(path, RTLD_NOW)
    #define DYNLIB_SYM(handle, sym) dlsym(handle, sym)
    #define DYNLIB_UNLOAD(handle)   dlclose(handle)
    #ifdef __APPLE__
        #define DYNLIB_EXT          ".dylib"
    #else
        #define DYNLIB_EXT          ".so"
    #endif
#endif

namespace Engine {

ScriptRuntime::~ScriptRuntime() {
    destroyAll();
    unloadLibrary();
}

// ── Compile scripts ──────────────────────────────────────────────────────────

bool ScriptRuntime::compileScripts(const std::string& scriptsDir, const std::string& outputDir) {
    namespace fs = std::filesystem;

    // Collect all .cpp files in the scripts directory AND its parent's Entities/ dir
    std::vector<std::string> sourceFiles;
    std::vector<std::string> includeDirs;

    // Primary scripts directory
    if (fs::exists(scriptsDir)) {
        includeDirs.push_back(scriptsDir);
        for (auto& entry : fs::recursive_directory_iterator(scriptsDir)) {
            if (entry.path().extension() == ".cpp") {
                sourceFiles.push_back(entry.path().string());
            }
        }
    }

    // Also check Entities/ directory (sibling to Scripts/)
    fs::path entitiesDir = fs::path(scriptsDir).parent_path() / "Entities";
    if (fs::exists(entitiesDir)) {
        includeDirs.push_back(entitiesDir.string());
        for (auto& entry : fs::recursive_directory_iterator(entitiesDir)) {
            if (entry.path().extension() == ".cpp") {
                sourceFiles.push_back(entry.path().string());
            }
            // Also add subdirectories as include paths
            if (entry.is_directory()) {
                includeDirs.push_back(entry.path().string());
            }
        }
    }

    if (sourceFiles.empty()) {
        m_lastError = "No script files found. Create a scripted entity first.";
        LOG_WARN(m_lastError);
        return false;
    }

    LOG_INFO("Found " << sourceFiles.size() << " script file(s) to compile");
    for (auto& f : sourceFiles) {
        LOG_DEBUG("  Script: " << fs::path(f).filename().string());
    }

    fs::create_directories(outputDir);

    // Generate a bridge file that exports C functions for creating/updating scripts
    std::string bridgePath = (fs::path(outputDir) / "ScriptBridge.cpp").string();
    std::string libPath = (fs::path(outputDir) / ("GameScripts" + std::string(DYNLIB_EXT))).string();

    // Find all class names from .h/.hpp files in all include directories
    struct ScriptClassInfo {
        std::string className;
        std::string headerFilename;
    };
    std::vector<ScriptClassInfo> scriptClasses;
    for (auto& dir : includeDirs) {
        for (auto& entry : fs::recursive_directory_iterator(dir)) {
            std::string ext = entry.path().extension().string();
            if (ext == ".h" || ext == ".hpp") {
                std::ifstream ifs(entry.path());
                std::string line;
                while (std::getline(ifs, line)) {
                    auto pos = line.find("class ");
                    auto posBase = line.find(": public ScriptBase");
                    if (pos != std::string::npos && posBase != std::string::npos) {
                        std::string className = line.substr(pos + 6, posBase - (pos + 6));
                        while (!className.empty() && className.back() == ' ') className.pop_back();
                        while (!className.empty() && className.front() == ' ') className.erase(className.begin());
                        if (!className.empty()) {
                            scriptClasses.push_back({className, entry.path().filename().string()});
                            LOG_DEBUG("  Found script class: " << className << " in " << entry.path().filename().string());
                        }
                    }
                }
            }
        }
    }

    if (scriptClasses.empty()) {
        m_lastError = "No script classes found (no 'class X : public ScriptBase')";
        LOG_WARN(m_lastError);
        return false;
    }

    // Generate bridge source
    {
        std::ofstream bridge(bridgePath);
        bridge << "// Auto-generated script bridge\n";
        bridge << "#include \"ScriptBase.h\"\n";
        for (auto& sc : scriptClasses) {
            bridge << "#include \"" << sc.headerFilename << "\"\n";
        }
        bridge << "#include <cstring>\n\n";

        // Platform export macro
        bridge << "#ifdef _WIN32\n";
        bridge << "  #define EXPORT __declspec(dllexport)\n";
        bridge << "#else\n";
        bridge << "  #define EXPORT __attribute__((visibility(\"default\")))\n";
        bridge << "#endif\n\n";

        // Create function
        bridge << "extern \"C\" EXPORT void* CreateScript(const char* className) {\n";
        for (auto& sc : scriptClasses) {
            bridge << "    if (strcmp(className, \"" << sc.className << "\") == 0) return new Game::" << sc.className << "();\n";
        }
        bridge << "    return nullptr;\n";
        bridge << "}\n\n";

        // Destroy function
        bridge << "extern \"C\" EXPORT void DestroyScript(void* instance) {\n";
        bridge << "    delete static_cast<Game::ScriptBase*>(instance);\n";
        bridge << "}\n\n";

        // OnCreate
        bridge << "extern \"C\" EXPORT void ScriptOnCreate(void* instance) {\n";
        bridge << "    static_cast<Game::ScriptBase*>(instance)->onCreate();\n";
        bridge << "}\n\n";

        // OnUpdate — syncs transform data in and out
        bridge << "extern \"C\" EXPORT void ScriptOnUpdate(void* instance, float dt,\n";
        bridge << "    float* position, float* rotation, float* scale) {\n";
        bridge << "    auto* script = static_cast<Game::ScriptBase*>(instance);\n";
        bridge << "    // Sync in\n";
        bridge << "    script->transform.position.x = position[0];\n";
        bridge << "    script->transform.position.y = position[1];\n";
        bridge << "    script->transform.position.z = position[2];\n";
        bridge << "    script->transform.rotation.x = rotation[0];\n";
        bridge << "    script->transform.rotation.y = rotation[1];\n";
        bridge << "    script->transform.rotation.z = rotation[2];\n";
        bridge << "    script->transform.scale.x    = scale[0];\n";
        bridge << "    script->transform.scale.y    = scale[1];\n";
        bridge << "    script->transform.scale.z    = scale[2];\n";
        bridge << "    // Update\n";
        bridge << "    script->onUpdate(dt);\n";
        bridge << "    // Sync out\n";
        bridge << "    position[0] = script->transform.position.x;\n";
        bridge << "    position[1] = script->transform.position.y;\n";
        bridge << "    position[2] = script->transform.position.z;\n";
        bridge << "    rotation[0] = script->transform.rotation.x;\n";
        bridge << "    rotation[1] = script->transform.rotation.y;\n";
        bridge << "    rotation[2] = script->transform.rotation.z;\n";
        bridge << "    scale[0] = script->transform.scale.x;\n";
        bridge << "    scale[1] = script->transform.scale.y;\n";
        bridge << "    scale[2] = script->transform.scale.z;\n";
        bridge << "}\n\n";

        // OnDestroy
        bridge << "extern \"C\" EXPORT void ScriptOnDestroy(void* instance) {\n";
        bridge << "    static_cast<Game::ScriptBase*>(instance)->onDestroy();\n";
        bridge << "}\n\n";

        bridge.close();
    }

    // Compile all .cpp files + bridge into a shared library
    std::ostringstream cmd;
#ifdef _WIN32
    cmd << "cl /std:c++20 /LD /EHsc /O2 ";
#else
    cmd << "c++ -std=c++20 -shared -fPIC -fvisibility=hidden -O2 ";
#ifdef __APPLE__
    cmd << "-dynamiclib -undefined dynamic_lookup ";
#endif
#endif

    // Include all directories for headers
    for (auto& dir : includeDirs) {
        cmd << "-I\"" << dir << "\" ";
    }

    // Add source files
    for (auto& src : sourceFiles) {
        cmd << "\"" << src << "\" ";
    }
    cmd << "\"" << bridgePath << "\" ";

#ifdef _WIN32
    cmd << "/Fe:\"" << libPath << "\"";
#else
    cmd << "-o \"" << libPath << "\"";
#endif

    cmd << " 2>&1";

    LOG_INFO("Compiling scripts...");
    LOG_DEBUG("Command: " << cmd.str());

    // Execute compilation
    FILE* pipe = popen(cmd.str().c_str(), "r");
    if (!pipe) {
        m_lastError = "Failed to execute compiler";
        LOG_ERROR(m_lastError);
        return false;
    }

    std::string output;
    char buf[256];
    while (fgets(buf, sizeof(buf), pipe)) {
        output += buf;
    }
    int result = pclose(pipe);

    if (result != 0) {
        m_lastError = "Compilation failed:\n" + output;
        LOG_ERROR("Script compilation failed:");
        LOG_ERROR(output);
        return false;
    }

    if (!output.empty()) {
        LOG_WARN("Compiler output: " << output);
    }

    m_libPath = libPath;
    LOG_INFO("Scripts compiled successfully: " << libPath);
    return true;
}

// ── Load / Unload ────────────────────────────────────────────────────────────

bool ScriptRuntime::loadLibrary(const std::string& libPath) {
    unloadLibrary();

    m_libHandle = DYNLIB_LOAD(libPath.c_str());
    if (!m_libHandle) {
#ifndef _WIN32
        m_lastError = std::string("Failed to load library: ") + dlerror();
#else
        m_lastError = "Failed to load library: " + libPath;
#endif
        LOG_ERROR(m_lastError);
        return false;
    }

    m_createFn    = (CreateScriptFn) DYNLIB_SYM(m_libHandle, "CreateScript");
    m_destroyFn   = (DestroyScriptFn)DYNLIB_SYM(m_libHandle, "DestroyScript");
    m_onCreateFn  = (OnCreateFn)     DYNLIB_SYM(m_libHandle, "ScriptOnCreate");
    m_onUpdateFn  = (OnUpdateFn)     DYNLIB_SYM(m_libHandle, "ScriptOnUpdate");
    m_onDestroyFn = (OnDestroyFn)    DYNLIB_SYM(m_libHandle, "ScriptOnDestroy");

    if (!m_createFn || !m_destroyFn || !m_onCreateFn || !m_onUpdateFn || !m_onDestroyFn) {
        m_lastError = "Missing exported functions in script library";
        LOG_ERROR(m_lastError);
        unloadLibrary();
        return false;
    }

    m_libPath = libPath;
    LOG_INFO("Script library loaded: " << libPath);
    return true;
}

void ScriptRuntime::unloadLibrary() {
    destroyAll();

    if (m_libHandle) {
        DYNLIB_UNLOAD(m_libHandle);
        m_libHandle = nullptr;
        LOG_INFO("Script library unloaded.");
    }

    m_createFn = nullptr;
    m_destroyFn = nullptr;
    m_onCreateFn = nullptr;
    m_onUpdateFn = nullptr;
    m_onDestroyFn = nullptr;
}

// ── Instance management ──────────────────────────────────────────────────────

void ScriptRuntime::createInstances(Scene& scene) {
    if (!m_createFn) return;

    for (auto& entityPtr : scene.getAllEntities()) {
        uint32_t id = entityPtr->getId();
        if (!scene.hasComponent<ScriptComponent>(id)) continue;

        auto& sc = scene.getComponent<ScriptComponent>(id);
        if (sc.className.empty()) continue;

        void* instance = m_createFn(sc.className.c_str());
        if (instance) {
            ScriptInstanceData data;
            data.instance = instance;
            data.entityId = id;
            m_instances.push_back(data);

            // Call onCreate
            m_onCreateFn(instance);
            LOG_INFO("Script instance created: " << sc.className << " on entity " << entityPtr->getName());
        } else {
            LOG_WARN("Failed to create script instance: " << sc.className);
        }
    }
}

void ScriptRuntime::updateAll(Scene& scene, float dt) {
    if (!m_onUpdateFn) return;

    for (auto& inst : m_instances) {
        if (!scene.hasComponent<TransformComponent>(inst.entityId)) continue;
        auto& transform = scene.getComponent<TransformComponent>(inst.entityId);

        // Pass transform data to script
        float pos[3] = { transform.position.x, transform.position.y, transform.position.z };
        float rot[3] = { transform.rotation.x, transform.rotation.y, transform.rotation.z };
        float scl[3] = { transform.scale.x,    transform.scale.y,    transform.scale.z };

        m_onUpdateFn(inst.instance, dt, pos, rot, scl);

        // Sync back
        transform.position = { pos[0], pos[1], pos[2] };
        transform.rotation = { rot[0], rot[1], rot[2] };
        transform.scale    = { scl[0], scl[1], scl[2] };
    }
}

void ScriptRuntime::destroyAll() {
    if (m_onDestroyFn) {
        for (auto& inst : m_instances) {
            m_onDestroyFn(inst.instance);
        }
    }
    if (m_destroyFn) {
        for (auto& inst : m_instances) {
            m_destroyFn(inst.instance);
        }
    }
    m_instances.clear();
}

} // namespace Engine

