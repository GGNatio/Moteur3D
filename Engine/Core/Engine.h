#pragma once

#include <memory>

namespace Engine {

class Window;
class Renderer;
class SceneManager;
class ImGuiBackend;
class EditorUI;
class PhysicsWorld;
class AssetManager;
class EditorCamera;
class ScriptRuntime;

class EngineApp {
public:
    EngineApp(int width = 1280, int height = 720, const char* title = "Moteur3D");
    ~EngineApp();

    EngineApp(const EngineApp&) = delete;
    EngineApp& operator=(const EngineApp&) = delete;

    void run();

private:
    void mainLoop();
    void cleanup();

    std::unique_ptr<Window>        m_window;
    std::unique_ptr<Renderer>      m_renderer;
    std::unique_ptr<SceneManager>  m_sceneManager;
    std::unique_ptr<PhysicsWorld>  m_physicsWorld;
    std::unique_ptr<AssetManager>  m_assetManager;
    std::unique_ptr<EditorCamera>  m_editorCamera;
    std::unique_ptr<ImGuiBackend>  m_imguiBackend;
    std::unique_ptr<EditorUI>      m_editorUI;
    std::unique_ptr<ScriptRuntime> m_scriptRuntime;

    bool  m_running  = false;
    float m_lastTime = 0.0f;
};

} // namespace Engine

