#pragma once

#include "Panels/SceneHierarchyPanel.h"
#include "Panels/PropertiesPanel.h"
#include "Panels/ConsolePanel.h"
#include "Panels/AssetBrowserPanel.h"
#include "Panels/BlueprintPanel.h"
#include "Core/Project.h"

#include <string>

namespace Engine {

class Scene;
class SceneManager;
class ScriptRuntime;
class EditorCamera;
class Renderer;
class AssetManager;

enum class GizmoMode { Translate, Rotate, Scale };

class EditorUI {
public:
    EditorUI();
    ~EditorUI() = default;

    void onUpdate(Scene* scene);

    bool hasProject() const { return m_hasProject; }
    const ProjectInfo& getProjectInfo() const { return m_projectInfo; }

    void setSceneManager(SceneManager* sm) { m_sceneManager = sm; }
    void setScriptRuntime(ScriptRuntime* sr) { m_scriptRuntime = sr; }
    void setEditorCamera(EditorCamera* cam) { m_editorCamera = cam; }
    void setRenderer(Renderer* r) { m_renderer = r; }
    void setAssetManager(AssetManager* am) { m_assetManager = am; }
    bool isViewportHovered() const { return m_viewportHovered; }

    /// Save the entire project (scene + entity files). Called on shutdown too.
    void saveProject();

private:
    // Dockspace & layout
    void beginDockspace();
    void endDockspace();
    void setupDefaultLayout(unsigned int dockspaceId);
    void drawMenuBar(Scene* scene);
    void drawViewportOverlay();
    void drawGizmos(Scene* scene);
    void drawWorldSettingsPanel(Scene* scene);

    // Play / Stop / Build
    void onPlayPressed();
    void onStopPressed();
    void onBuildProject();

    // Project dialogs
    void drawProjectLauncher();
    void drawNewProjectDialog();
    void drawOpenProjectDialog();
    void onProjectOpened();

    // Import dialogs
    void drawImportAssetModal();

    // Documentation
    void drawDocumentationWindow();

    // Viewport picking
    void handleViewportPicking(Scene* scene);

    SceneHierarchyPanel m_hierarchyPanel;
    PropertiesPanel     m_propertiesPanel;
    ConsolePanel        m_consolePanel;
    AssetBrowserPanel   m_assetBrowserPanel;
    BlueprintPanel      m_blueprintPanel;

    SceneManager*  m_sceneManager  = nullptr;
    ScriptRuntime* m_scriptRuntime = nullptr;
    EditorCamera*  m_editorCamera  = nullptr;
    Renderer*      m_renderer      = nullptr;
    AssetManager*  m_assetManager  = nullptr;

    bool        m_hasProject = false;
    bool        m_viewportHovered = false;
    bool        m_isPlaying = false;
    GizmoMode   m_gizmoMode = GizmoMode::Translate;
    ProjectInfo m_projectInfo;

    bool m_showDemoWindow        = false;
    bool m_showNewProjectDialog  = false;
    bool m_showOpenProjectDialog = false;
    bool m_layoutInitialized     = false;

    // Import asset modal state
    bool m_showImportAssetModal  = false;
    int  m_importAssetType       = 0; // 0=mesh, 1=texture, 2=shader, 3=entity
    char m_importFilePath[512]   = "";
    std::string m_importStatusMsg;

    // Documentation window
    bool m_showDocumentation = false;
    int  m_docSelectedCategory = 0;

    // New project dialog state
    char m_newProjectName[128] = "MyProject";
    char m_newProjectPath[512] = "";

    // Open project dialog state
    char m_openProjectPath[512] = "";

    // Viewport rect (for gizmo clipping and picking)
    float m_vpPosX = 0, m_vpPosY = 0, m_vpSizeX = 0, m_vpSizeY = 0;
};

} // namespace Engine

