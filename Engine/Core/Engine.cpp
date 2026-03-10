#include "Engine.h"
#include "Log.h"
#include "Window/Window.h"
#include "Renderer/Renderer.h"
#include "Renderer/EditorCamera.h"
#include "Scene/SceneManager.h"
#include "Physics/PhysicsWorld.h"
#include "Assets/AssetManager.h"
#include "Input/Input.h"
#include "Editor/ImGuiBackend.h"
#include "Editor/EditorUI.h"
#include "Scripting/ScriptRuntime.h"

#include <GLFW/glfw3.h>

namespace Engine {

EngineApp::EngineApp(int width, int height, const char* title) {
    LOG_INFO("Initializing Moteur3D engine...");

    m_window   = std::make_unique<Window>(width, height, title);
    m_renderer = std::make_unique<Renderer>(*m_window);

    // Input
    Input::init(m_window->getHandle());

    // Scene Manager + systems
    m_sceneManager  = std::make_unique<SceneManager>();
    m_physicsWorld  = std::make_unique<PhysicsWorld>();
    m_assetManager  = std::make_unique<AssetManager>();
    m_editorCamera  = std::make_unique<EditorCamera>();
    m_scriptRuntime = std::make_unique<ScriptRuntime>();

    // Connect renderer to scene systems
    m_renderer->setAssetManager(m_assetManager.get());
    m_renderer->setEditorCamera(m_editorCamera.get());

    // ImGui Backend
    m_imguiBackend = std::make_unique<ImGuiBackend>(
        m_window->getHandle(),
        m_renderer->getVulkanContext(),
        m_renderer->getRenderPass(),
        m_renderer->getSwapchainImageCount()
    );
    m_renderer->setImGuiBackend(m_imguiBackend.get());

    // Editor UI
    m_editorUI = std::make_unique<EditorUI>();
    m_editorUI->setSceneManager(m_sceneManager.get());
    m_editorUI->setScriptRuntime(m_scriptRuntime.get());
    m_editorUI->setEditorCamera(m_editorCamera.get());
    m_editorUI->setRenderer(m_renderer.get());
    m_editorUI->setAssetManager(m_assetManager.get());

    m_running  = true;
    m_lastTime = static_cast<float>(glfwGetTime());
    LOG_INFO("Engine initialized successfully.");
}

EngineApp::~EngineApp() {
    cleanup();
}

void EngineApp::run() {
    mainLoop();
}

void EngineApp::mainLoop() {
    while (m_running && !m_window->shouldClose()) {
        // Delta time
        float currentTime = static_cast<float>(glfwGetTime());
        float dt = currentTime - m_lastTime;
        m_lastTime = currentTime;

        m_window->pollEvents();
        Input::update();

        // Update editor camera (only when not playing or always for editor)
        m_editorCamera->update(dt);

        // Set the active scene for rendering
        Scene* activeScene = m_sceneManager->getActiveScene();
        m_renderer->setScene(activeScene);

        // Update scripts if playing
        if (m_scriptRuntime->isPlaying() && activeScene) {
            m_scriptRuntime->updateAll(*activeScene, dt);
        }

        // ImGui new frame + editor UI
        m_imguiBackend->newFrame();
        m_editorUI->onUpdate(activeScene);

        // Let viewport panel tell the camera if it's hovered
        m_editorCamera->setViewportHovered(m_editorUI->isViewportHovered());

        // Render (scene + ImGui)
        m_renderer->drawFrame();
    }
    m_renderer->waitIdle();
}

void EngineApp::cleanup() {
    LOG_INFO("Shutting down engine...");

    // Auto-save the project before shutdown
    if (m_editorUI && m_editorUI->hasProject()) {
        LOG_INFO("Auto-saving project before exit...");
        m_editorUI->saveProject();
    }

    m_renderer->setImGuiBackend(nullptr);
    m_editorUI.reset();
    m_imguiBackend.reset();
    m_scriptRuntime.reset();
    m_editorCamera.reset();
    m_assetManager.reset();
    m_physicsWorld.reset();
    m_sceneManager.reset();
    m_renderer.reset();
    m_window.reset();
    LOG_INFO("Engine shut down.");
}

} // namespace Engine

