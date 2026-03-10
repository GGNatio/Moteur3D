#pragma once

#include <string>
#include <unordered_map>
#include <vector>
#include <functional>
#include <memory>

namespace Engine {

class Scene;
struct TransformComponent;

// ── ScriptInstance ───────────────────────────────────────────────────────────
// Holds the state for one running script on one entity.
// The actual script class is compiled into a shared library.
// We use C-style function pointers from dlopen/LoadLibrary.

struct ScriptInstanceData {
    void* instance = nullptr;   // pointer to the Game::ScriptBase subclass
    uint32_t entityId = 0;
};

// Function pointers from the shared library
using CreateScriptFn  = void* (*)(const char* className);
using DestroyScriptFn = void  (*)(void* instance);
using OnCreateFn      = void  (*)(void* instance);
using OnUpdateFn      = void  (*)(void* instance, float dt, float* position, float* rotation, float* scale);
using OnDestroyFn     = void  (*)(void* instance);
using GetInputKeyFn   = bool  (*)(int key);

// ── ScriptRuntime ────────────────────────────────────────────────────────────
class ScriptRuntime {
public:
    ScriptRuntime() = default;
    ~ScriptRuntime();

    /// Compile all scripts in the project scripts directory into a shared library
    bool compileScripts(const std::string& scriptsDir, const std::string& outputDir);

    /// Load the compiled shared library
    bool loadLibrary(const std::string& libPath);

    /// Unload the shared library and destroy all script instances
    void unloadLibrary();

    /// Create script instances for all entities with ScriptComponent
    void createInstances(Scene& scene);

    /// Call onUpdate for all script instances, syncing transforms
    void updateAll(Scene& scene, float dt);

    /// Destroy all script instances
    void destroyAll();

    bool isLoaded() const { return m_libHandle != nullptr; }
    bool isPlaying() const { return m_playing; }
    void setPlaying(bool p) { m_playing = p; }

    const std::string& getLastError() const { return m_lastError; }

private:
    void* m_libHandle = nullptr;
    bool  m_playing   = false;
    std::string m_lastError;
    std::string m_libPath;

    // Function pointers from shared lib
    CreateScriptFn  m_createFn  = nullptr;
    DestroyScriptFn m_destroyFn = nullptr;
    OnCreateFn      m_onCreateFn  = nullptr;
    OnUpdateFn      m_onUpdateFn  = nullptr;
    OnDestroyFn     m_onDestroyFn = nullptr;

    // Active script instances
    std::vector<ScriptInstanceData> m_instances;
};

} // namespace Engine

