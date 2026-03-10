#include "EditorUI.h"
#include "Scene/Scene.h"
#include "Scene/SceneManager.h"
#include "Scene/SceneSerializer.h"
#include "Scripting/ScriptRuntime.h"
#include "ECS/Components.h"
#include "Renderer/EditorCamera.h"
#include "Renderer/Renderer.h"
#include "Assets/AssetManager.h"
#include "Core/Log.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>
#include <tinyfiledialogs.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstring>
#include <filesystem>
#include <fstream>

namespace Engine {

EditorUI::EditorUI() {
    // Default project path to user home
    std::string home;
#ifdef _WIN32
    home = std::getenv("USERPROFILE") ? std::getenv("USERPROFILE") : "C:\\";
#else
    home = std::getenv("HOME") ? std::getenv("HOME") : "/tmp";
#endif
    std::string defaultPath = (std::filesystem::path(home) / "Moteur3D_Projects").string();
    strncpy(m_newProjectPath, defaultPath.c_str(), sizeof(m_newProjectPath) - 1);
}

void EditorUI::onUpdate(Scene* scene) {
    if (!m_hasProject) {
        drawProjectLauncher();
        if (m_showNewProjectDialog) drawNewProjectDialog();
        if (m_showOpenProjectDialog) drawOpenProjectDialog();
        return;
    }

    // ImGuizmo new frame
    ImGuizmo::BeginFrame();

    // Blueprint panel (if open, show it as fullscreen overlay — no gizmos/grid behind)
    if (m_blueprintPanel.isOpen()) {
        beginDockspace();
        drawMenuBar(scene);
        m_blueprintPanel.onImGui();

        // If blueprint was closed, return to normal view
        if (!m_blueprintPanel.isOpen()) {
            m_layoutInitialized = false; // Force re-dock
        }

        endDockspace();
        return;
    }

    beginDockspace();
    drawMenuBar(scene);

    // Panels
    m_hierarchyPanel.onImGui(scene);
    m_propertiesPanel.onImGui(scene, m_hierarchyPanel.getSelectedEntity());
    m_consolePanel.onImGui();
    m_assetBrowserPanel.onImGui();
    drawWorldSettingsPanel(scene);

    // Handle double-click → open blueprint
    Entity* doubleClicked = m_hierarchyPanel.consumeDoubleClicked();
    if (doubleClicked && scene) {
        std::string entitiesDir = (std::filesystem::path(m_projectInfo.path) / "Entities").string();
        m_blueprintPanel.open(doubleClicked, scene, entitiesDir);
    }

    // Viewport overlay (on the central node hole)
    drawViewportOverlay();

    // Gizmos
    drawGizmos(scene);

    // Viewport click-to-select
    handleViewportPicking(scene);

    // Gizmo mode shortcuts (W=Translate, E=Rotate, R=Scale) - only when not typing
    if (!ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_W)) m_gizmoMode = GizmoMode::Translate;
        if (ImGui::IsKeyPressed(ImGuiKey_E)) m_gizmoMode = GizmoMode::Rotate;
        if (ImGui::IsKeyPressed(ImGuiKey_R)) m_gizmoMode = GizmoMode::Scale;
    }

    if (m_showDemoWindow) {
        ImGui::ShowDemoWindow(&m_showDemoWindow);
    }

    // Import asset modal
    if (m_showImportAssetModal) {
        drawImportAssetModal();
    }

    // Documentation window
    if (m_showDocumentation) {
        drawDocumentationWindow();
    }

    // F1 shortcut to open documentation
    if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F1)) {
        m_showDocumentation = !m_showDocumentation;
    }

    endDockspace();
}

// ── Dockspace ────────────────────────────────────────────────────────────────

void EditorUI::beginDockspace() {
    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_MenuBar
                                 | ImGuiWindowFlags_NoDocking
                                 | ImGuiWindowFlags_NoTitleBar
                                 | ImGuiWindowFlags_NoCollapse
                                 | ImGuiWindowFlags_NoResize
                                 | ImGuiWindowFlags_NoMove
                                 | ImGuiWindowFlags_NoBringToFrontOnFocus
                                 | ImGuiWindowFlags_NoNavFocus
                                 | ImGuiWindowFlags_NoBackground;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    ImGui::Begin("DockSpace", nullptr, windowFlags);
    ImGui::PopStyleVar(3);

    ImGuiID dockspaceId = ImGui::GetID("MainDockSpace");

    if (!m_layoutInitialized) {
        setupDefaultLayout(dockspaceId);
        m_layoutInitialized = true;
    }

    ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
}

void EditorUI::endDockspace() {
    ImGui::End();
}

void EditorUI::setupDefaultLayout(unsigned int dockspaceId) {
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

    // Split: right panel (22%)
    ImGuiID dockRight, dockMainAndBottom;
    ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Right, 0.22f,
                                 &dockRight, &dockMainAndBottom);

    // Split right: top = hierarchy, bottom = properties
    ImGuiID dockRightTop, dockRightBottom;
    ImGui::DockBuilderSplitNode(dockRight, ImGuiDir_Up, 0.45f,
                                 &dockRightTop, &dockRightBottom);

    // Split main: bottom panel (25%)
    ImGuiID dockBottom, dockCenter;
    ImGui::DockBuilderSplitNode(dockMainAndBottom, ImGuiDir_Down, 0.25f,
                                 &dockBottom, &dockCenter);

    // Split bottom: left = console, right = asset browser
    ImGuiID dockBottomLeft, dockBottomRight;
    ImGui::DockBuilderSplitNode(dockBottom, ImGuiDir_Left, 0.50f,
                                 &dockBottomLeft, &dockBottomRight);

    // Split center: left = world settings (thin), right = viewport (central hole)
    ImGuiID dockWorldSettings, dockViewport;
    ImGui::DockBuilderSplitNode(dockCenter, ImGuiDir_Left, 0.15f,
                                 &dockWorldSettings, &dockViewport);

    // Mark viewport node as the central node (for PassthruCentralNode transparency)
    ImGuiDockNode* centralNode = ImGui::DockBuilderGetNode(dockViewport);
    if (centralNode) {
        centralNode->SetLocalFlags(centralNode->LocalFlags
            | ImGuiDockNodeFlags_CentralNode
            | ImGuiDockNodeFlags_NoTabBar
            | ImGuiDockNodeFlags_NoDockingOverMe);
    }

    // Dock windows
    ImGui::DockBuilderDockWindow("Scene Hierarchy",  dockRightTop);
    ImGui::DockBuilderDockWindow("Properties",       dockRightBottom);
    ImGui::DockBuilderDockWindow("Console",          dockBottomLeft);
    ImGui::DockBuilderDockWindow("Asset Browser",    dockBottomRight);
    ImGui::DockBuilderDockWindow("World Settings",   dockWorldSettings);

    ImGui::DockBuilderFinish(dockspaceId);
}

// ── Viewport Overlay ─────────────────────────────────────────────────────────

void EditorUI::drawViewportOverlay() {
    ImGuiID dockspaceId = ImGui::GetID("MainDockSpace");
    ImGuiDockNode* centralNode = ImGui::DockBuilderGetCentralNode(dockspaceId);

    if (centralNode) {
        ImVec2 pos = centralNode->Pos;
        ImVec2 size = centralNode->Size;

        // Store viewport rect for gizmos and picking
        m_vpPosX = pos.x;
        m_vpPosY = pos.y;
        m_vpSizeX = size.x;
        m_vpSizeY = size.y;

        // Sync viewport rect to Renderer
        // Convert from screen coordinates to window-relative coordinates
        // (Vulkan framebuffer starts at 0,0 of the window)
        if (m_renderer) {
            const ImGuiViewport* mainVP = ImGui::GetMainViewport();
            float relX = pos.x - mainVP->Pos.x;
            float relY = pos.y - mainVP->Pos.y;
            m_renderer->setViewportRect(relX, relY, size.x, size.y);
        }

        // Check if mouse is in viewport area
        ImVec2 mousePos = ImGui::GetMousePos();
        m_viewportHovered = (mousePos.x >= pos.x && mousePos.x <= pos.x + size.x &&
                             mousePos.y >= pos.y && mousePos.y <= pos.y + size.y);

        // Toolbar overlay at top of viewport
        ImGui::SetNextWindowPos(ImVec2(pos.x, pos.y));
        ImGui::SetNextWindowSize(ImVec2(size.x, 32));
        ImGui::SetNextWindowBgAlpha(1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 4));
        ImGui::Begin("##ViewportToolbar", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoDocking |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove);

        // Project name
        ImGui::TextColored(ImVec4(0.4f, 0.75f, 1.0f, 1.0f), "%s", m_projectInfo.name.c_str());
        ImGui::SameLine(0, 16);

        bool playing = m_isPlaying;

        // Play button
        if (!playing) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.50f, 0.15f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.65f, 0.20f, 1.0f));
            if (ImGui::Button("Play", ImVec2(50, 22))) {
                onPlayPressed();
            }
            ImGui::PopStyleColor(2);
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.15f, 0.15f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.70f, 0.20f, 0.20f, 1.0f));
            if (ImGui::Button("Stop", ImVec2(50, 22))) {
                onStopPressed();
            }
            ImGui::PopStyleColor(2);
        }

        ImGui::SameLine();

        // Build button
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.50f, 0.35f, 0.10f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.65f, 0.45f, 0.15f, 1.0f));
        if (ImGui::Button("Build", ImVec2(50, 22))) {
            onBuildProject();
        }
        ImGui::PopStyleColor(2);

        ImGui::SameLine(0, 12);

        // Gizmo mode buttons
        auto gizmoBtn = [&](const char* label, GizmoMode mode, const char* shortcut) {
            bool active = (m_gizmoMode == mode);
            if (active) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.30f, 0.55f, 0.80f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.35f, 0.60f, 0.85f, 1.0f));
            }
            if (ImGui::Button(label, ImVec2(22, 22))) {
                m_gizmoMode = mode;
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s (%s)", label, shortcut);
            if (active) ImGui::PopStyleColor(2);
        };
        gizmoBtn("W", GizmoMode::Translate, "W");
        ImGui::SameLine(0, 2);
        gizmoBtn("E", GizmoMode::Rotate, "E");
        ImGui::SameLine(0, 2);
        gizmoBtn("R", GizmoMode::Scale, "R");

        ImGui::SameLine(0, 12);

        // Save button
        if (ImGui::Button("Save", ImVec2(50, 22))) {
            if (m_sceneManager) {
                Scene* activeScene = m_sceneManager->getActiveScene();
                if (activeScene) {
                    std::string scenePath = (std::filesystem::path(m_projectInfo.scenesDir) /
                        (activeScene->getName() + ".scene")).string();
                    SceneSerializer::save(*activeScene, scenePath);
                    std::string entitiesDir = (std::filesystem::path(m_projectInfo.path) / "Entities").string();
                    SceneSerializer::syncEntityFiles(*activeScene, entitiesDir);
                    LOG_INFO("Scene saved: " << activeScene->getName());
                }
            }
        }

        ImGui::SameLine(size.x - 250);
        if (m_isPlaying) {
            ImGui::TextColored(ImVec4(0.3f, 1.0f, 0.3f, 0.9f), "PLAYING");
            ImGui::SameLine();
        }
        ImGui::TextColored(ImVec4(1, 1, 1, 0.5f),
                           "%.0f x %.0f | RMB+WASD", size.x, size.y - 32);

        ImGui::End();
        ImGui::PopStyleVar();
    } else {
        m_viewportHovered = false;
    }
}

// ── Gizmos ───────────────────────────────────────────────────────────────────

void EditorUI::drawGizmos(Scene* scene) {
    if (!scene || !m_editorCamera) return;
    if (m_vpSizeX <= 0 || m_vpSizeY <= 0) return;

    // ImGuizmo must use the SAME coordinate space as the Vulkan viewport.
    // Vulkan viewport = full framebuffer. ImGui works in logical window coords.
    // So ImGuizmo rect = full window (matching the full-framebuffer Vulkan viewport).
    const ImGuiViewport* mainVP = ImGui::GetMainViewport();
    float winX = mainVP->Pos.x;
    float winY = mainVP->Pos.y;
    float winW = mainVP->Size.x;
    float winH = mainVP->Size.y;

    // Same aspect ratio as the Vulkan viewport (full framebuffer)
    float aspect = winW / std::max(winH, 1.0f);
    glm::mat4 view = m_editorCamera->getViewMatrix();
    // ImGuizmo expects an OpenGL-style projection (Y-up, no flip)
    glm::mat4 proj = m_editorCamera->getProjectionMatrixNoFlip(aspect);

    // Setup ImGuizmo for the full window (coordinate space must match Vulkan)
    ImGuizmo::SetOrthographic(false);

    // Use a clipped draw list so gizmos don't draw over ImGui panels
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    drawList->PushClipRect(
        ImVec2(m_vpPosX, m_vpPosY),
        ImVec2(m_vpPosX + m_vpSizeX, m_vpPosY + m_vpSizeY),
        true);
    ImGuizmo::SetDrawlist(drawList);
    ImGuizmo::SetRect(winX, winY, winW, winH);

    // ── Draw Gizmos on selected entity ───────────────────────────────────
    bool shouldDraw = !m_isPlaying;
    Entity* selected = shouldDraw ? m_hierarchyPanel.getSelectedEntity() : nullptr;

    if (selected) {
        EntityID id = selected->getId();
        if (scene->hasComponent<TransformComponent>(id)) {
            auto& tc = scene->getComponent<TransformComponent>(id);

            // Build the model matrix from position + rotation only (no scale → no distortion)
            glm::mat4 gizmoMatrix = glm::mat4(1.0f);
            gizmoMatrix = glm::translate(gizmoMatrix, tc.position);
            gizmoMatrix = glm::rotate(gizmoMatrix, glm::radians(tc.rotation.x), glm::vec3(1, 0, 0));
            gizmoMatrix = glm::rotate(gizmoMatrix, glm::radians(tc.rotation.y), glm::vec3(0, 1, 0));
            gizmoMatrix = glm::rotate(gizmoMatrix, glm::radians(tc.rotation.z), glm::vec3(0, 0, 1));

            // For scale mode, include scale
            if (m_gizmoMode == GizmoMode::Scale) {
                gizmoMatrix = glm::scale(gizmoMatrix, tc.scale);
            }

            // Choose operation
            ImGuizmo::OPERATION op = ImGuizmo::TRANSLATE;
            switch (m_gizmoMode) {
                case GizmoMode::Translate: op = ImGuizmo::TRANSLATE; break;
                case GizmoMode::Rotate:    op = ImGuizmo::ROTATE;    break;
                case GizmoMode::Scale:     op = ImGuizmo::SCALE;     break;
            }

            // Manipulate
            glm::mat4 deltaMatrix;
            if (ImGuizmo::Manipulate(
                    glm::value_ptr(view), glm::value_ptr(proj),
                    op, ImGuizmo::WORLD,
                    glm::value_ptr(gizmoMatrix),
                    glm::value_ptr(deltaMatrix))) {

                float t[3], r[3], s[3];
                ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(gizmoMatrix), t, r, s);
                tc.position = { t[0], t[1], t[2] };
                tc.rotation = { r[0], r[1], r[2] };
                if (m_gizmoMode == GizmoMode::Scale) {
                    tc.scale = { s[0], s[1], s[2] };
                }
            }
        }
    }

    drawList->PopClipRect();
}

// ── Viewport Picking (click to select entity) ───────────────────────────────

void EditorUI::handleViewportPicking(Scene* scene) {
    if (!scene || !m_editorCamera || m_isPlaying) return;
    if (m_vpSizeX <= 0 || m_vpSizeY <= 0) return;

    // Only on left click
    if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left)) return;

    // Don't pick if the gizmo is being used or hovered
    if (ImGuizmo::IsOver() || ImGuizmo::IsUsing()) return;

    // Check mouse is actually inside the viewport area
    ImVec2 mousePos = ImGui::GetMousePos();
    if (mousePos.x < m_vpPosX || mousePos.x > m_vpPosX + m_vpSizeX ||
        mousePos.y < m_vpPosY || mousePos.y > m_vpPosY + m_vpSizeY) {
        return;  // Outside viewport
    }

    // Skip the toolbar zone at the top of the viewport (32px)
    if (mousePos.y < m_vpPosY + 34.0f) return;

    // Don't pick if any ImGui window is hovered (a panel or popup)
    if (ImGui::IsAnyItemHovered()) return;
    // Check if mouse is over any non-viewport ImGui window
    ImGuiContext& g = *GImGui;
    if (g.HoveredWindow && g.HoveredWindow->ID != 0) {
        // Allow picking only if the hovered window is the viewport toolbar
        // (which has no saved settings). Otherwise, it's an ImGui panel.
        std::string winName = g.HoveredWindow->Name ? g.HoveredWindow->Name : "";
        if (winName.find("##ViewportToolbar") == std::string::npos &&
            winName.find("DockSpace") == std::string::npos &&
            !winName.empty()) {
            return;
        }
    }


    // Convert mouse position to NDC relative to the full window
    // (matching the Vulkan viewport = full framebuffer)
    const ImGuiViewport* mainVP = ImGui::GetMainViewport();
    float winW = mainVP->Size.x;
    float winH = mainVP->Size.y;

    float ndcX = ((mousePos.x - mainVP->Pos.x) / winW) * 2.0f - 1.0f;
    float ndcY = ((mousePos.y - mainVP->Pos.y) / winH) * 2.0f - 1.0f;

    float aspect = winW / std::max(winH, 1.0f);
    glm::mat4 view = m_editorCamera->getViewMatrix();
    glm::mat4 proj = m_editorCamera->getProjectionMatrixNoFlip(aspect);
    glm::mat4 invVP = glm::inverse(proj * view);

    // Build ray in world space
    glm::vec4 nearPt = invVP * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 farPt  = invVP * glm::vec4(ndcX, ndcY,  1.0f, 1.0f);
    nearPt /= nearPt.w;
    farPt  /= farPt.w;

    glm::vec3 rayOrigin = glm::vec3(nearPt);
    glm::vec3 rayDir    = glm::normalize(glm::vec3(farPt) - rayOrigin);

    // Ray-AABB intersection test
    auto rayAABB = [](const glm::vec3& origin, const glm::vec3& dir,
                      const glm::vec3& bmin, const glm::vec3& bmax, float& tOut) -> bool {
        float tmin = -1e30f, tmax = 1e30f;
        for (int i = 0; i < 3; i++) {
            if (std::abs(dir[i]) < 1e-8f) {
                if (origin[i] < bmin[i] || origin[i] > bmax[i]) return false;
            } else {
                float t1 = (bmin[i] - origin[i]) / dir[i];
                float t2 = (bmax[i] - origin[i]) / dir[i];
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) return false;
            }
        }
        tOut = tmin;
        return tmax >= 0.0f;
    };

    // Test all entities with a mesh
    Entity* closestEntity = nullptr;
    float closestT = 1e30f;

    for (auto& entityPtr : scene->getAllEntities()) {
        EntityID id = entityPtr->getId();
        if (!scene->hasComponent<TransformComponent>(id)) continue;
        if (!scene->hasComponent<MeshComponent>(id)) continue;

        auto& meshComp = scene->getComponent<MeshComponent>(id);
        if (!meshComp.visible || meshComp.meshPath.empty()) continue;

        auto& tc = scene->getComponent<TransformComponent>(id);

        // Build model matrix
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, tc.position);
        model = glm::rotate(model, glm::radians(tc.rotation.x), glm::vec3(1,0,0));
        model = glm::rotate(model, glm::radians(tc.rotation.y), glm::vec3(0,1,0));
        model = glm::rotate(model, glm::radians(tc.rotation.z), glm::vec3(0,0,1));
        model = glm::scale(model, tc.scale);

        // Get mesh bounding box (use a default 1x1x1 if unknown)
        glm::vec3 bmin(-0.5f), bmax(0.5f);
        if (m_assetManager) {
            std::shared_ptr<MeshData> meshData;
            if (meshComp.meshPath == "__builtin_cube") meshData = m_assetManager->getCubeMesh();
            else if (meshComp.meshPath == "__builtin_sphere") meshData = m_assetManager->getSphereMesh();
            else if (meshComp.meshPath == "__builtin_plane") meshData = m_assetManager->getPlaneMesh();
            else meshData = m_assetManager->getMesh(meshComp.meshPath);

            if (meshData && meshData->loaded) {
                bmin = meshData->boundsMin;
                bmax = meshData->boundsMax;
            }
        }

        // Transform AABB to world space (approx: transform all 8 corners, find new AABB)
        glm::vec3 worldMin(1e30f), worldMax(-1e30f);
        for (int c = 0; c < 8; c++) {
            glm::vec3 corner(
                (c & 1) ? bmax.x : bmin.x,
                (c & 2) ? bmax.y : bmin.y,
                (c & 4) ? bmax.z : bmin.z
            );
            glm::vec3 worldCorner = glm::vec3(model * glm::vec4(corner, 1.0f));
            worldMin = glm::min(worldMin, worldCorner);
            worldMax = glm::max(worldMax, worldCorner);
        }

        float t;
        if (rayAABB(rayOrigin, rayDir, worldMin, worldMax, t) && t < closestT) {
            closestT = t;
            closestEntity = entityPtr.get();
        }
    }

    if (closestEntity) {
        m_hierarchyPanel.setSelectedEntity(closestEntity);
    } else {
        // Clicked in viewport but didn't hit anything → deselect
        m_hierarchyPanel.clearSelection();
    }
}

// ── Menu Bar ─────────────────────────────────────────────────────────────────

void EditorUI::drawMenuBar(Scene* scene) {
    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Project...")) {
                m_showNewProjectDialog = true;
            }
            if (ImGui::MenuItem("Open Project...")) {
                m_showOpenProjectDialog = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("New Scene")) {
                if (m_sceneManager) {
                    m_sceneManager->createScene("New Scene");
                }
            }
            if (ImGui::MenuItem("Save Scene", "Ctrl+S")) {
                if (scene && m_hasProject) {
                    std::string scenePath = (std::filesystem::path(m_projectInfo.scenesDir) /
                        (scene->getName() + ".scene")).string();
                    SceneSerializer::save(*scene, scenePath);
                    std::string entitiesDir = (std::filesystem::path(m_projectInfo.path) / "Entities").string();
                    SceneSerializer::syncEntityFiles(*scene, entitiesDir);
                }
            }
            if (ImGui::MenuItem("Load Scene")) {
                if (m_hasProject) {
                    const char* filters[] = { "*.scene" };
                    const char* result = tinyfd_openFileDialog(
                        "Open Scene", m_projectInfo.scenesDir.c_str(),
                        1, filters, "Scene Files (*.scene)", 0);
                    if (result && m_sceneManager) {
                        auto& newScene = m_sceneManager->createScene("Loaded Scene");
                        SceneSerializer::load(newScene, result);
                        m_sceneManager->setActiveScene(newScene.getName());
                    }
                }
            }
            ImGui::Separator();
            if (ImGui::BeginMenu("Import Asset...")) {
                if (ImGui::MenuItem("Mesh (.obj, .dae, .fbx, .gltf)")) {
                    m_importAssetType = 0;
                    memset(m_importFilePath, 0, sizeof(m_importFilePath));
                    m_importStatusMsg.clear();
                    m_showImportAssetModal = true;
                }
                if (ImGui::MenuItem("Texture (.png, .jpg, .bmp)")) {
                    m_importAssetType = 1;
                    memset(m_importFilePath, 0, sizeof(m_importFilePath));
                    m_importStatusMsg.clear();
                    m_showImportAssetModal = true;
                }
                if (ImGui::MenuItem("Shader (.spv, .glsl)")) {
                    m_importAssetType = 2;
                    memset(m_importFilePath, 0, sizeof(m_importFilePath));
                    m_importStatusMsg.clear();
                    m_showImportAssetModal = true;
                }
                if (ImGui::MenuItem("Entity (folder .cpp/.hpp)")) {
                    m_importAssetType = 3;
                    memset(m_importFilePath, 0, sizeof(m_importFilePath));
                    m_importStatusMsg.clear();
                    m_showImportAssetModal = true;
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Close Project")) {
                saveProject();  // Auto-save before closing
                m_hasProject = false;
                m_layoutInitialized = false;
            }
            if (ImGui::MenuItem("Exit")) {
                // GLFW handles
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z")) {}
            if (ImGui::MenuItem("Redo", "Ctrl+Y")) {}
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Layout")) {
                m_layoutInitialized = false;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("ImGui Demo", nullptr, &m_showDemoWindow);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Documentation")) {
            if (ImGui::MenuItem("Open Documentation", "F1")) {
                m_showDocumentation = true;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Help")) {
            ImGui::MenuItem("About Moteur3D");
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
}

// ── World Settings Panel ─────────────────────────────────────────────────────

void EditorUI::drawWorldSettingsPanel(Scene* scene) {
    ImGui::Begin("World Settings");

    if (!scene) {
        ImGui::TextDisabled("No active scene");
        ImGui::End();
        return;
    }

    // Scene info header
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.75f, 1.0f, 1.0f));
    ImGui::Text("Scene");
    ImGui::PopStyleColor();
    ImGui::Separator();
    ImGui::Spacing();

    // Scene name
    char nameBuf[256];
    memset(nameBuf, 0, sizeof(nameBuf));
    strncpy(nameBuf, scene->getName().c_str(), sizeof(nameBuf) - 1);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputText("##SceneName", nameBuf, sizeof(nameBuf))) {
        scene->setName(std::string(nameBuf));
    }
    ImGui::Spacing();

    // Stats
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.75f, 1.0f, 1.0f));
    ImGui::Text("Statistics");
    ImGui::PopStyleColor();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("Entities: %zu", scene->getAllEntities().size());
    ImGui::Text("Root:     %zu", scene->getRootEntities().size());
    ImGui::Spacing();

    // Render settings
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.75f, 1.0f, 1.0f));
    ImGui::Text("Render Settings");
    ImGui::PopStyleColor();
    ImGui::Separator();
    ImGui::Spacing();

    static float clearColor[4] = {0.1f, 0.1f, 0.1f, 1.0f};
    ImGui::ColorEdit4("Clear Color", clearColor);

    static bool wireframe = false;
    ImGui::Checkbox("Wireframe", &wireframe);

    static bool vsync = true;
    ImGui::Checkbox("VSync", &vsync);

    ImGui::Spacing();

    // Physics settings
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.75f, 1.0f, 1.0f));
    ImGui::Text("Physics");
    ImGui::PopStyleColor();
    ImGui::Separator();
    ImGui::Spacing();

    static float gravity[3] = {0.0f, -9.81f, 0.0f};
    ImGui::DragFloat3("Gravity", gravity, 0.1f);

    static bool physicsEnabled = true;
    ImGui::Checkbox("Physics Enabled", &physicsEnabled);

    ImGui::End();
}

// ── Project Launcher ─────────────────────────────────────────────────────────

void EditorUI::drawProjectLauncher() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);

    ImGui::Begin("##ProjectLauncher", nullptr,
                 ImGuiWindowFlags_NoDecoration |
                 ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);

    ImVec2 winSize = ImGui::GetContentRegionAvail();
    float panelWidth = 450.0f;
    float panelHeight = 380.0f;
    float x = (winSize.x - panelWidth) * 0.5f;
    float y = (winSize.y - panelHeight) * 0.35f;

    ImGui::SetCursorPos(ImVec2(x, y));
    ImGui::BeginChild("LauncherPanel", ImVec2(panelWidth, panelHeight), true,
                       ImGuiWindowFlags_NoScrollbar);

    // Title
    ImGui::Spacing();
    float titleWidth = ImGui::CalcTextSize("MOTEUR 3D").x;
    ImGui::SetCursorPosX((panelWidth - titleWidth) * 0.5f);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.30f, 0.60f, 1.00f, 1.0f));
    ImGui::Text("MOTEUR 3D");
    ImGui::PopStyleColor();

    float subtitleWidth = ImGui::CalcTextSize("Game Engine").x;
    ImGui::SetCursorPosX((panelWidth - subtitleWidth) * 0.5f);
    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Game Engine");

    ImGui::Spacing();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Spacing();

    float btnWidth = panelWidth - 40.0f;
    float btnX = 20.0f;

    // New Project button
    ImGui::SetCursorPosX(btnX);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.42f, 0.73f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.12f, 0.35f, 0.65f, 1.0f));
    if (ImGui::Button("New Project", ImVec2(btnWidth, 40))) {
        m_showNewProjectDialog = true;
    }
    ImGui::PopStyleColor(3);

    ImGui::Spacing();
    ImGui::Spacing();

    // Open Project button
    ImGui::SetCursorPosX(btnX);
    if (ImGui::Button("Open Project", ImVec2(btnWidth, 40))) {
        m_showOpenProjectDialog = true;
    }

    ImGui::Spacing();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Recent projects placeholder
    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Recent Projects");
    ImGui::Spacing();
    ImGui::TextDisabled("  No recent projects");

    ImGui::EndChild();

    ImGui::End();
    ImGui::PopStyleVar(2);
}

void EditorUI::drawNewProjectDialog() {
    ImGui::SetNextWindowSize(ImVec2(500, 260), ImGuiCond_FirstUseEver);

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImVec2 center = ImVec2(viewport->GetCenter().x - 250, viewport->GetCenter().y - 130);
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing);

    if (ImGui::Begin("New Project", &m_showNewProjectDialog,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking)) {

        ImGui::Spacing();
        ImGui::Text("Project Name");
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##ProjName", m_newProjectName, sizeof(m_newProjectName));

        ImGui::Spacing();
        ImGui::Text("Location");
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 80);
        ImGui::InputText("##ProjPath", m_newProjectPath, sizeof(m_newProjectPath));
        ImGui::SameLine();
        if (ImGui::Button("Browse##NewProj", ImVec2(70, 0))) {
            const char* result = tinyfd_selectFolderDialog("Select Project Location", m_newProjectPath);
            if (result) {
                strncpy(m_newProjectPath, result, sizeof(m_newProjectPath) - 1);
            }
        }

        ImGui::Spacing();

        // Preview path
        std::string fullPath = (std::filesystem::path(m_newProjectPath) / m_newProjectName).string();
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Will create: %s", fullPath.c_str());

        ImGui::Spacing();
        ImGui::Spacing();

        float bw = 120.0f;
        ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - bw * 2 - 10) * 0.5f);

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.42f, 0.73f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
        if (ImGui::Button("Create", ImVec2(bw, 35))) {
            if (strlen(m_newProjectName) > 0 && strlen(m_newProjectPath) > 0) {
                if (Project::create(m_newProjectName, m_newProjectPath, m_projectInfo)) {
                    m_hasProject = true;
                    m_showNewProjectDialog = false;
                    onProjectOpened();
                }
            }
        }
        ImGui::PopStyleColor(2);

        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(bw, 35))) {
            m_showNewProjectDialog = false;
        }
    }
    ImGui::End();
}

void EditorUI::drawOpenProjectDialog() {
    ImGui::SetNextWindowSize(ImVec2(500, 180), ImGuiCond_FirstUseEver);

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImVec2 center = ImVec2(viewport->GetCenter().x - 250, viewport->GetCenter().y - 90);
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing);

    if (ImGui::Begin("Open Project", &m_showOpenProjectDialog,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking)) {

        ImGui::Spacing();
        ImGui::Text("Project Folder (must contain project.m3d)");
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 80);
        ImGui::InputText("##OpenPath", m_openProjectPath, sizeof(m_openProjectPath));
        ImGui::SameLine();
        if (ImGui::Button("Browse##Open", ImVec2(70, 0))) {
            const char* result = tinyfd_selectFolderDialog("Select Project Folder", m_openProjectPath);
            if (result) {
                strncpy(m_openProjectPath, result, sizeof(m_openProjectPath) - 1);
            }
        }

        ImGui::Spacing();

        // Show validity hint
        bool valid = Project::isValidProject(m_openProjectPath);
        if (strlen(m_openProjectPath) > 0) {
            if (valid) {
                ImGui::TextColored(ImVec4(0.3f, 0.8f, 0.3f, 1.0f), "Valid Moteur3D project found");
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "No project.m3d found at this path");
            }
        }

        ImGui::Spacing();
        ImGui::Spacing();

        float bw = 120.0f;
        ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - bw * 2 - 10) * 0.5f);

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.42f, 0.73f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
        if (ImGui::Button("Open", ImVec2(bw, 35))) {
            if (valid) {
                if (Project::open(m_openProjectPath, m_projectInfo)) {
                    m_hasProject = true;
                    m_showOpenProjectDialog = false;
                    onProjectOpened();
                }
            }
        }
        ImGui::PopStyleColor(2);

        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(bw, 35))) {
            m_showOpenProjectDialog = false;
        }
    }
    ImGui::End();
}

void EditorUI::onPlayPressed() {
    if (!m_scriptRuntime || !m_sceneManager || !m_hasProject) {
        LOG_ERROR("Play: missing runtime/sceneManager/project");
        return;
    }
    Scene* scene = m_sceneManager->getActiveScene();
    if (!scene) {
        LOG_ERROR("Play: no active scene");
        return;
    }

    LOG_INFO("=== PLAY: Starting... ===");

    // Save scene before playing
    std::string scenePath = (std::filesystem::path(m_projectInfo.scenesDir) /
        (scene->getName() + ".scene")).string();
    SceneSerializer::save(*scene, scenePath);

    // Also sync entity files (creates script files for entities with ScriptComponent)
    std::string entitiesDir = (std::filesystem::path(m_projectInfo.path) / "Entities").string();
    SceneSerializer::syncEntityFiles(*scene, entitiesDir);

    // Log which entities have scripts
    int scriptCount = 0;
    for (auto& e : scene->getAllEntities()) {
        if (scene->hasComponent<ScriptComponent>(e->getId())) {
            auto& sc = scene->getComponent<ScriptComponent>(e->getId());
            LOG_INFO("  Entity '" << e->getName() << "' has script: className='" << sc.className << "'");
            scriptCount++;
        }
    }
    if (scriptCount == 0) {
        LOG_WARN("Play: No entities have a Script component. Add one via Properties > Add Component > Script");
        m_isPlaying = true;
        m_scriptRuntime->setPlaying(true);
        LOG_INFO("=== PLAY MODE STARTED (no scripts) ===");
        return;
    }

    // Compile scripts
    std::string buildDir = (std::filesystem::path(m_projectInfo.path) / "Build").string();
    bool compiled = m_scriptRuntime->compileScripts(m_projectInfo.scriptsDir, buildDir);

    if (!compiled) {
        LOG_ERROR("Play: Script compilation failed! Check errors above.");
        LOG_ERROR("Last error: " << m_scriptRuntime->getLastError());
    } else {
        // Load the compiled library
#ifdef __APPLE__
        std::string libExt = ".dylib";
#elif _WIN32
        std::string libExt = ".dll";
#else
        std::string libExt = ".so";
#endif
        std::string libPath = (std::filesystem::path(buildDir) / ("GameScripts" + libExt)).string();
        LOG_INFO("Play: Loading library: " << libPath);
        if (!m_scriptRuntime->loadLibrary(libPath)) {
            LOG_ERROR("Play: Failed to load script library!");
            LOG_ERROR("Last error: " << m_scriptRuntime->getLastError());
        } else {
            LOG_INFO("Play: Library loaded, creating instances...");
            m_scriptRuntime->createInstances(*scene);
        }
    }

    m_isPlaying = true;
    m_scriptRuntime->setPlaying(true);
    LOG_INFO("=== PLAY MODE STARTED ===");
}

void EditorUI::onStopPressed() {
    if (!m_scriptRuntime) return;

    m_scriptRuntime->destroyAll();
    m_scriptRuntime->unloadLibrary();
    m_scriptRuntime->setPlaying(false);
    m_isPlaying = false;

    // Reload scene from disk to restore original state
    if (m_sceneManager && m_hasProject) {
        namespace fs = std::filesystem;
        fs::path scenesDir(m_projectInfo.scenesDir);
        if (fs::exists(scenesDir)) {
            for (auto& entry : fs::directory_iterator(scenesDir)) {
                if (entry.path().extension() == ".scene") {
                    std::string sceneName = entry.path().stem().string();
                    auto& scene = m_sceneManager->createScene(sceneName);
                    SceneSerializer::load(scene, entry.path().string());
                    m_sceneManager->setActiveScene(sceneName);
                    break;
                }
            }
        }
    }

    LOG_INFO("=== PLAY MODE STOPPED ===");
}

void EditorUI::onBuildProject() {
    if (!m_hasProject) return;
    namespace fs = std::filesystem;

    fs::path buildDir = fs::path(m_projectInfo.path) / "Export";
    fs::create_directories(buildDir);

    // Generate a standalone CMakeLists.txt
    std::string cmakeContent = R"(cmake_minimum_required(VERSION 3.20)
project()" + m_projectInfo.name + R"( LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)

# Collect all script source files
file(GLOB_RECURSE SCRIPT_SOURCES "${CMAKE_SOURCE_DIR}/../Scripts/*.cpp")
file(GLOB_RECURSE SCRIPT_HEADERS "${CMAKE_SOURCE_DIR}/../Scripts/*.h")

# Main entry point
add_executable(${PROJECT_NAME}
    main.cpp
    ${SCRIPT_SOURCES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/../Scripts
)

# TODO: Link with Engine runtime library for standalone builds
message(STATUS "Build your game with: cmake --build .")
message(STATUS "Scripts: ${SCRIPT_SOURCES}")
)";

    // Write CMakeLists.txt
    std::ofstream cmakeFile(buildDir / "CMakeLists.txt");
    cmakeFile << cmakeContent;
    cmakeFile.close();

    // Generate main.cpp for standalone
    std::string mainContent = R"(// Auto-generated standalone entry point for )" + m_projectInfo.name + R"(
#include <iostream>

// TODO: Include Engine runtime headers
// TODO: Load scene file, create window, run game loop

int main() {
    std::cout << ")" + m_projectInfo.name + R"( - Built with Moteur3D" << std::endl;
    std::cout << "Standalone runtime not yet implemented." << std::endl;
    std::cout << "Use the editor Play mode to test your game." << std::endl;
    return 0;
}
)";

    std::ofstream mainFile(buildDir / "main.cpp");
    mainFile << mainContent;
    mainFile.close();

    LOG_INFO("Export files generated in: " << buildDir.string());
    LOG_INFO("Standalone build is a work in progress. Use Play mode to test.");
}

void EditorUI::onProjectOpened() {
    m_layoutInitialized = false;
    m_assetBrowserPanel.setRootPath(m_projectInfo.path);

    // Set entities directory for file generation
    std::string entitiesDir = (std::filesystem::path(m_projectInfo.path) / "Entities").string();
    m_hierarchyPanel.setEntitiesDir(entitiesDir);

    // Wire import callback from AssetBrowserPanel
    m_assetBrowserPanel.setImportCallback([this](int type) {
        m_importAssetType = type;
        memset(m_importFilePath, 0, sizeof(m_importFilePath));
        m_importStatusMsg.clear();
        m_showImportAssetModal = true;
    });

    // Wire AssetManager to PropertiesPanel for mesh listing
    m_propertiesPanel.setAssetManager(m_assetManager);

    // Add project assets to AssetManager search paths
    if (m_assetManager) {
        m_assetManager->addSearchPath(m_projectInfo.assetsDir);
        m_assetManager->addSearchPath(m_projectInfo.meshesDir);
        m_assetManager->addSearchPath(m_projectInfo.texturesDir);
        m_assetManager->addSearchPath(m_projectInfo.shadersDir);
        m_assetManager->addSearchPath(m_projectInfo.materialsDir);
    }

    if (m_sceneManager) {
        namespace fs = std::filesystem;

        // Try to find and load an existing scene file
        bool loadedExisting = false;
        fs::path scenesDir(m_projectInfo.scenesDir);
        if (fs::exists(scenesDir) && fs::is_directory(scenesDir)) {
            for (auto& entry : fs::directory_iterator(scenesDir)) {
                if (entry.path().extension() == ".scene") {
                    std::string sceneName = entry.path().stem().string();
                    auto& scene = m_sceneManager->createScene(sceneName);
                    if (SceneSerializer::load(scene, entry.path().string())) {
                        m_sceneManager->setActiveScene(sceneName);
                        loadedExisting = true;
                        LOG_INFO("Loaded existing scene: " << sceneName);
                    }
                    break;  // Load the first scene found
                }
            }
        }

        // No existing scene found → create a new default scene
        if (!loadedExisting) {
            auto& scene = m_sceneManager->createScene("Default Scene");

            auto& root = scene.createEntity("Root");

            auto& camera = scene.createChildEntity(root, "Main Camera");
            scene.addComponent<CameraComponent>(camera.getId(), CameraComponent{60.0f, 0.1f, 1000.0f, true});
            auto& camTransform = scene.getComponent<TransformComponent>(camera.getId());
            camTransform.position = {0.0f, 2.0f, -5.0f};

            auto& light = scene.createChildEntity(root, "Directional Light");
            scene.addComponent<LightComponent>(light.getId(),
                LightComponent{LightType::Directional, {1.0f, 0.95f, 0.8f}, 1.0f});
            auto& lightTransform = scene.getComponent<TransformComponent>(light.getId());
            lightTransform.rotation = {-45.0f, 30.0f, 0.0f};

            // Ground floor (large flat cube, like Unreal's default floor)
            auto& ground = scene.createEntity("Ground");
            scene.addComponent<MeshComponent>(ground.getId(), MeshComponent{"__builtin_cube", true});
            auto& groundT = scene.getComponent<TransformComponent>(ground.getId());
            groundT.scale = {100.0f, 0.2f, 100.0f};
            groundT.position = {0.0f, -0.1f, 0.0f}; // Top face at Y=0

            // A cube (with script)
            auto& cube = scene.createEntity("Cube");
            scene.addComponent<MeshComponent>(cube.getId(), MeshComponent{"__builtin_cube", true});
            { ScriptComponent sc; sc.className = "Cube"; scene.addComponent<ScriptComponent>(cube.getId(), sc); }
            auto& cubeT = scene.getComponent<TransformComponent>(cube.getId());
            cubeT.position = {0.0f, 0.5f, 0.0f};

            // A sphere (with script)
            auto& sphere = scene.createEntity("Sphere");
            scene.addComponent<MeshComponent>(sphere.getId(), MeshComponent{"__builtin_sphere", true});
            { ScriptComponent sc; sc.className = "Sphere"; scene.addComponent<ScriptComponent>(sphere.getId(), sc); }
            auto& sphereT = scene.getComponent<TransformComponent>(sphere.getId());
            sphereT.position = {3.0f, 0.5f, 0.0f};

            m_sceneManager->setActiveScene("Default Scene");

            // Auto-save initial scene and sync entity files
            std::string scenePath = (std::filesystem::path(m_projectInfo.scenesDir) /
                "Default Scene.scene").string();
            SceneSerializer::save(scene, scenePath);
            SceneSerializer::syncEntityFiles(scene, entitiesDir);
        }
    }

    LOG_INFO("Project ready: " << m_projectInfo.name);
}

// ── Save Project (auto-save on shutdown) ─────────────────────────────────────

void EditorUI::saveProject() {
    if (!m_hasProject || !m_sceneManager) return;

    Scene* scene = m_sceneManager->getActiveScene();
    if (!scene) return;

    namespace fs = std::filesystem;

    // Save scene file
    std::string scenePath = (fs::path(m_projectInfo.scenesDir) /
        (scene->getName() + ".scene")).string();
    SceneSerializer::save(*scene, scenePath);

    // Sync entity script files
    std::string entitiesDir = (fs::path(m_projectInfo.path) / "Entities").string();
    SceneSerializer::syncEntityFiles(*scene, entitiesDir);

    LOG_INFO("Project auto-saved: " << m_projectInfo.name);
}

// ── Import Asset Modal ───────────────────────────────────────────────────────

void EditorUI::drawImportAssetModal() {
    const char* titles[] = {
        "Import Mesh", "Import Texture", "Import Shader", "Import Entity"
    };
    const char* title = (m_importAssetType >= 0 && m_importAssetType < 4)
        ? titles[m_importAssetType] : "Import";

    ImGui::SetNextWindowSize(ImVec2(550, 280), ImGuiCond_FirstUseEver);
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->GetCenter().x - 275, vp->GetCenter().y - 140),
                            ImGuiCond_Appearing);

    if (ImGui::Begin(title, &m_showImportAssetModal,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking)) {

        ImGui::Spacing();

        // Description
        switch (m_importAssetType) {
            case 0:
                ImGui::TextWrapped("Import a 3D mesh file. Supported: .obj, .dae, .fbx, .gltf, .glb");
                ImGui::TextWrapped("The mesh, its textures (from the same folder) and a .mat material file will be created automatically.");
                ImGui::TextWrapped("Mesh -> Assets/Meshes/  |  Textures -> Assets/Textures/  |  Material -> Assets/Materials/");
                break;
            case 1:
                ImGui::TextWrapped("Import a texture file. Supported: .png, .jpg, .jpeg, .bmp, .tga");
                ImGui::TextWrapped("The file will be copied to: Assets/Textures/");
                break;
            case 2:
                ImGui::TextWrapped("Import a shader file. Supported: .spv, .glsl, .vert, .frag");
                ImGui::TextWrapped("The file will be copied to: Assets/Shaders/");
                break;
            case 3:
                ImGui::TextWrapped("Import an entity from another project.");
                ImGui::TextWrapped("Select a folder containing a .cpp and .hpp file pair.");
                ImGui::TextWrapped("The entity will be copied to the Entities/ directory.");
                break;
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // File/Folder path
        const char* pathLabel = (m_importAssetType == 3) ? "Entity Folder" : "File Path";
        ImGui::Text("%s", pathLabel);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 80);
        ImGui::InputText("##ImportPath", m_importFilePath, sizeof(m_importFilePath));
        ImGui::SameLine();

        if (ImGui::Button("Browse", ImVec2(70, 0))) {
            if (m_importAssetType == 3) {
                // Browse for folder (entity import)
                const char* result = tinyfd_selectFolderDialog("Select Entity Folder",
                    m_projectInfo.path.c_str());
                if (result) {
                    strncpy(m_importFilePath, result, sizeof(m_importFilePath) - 1);
                }
            } else {
                // Browse for file
                const char* filters_mesh[]    = { "*.obj", "*.fbx", "*.dae", "*.gltf", "*.glb" };
                const char* filters_tex[]     = { "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.tga" };
                const char* filters_shader[]  = { "*.spv", "*.glsl", "*.vert", "*.frag" };
                const char** filters = nullptr;
                int filterCount = 0;
                const char* desc = nullptr;

                switch (m_importAssetType) {
                    case 0: filters = filters_mesh;   filterCount = 5; desc = "Mesh Files"; break;
                    case 1: filters = filters_tex;    filterCount = 5; desc = "Texture Files"; break;
                    case 2: filters = filters_shader; filterCount = 4; desc = "Shader Files"; break;
                }

                const char* result = tinyfd_openFileDialog("Select File",
                    m_projectInfo.assetsDir.c_str(), filterCount, filters, desc, 0);
                if (result) {
                    strncpy(m_importFilePath, result, sizeof(m_importFilePath) - 1);
                }
            }
        }

        // Status message
        if (!m_importStatusMsg.empty()) {
            bool isError = m_importStatusMsg.find("Error") != std::string::npos ||
                           m_importStatusMsg.find("error") != std::string::npos ||
                           m_importStatusMsg.find("Invalid") != std::string::npos;
            ImVec4 color = isError ? ImVec4(1.0f, 0.4f, 0.4f, 1.0f)
                                   : ImVec4(0.3f, 0.8f, 0.3f, 1.0f);
            ImGui::TextColored(color, "%s", m_importStatusMsg.c_str());
        }

        ImGui::Spacing();
        ImGui::Spacing();

        // Buttons
        float bw = 120.0f;
        ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - bw * 2 - 10) * 0.5f);

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.42f, 0.73f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
        if (ImGui::Button("Import", ImVec2(bw, 35))) {
            namespace fs = std::filesystem;
            std::string srcPath(m_importFilePath);

            if (srcPath.empty()) {
                m_importStatusMsg = "Error: No path specified.";
            } else if (!fs::exists(srcPath)) {
                m_importStatusMsg = "Error: Path does not exist.";
            } else {
                bool success = false;

                if (m_importAssetType == 3) {
                    // ── Import Entity (folder with .cpp/.hpp) ────────────────
                    fs::path srcDir(srcPath);
                    if (!fs::is_directory(srcDir)) {
                        m_importStatusMsg = "Error: Not a directory.";
                    } else {
                        // Validate: must have at least one .cpp and one .hpp
                        bool hasCpp = false, hasHpp = false;
                        for (auto& f : fs::directory_iterator(srcDir)) {
                            std::string ext = f.path().extension().string();
                            if (ext == ".cpp") hasCpp = true;
                            if (ext == ".hpp" || ext == ".h") hasHpp = true;
                        }

                        if (!hasCpp || !hasHpp) {
                            m_importStatusMsg = "Invalid entity folder: needs at least one .cpp and one .hpp file.";
                        } else {
                            // Copy the entire folder into Entities/
                            std::string entitiesDir = (fs::path(m_projectInfo.path) / "Entities").string();
                            fs::create_directories(entitiesDir);
                            std::string folderName = srcDir.filename().string();
                            fs::path destDir = fs::path(entitiesDir) / folderName;

                            if (fs::exists(destDir)) {
                                m_importStatusMsg = "Error: Entity '" + folderName + "' already exists.";
                            } else {
                                fs::copy(srcDir, destDir, fs::copy_options::recursive);
                                m_importStatusMsg = "Entity '" + folderName + "' imported successfully!";
                                LOG_INFO("Entity imported: " << destDir.string());
                                success = true;
                            }
                        }
                    }
                } else {
                    // ── Import asset file (mesh/texture/shader) ──────────────
                    fs::path srcFile(srcPath);
                    if (!fs::is_regular_file(srcFile)) {
                        m_importStatusMsg = "Error: Not a regular file.";
                    } else if (m_importAssetType == 0 && m_assetManager) {
                        // ── Mesh import (with textures + material) ───────────
                        auto importRes = m_assetManager->importMeshToProject(
                            srcPath,
                            m_projectInfo.meshesDir,
                            m_projectInfo.texturesDir,
                            m_projectInfo.materialsDir);
                        if (importRes.success) {
                            std::string msg = "Imported mesh: " + fs::path(srcPath).filename().string();
                            if (!importRes.texturePaths.empty()) {
                                msg += " (" + std::to_string(importRes.texturePaths.size()) + " textures)";
                            }
                            if (!importRes.materialPath.empty()) {
                                msg += " + material created";
                            }
                            m_importStatusMsg = msg;
                            success = true;
                        } else {
                            m_importStatusMsg = "Error: " + importRes.error;
                        }
                    } else {
                        // Determine destination directory
                        std::string destDirStr;
                        switch (m_importAssetType) {
                            case 0: destDirStr = m_projectInfo.meshesDir;   break;
                            case 1: destDirStr = m_projectInfo.texturesDir; break;
                            case 2: destDirStr = m_projectInfo.shadersDir;  break;
                        }
                        fs::create_directories(destDirStr);

                        fs::path destFile = fs::path(destDirStr) / srcFile.filename();
                        if (fs::exists(destFile)) {
                            m_importStatusMsg = "Error: File '" + srcFile.filename().string() + "' already exists in project.";
                        } else {
                            fs::copy_file(srcFile, destFile);
                            std::string relPath = fs::relative(destFile, m_projectInfo.path).string();
                            m_importStatusMsg = "Imported: " + relPath;
                            LOG_INFO("Asset imported: " << destFile.string());

                            // Pre-load into AssetManager cache
                            if (m_assetManager) {
                                switch (m_importAssetType) {
                                    case 0: m_assetManager->loadMesh(destFile.string());    break;
                                    case 1: m_assetManager->loadTexture(destFile.string()); break;
                                    case 2: m_assetManager->loadShader(destFile.string());  break;
                                }
                            }

                            success = true;
                        }
                    }
                }

                if (success) {
                    // Keep the modal open to show success, user clicks Cancel/close to dismiss
                }
            }
        }
        ImGui::PopStyleColor(2);

        ImGui::SameLine();
        if (ImGui::Button("Close", ImVec2(bw, 35))) {
            m_showImportAssetModal = false;
            m_importStatusMsg.clear();
        }
    }
    ImGui::End();
}

// ── Documentation Window ─────────────────────────────────────────────────────

void EditorUI::drawDocumentationWindow() {
    ImGui::SetNextWindowSize(ImVec2(900, 650), ImGuiCond_FirstUseEver);
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->GetCenter().x - 450, vp->GetCenter().y - 325),
                            ImGuiCond_Appearing);

    if (!ImGui::Begin("Documentation - Moteur3D", &m_showDocumentation,
                      ImGuiWindowFlags_NoDocking)) {
        ImGui::End();
        return;
    }

    // ── Layout : sidebar left + content right ────────────────────────────
    float sidebarW = 200.0f;

    // Sidebar
    ImGui::BeginChild("DocSidebar", ImVec2(sidebarW, 0), true);

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.30f, 0.60f, 1.00f, 1.0f));
    ImGui::Text("MOTEUR 3D");
    ImGui::PopStyleColor();
    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Documentation v1.0");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    struct DocCategory {
        const char* name;
        const char* icon;
    };

    DocCategory categories[] = {
        { "Vue d'ensemble",         "[~]" },   // 0
        { "Demarrage rapide",       "[>]" },   // 1
        { "Interface editeur",      "[#]" },   // 2
        { "Gestion de projet",      "[P]" },   // 3
        { "Scenes & Entites",       "[E]" },   // 4
        { "Composants (ECS)",       "[C]" },   // 5
        { "Scripting",              "[S]" },   // 6
        { "Assets & Import",        "[A]" },   // 7
        { "Renderer Vulkan",        "[V]" },   // 8
        { "Physique",               "[F]" },   // 9
        { "Camera editeur",         "[K]" },   // 10
        { "Raccourcis clavier",     "[R]" },   // 11
        { "Architecture moteur",    "[M]" },   // 12
        { "Build & Export",         "[B]" },   // 13
        { "FAQ & Troubleshooting",  "[?]" },   // 14
    };
    int catCount = sizeof(categories) / sizeof(categories[0]);

    for (int i = 0; i < catCount; i++) {
        bool selected = (m_docSelectedCategory == i);
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.45f, 0.75f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.50f, 0.80f, 1.0f));
        }
        std::string label = std::string(categories[i].icon) + " " + categories[i].name;
        if (ImGui::Button(label.c_str(), ImVec2(sidebarW - 16, 24))) {
            m_docSelectedCategory = i;
        }
        if (selected) ImGui::PopStyleColor(2);
    }

    ImGui::EndChild();

    ImGui::SameLine();

    // ── Content area ─────────────────────────────────────────────────────
    ImGui::BeginChild("DocContent", ImVec2(0, 0), true);

    auto heading = [](const char* text) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.30f, 0.65f, 1.00f, 1.0f));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
        ImGui::Separator();
        ImGui::Spacing();
    };

    auto subheading = [](const char* text) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.50f, 0.80f, 0.50f, 1.0f));
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
        ImGui::Spacing();
    };

    auto bullet = [](const char* text) {
        ImGui::TextWrapped("  - %s", text);
    };

    auto codeBlock = [](const char* code) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.12f, 0.15f, 1.0f));
        ImGui::BeginChild(ImGui::GetID(code), ImVec2(0, 0), false,
                          ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.90f, 0.70f, 1.0f));
        ImGui::TextWrapped("%s", code);
        ImGui::PopStyleColor();
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::Spacing();
    };
    (void)codeBlock; // suppress unused warning when not all pages use it

    switch (m_docSelectedCategory) {

    // =====================================================================
    case 0: // Vue d'ensemble
    // =====================================================================
        heading("VUE D'ENSEMBLE");
        ImGui::TextWrapped(
            "Moteur3D est un moteur de jeu C++20 modulaire et cross-platform "
            "construit autour de Vulkan. Il fournit un editeur complet integre "
            "avec un systeme Entity-Component-System (ECS), du scripting, "
            "la gestion des assets, la physique et un renderer 3D.");
        ImGui::Spacing();

        subheading("Stack technique");
        bullet("Langage : C++20");
        bullet("Build : CMake");
        bullet("API graphique : Vulkan (MoltenVK sur macOS)");
        bullet("Fenetre & Input : GLFW");
        bullet("Mathematiques : GLM");
        bullet("Textures : stb_image");
        bullet("UI editeur : Dear ImGui + ImGuizmo");
        bullet("Dialogues fichiers : tinyfiledialogs");
        ImGui::Spacing();

        subheading("Plateformes supportees");
        bullet("macOS (via MoltenVK)");
        bullet("Windows (Vulkan natif)");
        bullet("Linux (Vulkan natif)");
        ImGui::Spacing();

        subheading("Fonctionnalites principales");
        bullet("Editeur complet avec docking (style Unreal Engine)");
        bullet("Systeme ECS (Entity-Component-System)");
        bullet("Renderer 3D Vulkan avec meshes, lumieres");
        bullet("Scripting en C++ avec hot-reload (Play/Stop)");
        bullet("Import d'assets (meshes OBJ, textures, shaders)");
        bullet("Gestion de projet complete (creation, sauvegarde, chargement)");
        bullet("Gizmos 3D (translation, rotation, scale)");
        bullet("Camera editeur libre (RMB + WASD)");
        bullet("Grille de reference au sol");
        bullet("Sauvegarde automatique a la fermeture");
        break;

    // =====================================================================
    case 1: // Demarrage rapide
    // =====================================================================
        heading("DEMARRAGE RAPIDE");

        subheading("1. Lancer le moteur");
        ImGui::TextWrapped(
            "Au lancement, le Project Launcher s'affiche. "
            "Vous pouvez creer un nouveau projet ou en ouvrir un existant.");
        ImGui::Spacing();

        subheading("2. Creer un projet");
        bullet("Cliquez sur 'New Project'");
        bullet("Entrez un nom de projet (ex: MonJeu)");
        bullet("Choisissez un emplacement (Browse)");
        bullet("Cliquez sur 'Create'");
        ImGui::Spacing();
        ImGui::TextWrapped(
            "Le moteur creera l'arborescence suivante dans le dossier choisi :");
        ImGui::TextWrapped(
            "  MonJeu/\n"
            "    project.m3d        (fichier projet)\n"
            "    Scenes/            (fichiers .scene)\n"
            "    Scripts/           (ScriptBase.h, scripts gameplay)\n"
            "    Entities/          (dossiers entites avec .cpp/.hpp)\n"
            "    Assets/\n"
            "      Meshes/          (fichiers 3D importes)\n"
            "      Textures/        (images importees)\n"
            "      Shaders/         (shaders SPIR-V)");
        ImGui::Spacing();

        subheading("3. Ouvrir un projet existant");
        bullet("Cliquez sur 'Open Project'");
        bullet("Naviguez jusqu'au dossier contenant project.m3d");
        bullet("Cliquez sur 'Open'");
        ImGui::Spacing();

        subheading("4. Premiers pas dans l'editeur");
        bullet("Clic droit dans Scene Hierarchy > Create 3D Object > Cube");
        bullet("Selectionnez le cube, modifiez sa position dans Properties");
        bullet("Utilisez les gizmos (W/E/R) pour deplacer/tourner/scaler");
        bullet("Appuyez sur Play pour tester le scripting");
        break;

    // =====================================================================
    case 2: // Interface editeur
    // =====================================================================
        heading("INTERFACE EDITEUR");
        ImGui::TextWrapped(
            "L'editeur utilise un systeme de docking (fenetres reorganisables). "
            "Voici les panneaux principaux :");
        ImGui::Spacing();

        subheading("Barre de menu (en haut)");
        bullet("File : Projet, scenes, import, sauvegarde");
        bullet("Edit : Undo/Redo, reset layout");
        bullet("View : Outils de debug (ImGui Demo)");
        bullet("Documentation : Cette fenetre (F1)");
        bullet("Help : A propos du moteur");
        ImGui::Spacing();

        subheading("Viewport (centre)");
        ImGui::TextWrapped(
            "Zone de rendu 3D. Affiche la scene en temps reel avec "
            "la grille de reference, les meshes et les gizmos de l'entite selectionnee.");
        ImGui::Spacing();

        subheading("Barre d'outils viewport (haut du viewport)");
        bullet("Nom du projet");
        bullet("Play / Stop : lancer/arreter le mode jeu");
        bullet("Build : exporter le projet");
        bullet("W / E / R : mode gizmo (Translate, Rotate, Scale)");
        bullet("Save : sauvegarder la scene");
        ImGui::Spacing();

        subheading("Scene Hierarchy (droite, haut)");
        ImGui::TextWrapped(
            "Liste toutes les entites de la scene en arborescence. "
            "Clic gauche pour selectionner, double-clic pour ouvrir le Blueprint. "
            "Clic droit pour creer/supprimer des entites.");
        ImGui::Spacing();

        subheading("Properties (droite, bas)");
        ImGui::TextWrapped(
            "Affiche et permet de modifier les composants de l'entite selectionnee : "
            "Transform, Mesh, Camera, Light, Script, Physics...");
        ImGui::Spacing();

        subheading("Console (bas, gauche)");
        ImGui::TextWrapped(
            "Affiche les logs du moteur : INFO, DEBUG, WARN, ERROR. "
            "Utilise les filtres pour masquer certains niveaux.");
        ImGui::Spacing();

        subheading("Asset Browser (bas, droite)");
        ImGui::TextWrapped(
            "Explorateur de fichiers du projet. Permet de naviguer, "
            "importer des assets (bouton + Add) et gerer les fichiers.");
        ImGui::Spacing();

        subheading("World Settings (gauche)");
        ImGui::TextWrapped(
            "Parametres globaux : nom de scene, statistiques, couleur de fond, "
            "wireframe, VSync, gravite, physique.");
        break;

    // =====================================================================
    case 3: // Gestion de projet
    // =====================================================================
        heading("GESTION DE PROJET");

        subheading("Creer un projet");
        ImGui::TextWrapped(
            "File > New Project. Choisissez un nom et un emplacement. "
            "Le moteur cree automatiquement toute la structure de dossiers et "
            "un fichier project.m3d. Une scene par defaut est creee avec "
            "un sol, un cube, une sphere, une camera et une lumiere.");
        ImGui::Spacing();

        subheading("Ouvrir un projet");
        ImGui::TextWrapped(
            "File > Open Project. Selectionnez le dossier contenant project.m3d. "
            "Le moteur charge la scene sauvegardee et restaure toutes les entites.");
        ImGui::Spacing();

        subheading("Sauvegarder");
        bullet("Manuel : bouton Save dans la toolbar ou File > Save Scene (Ctrl+S)");
        bullet("Automatique : a la fermeture du moteur ou du projet");
        ImGui::TextWrapped(
            "La sauvegarde ecrit le fichier .scene et synchronise tous les fichiers "
            "d'entites (.cpp/.hpp) dans le dossier Entities/.");
        ImGui::Spacing();

        subheading("Fichier project.m3d");
        ImGui::TextWrapped(
            "Fichier texte simple contenant le nom du projet et sa version. "
            "Il sert a identifier un dossier comme projet Moteur3D valide.");
        ImGui::Spacing();

        subheading("Fermer un projet");
        ImGui::TextWrapped(
            "File > Close Project. Le projet est sauvegarde automatiquement "
            "avant de retourner au launcher.");
        break;

    // =====================================================================
    case 4: // Scenes & Entites
    // =====================================================================
        heading("SCENES & ENTITES");

        subheading("Scenes");
        ImGui::TextWrapped(
            "Une scene contient un ensemble d'entites. Chaque projet peut avoir "
            "plusieurs fichiers .scene dans le dossier Scenes/. "
            "Au chargement, la premiere scene trouvee est chargee.");
        ImGui::Spacing();

        subheading("Entites");
        ImGui::TextWrapped(
            "Une entite est un objet dans la scene. Chaque entite a automatiquement "
            "un TransformComponent (position, rotation, scale). "
            "On peut y ajouter des composants : Mesh, Camera, Light, Script, Physics.");
        ImGui::Spacing();

        subheading("Hierarchie (parent/enfant)");
        ImGui::TextWrapped(
            "Les entites peuvent etre organisees en hierarchie. "
            "Clic droit sur une entite > 'Add Child Entity' pour creer un enfant. "
            "L'arbre est affiche dans la Scene Hierarchy.");
        ImGui::Spacing();

        subheading("Creer une entite");
        bullet("Bouton '+ Entity' dans Scene Hierarchy");
        bullet("Clic droit > Create Empty Entity");
        bullet("Clic droit > Create 3D Object (Cube, Sphere, Plane)");
        bullet("Clic droit > Create Camera / Create Light");
        ImGui::Spacing();

        subheading("Supprimer une entite");
        ImGui::TextWrapped(
            "Clic droit sur l'entite dans la hierarchie > Delete Entity.");
        ImGui::Spacing();

        subheading("Blueprint (vue entite)");
        ImGui::TextWrapped(
            "Double-cliquez sur une entite dans la hierarchie pour ouvrir "
            "sa vue Blueprint. Cette vue affiche le mesh de l'entite, "
            "un editeur de code integre pour son script, et ses proprietes. "
            "Utilisez le bouton 'Back to Scene' pour revenir au viewport global.");
        break;

    // =====================================================================
    case 5: // Composants (ECS)
    // =====================================================================
        heading("COMPOSANTS (ECS)");
        ImGui::TextWrapped(
            "Le moteur utilise un systeme Entity-Component-System (ECS). "
            "Chaque entite est un conteneur de composants. "
            "Les composants stockent les donnees, les systemes traitent la logique.");
        ImGui::Spacing();

        subheading("TransformComponent");
        bullet("position (vec3) : position dans l'espace 3D");
        bullet("rotation (vec3) : rotation en degres Euler (X, Y, Z)");
        bullet("scale (vec3) : echelle (1,1,1 par defaut)");
        ImGui::TextWrapped("  Toute entite a automatiquement un TransformComponent.");
        ImGui::Spacing();

        subheading("MeshComponent");
        bullet("meshPath : chemin du mesh ou primitive builtin");
        bullet("visible : afficher ou masquer le mesh");
        ImGui::TextWrapped("  Meshes builtin : __builtin_cube, __builtin_sphere, __builtin_plane");
        ImGui::TextWrapped("  Meshes externes : chemin vers un fichier .obj/.dae importe");
        ImGui::Spacing();

        subheading("MaterialComponent");
        bullet("albedoColor (vec3) : couleur de base / diffuse du materiau");
        bullet("opacity : transparence (0 = transparent, 1 = opaque)");
        bullet("roughness : rugosite de la surface (0 = miroir, 1 = mat)");
        bullet("metallic : metallicite (0 = dielectrique, 1 = metal)");
        bullet("emissiveColor (vec3) : couleur d'emission lumineuse");
        bullet("emissiveStrength : intensite d'emission");
        bullet("albedoTexture : chemin vers la texture diffuse");
        bullet("normalTexture : chemin vers la normal map");
        ImGui::TextWrapped(
            "  Les materiaux sont automatiquement crees lors de l'import d'un mesh "
            "avec ses textures. Un fichier .mat est genere dans Assets/Materials/.");
        ImGui::Spacing();

        subheading("CameraComponent");
        bullet("fov : champ de vision (degres)");
        bullet("nearClip / farClip : plans de coupure");
        bullet("primary : si c'est la camera active");
        ImGui::Spacing();

        subheading("LightComponent");
        bullet("type : Directional, Point, Spot");
        bullet("color : couleur RGB");
        bullet("intensity : intensite lumineuse");
        bullet("range : portee (Point/Spot)");
        bullet("spotAngle : angle du cone (Spot)");
        ImGui::Spacing();

        subheading("ScriptComponent");
        bullet("className : nom de la classe C++ du script");
        bullet("headerPath / sourcePath : chemins vers les fichiers");
        bullet("generated : si les fichiers ont ete generes automatiquement");
        ImGui::Spacing();

        subheading("PhysicsComponent (RigidBody / Collider)");
        bullet("RigidBodyComponent : mass, velocity, forces, useGravity");
        bullet("ColliderComponent : type (Box, Sphere, Capsule), dimensions");
        ImGui::Spacing();

        subheading("TagComponent");
        bullet("tag : etiquette textuelle pour identifier l'entite");
        break;

    // =====================================================================
    case 6: // Scripting
    // =====================================================================
        heading("SCRIPTING");

        subheading("Principe");
        ImGui::TextWrapped(
            "Le scripting permet de definir le comportement des entites en C++. "
            "Chaque entite avec un ScriptComponent a un fichier .cpp et .hpp "
            "genere automatiquement dans Entities/<NomEntite>/.");
        ImGui::Spacing();

        subheading("Structure d'un script");
        ImGui::TextWrapped(
            "Chaque script herite de Game::ScriptBase et implemente :");
        bullet("onCreate()  : appele au debut du mode Play");
        bullet("onUpdate(float dt) : appele chaque frame pendant le Play");
        bullet("onDestroy() : appele a l'arret du mode Play");
        ImGui::Spacing();

        ImGui::TextWrapped("Exemple de script :");
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.90f, 0.70f, 1.0f));
        ImGui::TextWrapped(
            "#include \"ScriptBase.h\"\n\n"
            "class MyCube : public Game::ScriptBase {\n"
            "public:\n"
            "    void onCreate() override {\n"
            "        // Initialisation\n"
            "    }\n"
            "    void onUpdate(float dt) override {\n"
            "        transform.rotation.y += 45.0f * dt;\n"
            "    }\n"
            "};");
        ImGui::PopStyleColor();
        ImGui::Spacing();

        subheading("Cycle de vie du scripting");
        bullet("1. Creez une entite (un ScriptComponent est ajoute automatiquement)");
        bullet("2. Les fichiers .cpp/.hpp sont generes dans Entities/<Nom>/");
        bullet("3. Modifiez le .cpp (via le Blueprint ou un editeur externe)");
        bullet("4. Appuyez sur Play : les scripts sont compiles en .dylib/.dll/.so");
        bullet("5. La librairie est chargee, les instances sont creees");
        bullet("6. onUpdate() est appele chaque frame");
        bullet("7. Appuyez sur Stop : les instances sont detruites, la scene est rechargee");
        ImGui::Spacing();

        subheading("Variables accessibles dans le script");
        bullet("transform.position (Vec3) : position de l'entite");
        bullet("transform.rotation (Vec3) : rotation en degres");
        bullet("transform.scale (Vec3) : echelle");
        ImGui::Spacing();

        subheading("Editeur de code integre (Blueprint)");
        ImGui::TextWrapped(
            "Double-cliquez sur une entite pour ouvrir sa vue Blueprint. "
            "L'editeur de code integre permet de modifier le .cpp directement "
            "dans le moteur. Utilisez Ctrl+S / Cmd+S pour sauvegarder.");
        break;

    // =====================================================================
    case 7: // Assets & Import
    // =====================================================================
        heading("ASSETS & IMPORT");

        subheading("Types d'assets supportes");
        bullet("Meshes : .obj (natif), .dae (Collada), .fbx (ASCII basique), .gltf/.glb (a venir)");
        bullet("Textures : .png, .jpg, .jpeg, .bmp, .tga");
        bullet("Shaders : .spv (SPIR-V), .glsl, .vert, .frag");
        bullet("Materiaux : .mat (format Moteur3D), .mtl (OBJ companion)");
        ImGui::Spacing();

        subheading("Importer un mesh (avec textures et materiau)");
        ImGui::TextWrapped(
            "Lors de l'import d'un mesh, le moteur effectue automatiquement :");
        bullet("1. Copie du fichier mesh dans Assets/Meshes/");
        bullet("2. Copie du .mtl associe (pour les .obj)");
        bullet("3. Detection et copie des textures du meme dossier dans Assets/Textures/");
        bullet("4. Creation automatique d'un fichier .mat dans Assets/Materials/");
        bullet("5. Association des textures par convention de nommage :");
        ImGui::TextWrapped(
            "    - *_normal / *_nrm -> Normal map\n"
            "    - *_rough -> Roughness map\n"
            "    - *_metal -> Metallic map\n"
            "    - *_ao / *_occlusion -> Ambient Occlusion\n"
            "    - *_emissive / *_emit -> Emissive map");
        ImGui::Spacing();

        subheading("Importer un asset simple");
        ImGui::TextWrapped("Deux methodes :");
        bullet("Asset Browser > bouton '+ Add' > choisir le type");
        bullet("File > Import Asset... > choisir le type");
        ImGui::TextWrapped(
            "Une fenetre d'import s'ouvre. Cliquez 'Browse' pour selectionner "
            "le fichier, puis 'Import'. Le fichier est copie dans le dossier "
            "correspondant du projet et charge dans l'AssetManager.");
        ImGui::Spacing();

        subheading("Materiaux (.mat)");
        ImGui::TextWrapped(
            "Un fichier .mat stocke les proprietes PBR d'un materiau : "
            "couleur albedo, opacite, rugosite, metallicite, emission, "
            "et les chemins vers les textures. Les materiaux sont crees "
            "automatiquement lors de l'import ou manuellement via "
            "le composant Material dans les Properties.");
        ImGui::Spacing();

        subheading("Importer une entite");
        ImGui::TextWrapped(
            "Pour importer une entite depuis un autre projet :");
        bullet("+ Add > Import Entity (folder with .cpp/.hpp)");
        bullet("Selectionnez un dossier contenant au moins un .cpp et un .hpp");
        bullet("Le dossier est copie dans Entities/ du projet courant");
        ImGui::Spacing();

        subheading("AssetManager (cache interne)");
        ImGui::TextWrapped(
            "L'AssetManager gere un cache pour eviter le double chargement. "
            "Fonctions principales :");
        bullet("loadMesh(path) : charge un mesh (OBJ/DAE) et le met en cache");
        bullet("loadTexture(path) : charge une texture via stb_image");
        bullet("loadShader(path) : charge un shader SPIR-V");
        bullet("loadMaterial(path) : charge un materiau .mat");
        bullet("importMeshToProject() : import complet (mesh + textures + materiau)");
        bullet("getCubeMesh() / getSphereMesh() / getPlaneMesh() : primitives builtin");
        ImGui::Spacing();

        subheading("Primitives integrees");
        bullet("__builtin_cube : cube 1x1x1 avec normales et UVs");
        bullet("__builtin_sphere : sphere subdivisee (32 segments, 16 rings)");
        bullet("__builtin_plane : plan 1x1 au sol");
        bullet("__builtin_grid : grille de reference au sol (50x50)");
        ImGui::Spacing();

        subheading("Asset Browser");
        ImGui::TextWrapped(
            "L'Asset Browser affiche le contenu du dossier projet. "
            "Icones par type : [D] dossier, [M] mesh, [T] texture, "
            "[S] shader, [Mt] materiau, [C] code, [Sc] scene. "
            "Double-cliquez pour entrer dans un dossier. "
            "Clic droit pour supprimer un fichier/dossier.");
        break;

    // =====================================================================
    case 8: // Renderer Vulkan
    // =====================================================================
        heading("RENDERER VULKAN");

        subheading("Architecture du renderer");
        ImGui::TextWrapped(
            "Le renderer est base sur Vulkan et gere :");
        bullet("VulkanContext : instance, device, queues, validation layers");
        bullet("Swapchain : images de presentation, format, extent");
        bullet("Pipeline : shaders, push constants, etats graphiques");
        bullet("CommandBuffer : enregistrement des commandes de rendu");
        bullet("MeshBuffer : vertex/index buffers GPU");
        bullet("Depth buffer : test de profondeur");
        ImGui::Spacing();

        subheading("Pipeline de rendu");
        bullet("1. Acquire image de la swapchain");
        bullet("2. Begin render pass");
        bullet("3. Bind pipeline graphique");
        bullet("4. Set viewport & scissor dynamiques");
        bullet("5. Dessiner la grille");
        bullet("6. Pour chaque entite avec MeshComponent :");
        bullet("   - Calculer la matrice model (T * R * S)");
        bullet("   - Calculer MVP = proj * view * model");
        bullet("   - Push constants (MVP + model)");
        bullet("   - Bind vertex/index buffer, draw");
        bullet("7. Dessiner ImGui");
        bullet("8. End render pass, submit, present");
        ImGui::Spacing();

        subheading("Shaders");
        ImGui::TextWrapped(
            "Les shaders sont ecrits en GLSL et compiles en SPIR-V via glslc. "
            "Shaders principaux :");
        bullet("mesh.vert : vertex shader avec push constant MVP");
        bullet("mesh.frag : fragment shader avec eclairage basique");
        bullet("triangle.vert / triangle.frag : shaders de debug");
        ImGui::Spacing();

        subheading("Push Constants");
        ImGui::TextWrapped(
            "Le renderer utilise des push constants pour passer les matrices :");
        bullet("mat4 mvp : matrice Model-View-Projection");
        bullet("mat4 model : matrice model (pour les normales)");
        break;

    // =====================================================================
    case 9: // Physique
    // =====================================================================
        heading("PHYSIQUE");

        subheading("PhysicsWorld");
        ImGui::TextWrapped(
            "Le monde physique gere la gravite et les simulations. "
            "La gravite par defaut est (0, -9.81, 0). "
            "Modifiable dans World Settings.");
        ImGui::Spacing();

        subheading("RigidBodyComponent");
        bullet("mass : masse du corps (0 = statique)");
        bullet("velocity : vitesse lineaire");
        bullet("angularVelocity : vitesse angulaire");
        bullet("useGravity : activer/desactiver la gravite");
        bullet("isKinematic : corps cinematique (non affecte par les forces)");
        ImGui::Spacing();

        subheading("ColliderComponent");
        bullet("type : Box, Sphere, Capsule");
        bullet("size : dimensions du collider (Box)");
        bullet("radius : rayon (Sphere, Capsule)");
        bullet("height : hauteur (Capsule)");
        ImGui::Spacing();

        subheading("Ajouter la physique a une entite");
        bullet("Selectionnez l'entite");
        bullet("Properties > Add Component > RigidBody et/ou Collider");
        bullet("Configurez la masse, la gravite, le type de collider");
        ImGui::Spacing();

        ImGui::TextWrapped(
            "Note : la simulation physique est active pendant le mode Play. "
            "En mode editeur, la physique est desactivee.");
        break;

    // =====================================================================
    case 10: // Camera editeur
    // =====================================================================
        heading("CAMERA EDITEUR");

        subheading("Navigation");
        ImGui::TextWrapped("La camera editeur fonctionne en mode FPS :");
        bullet("Maintenir clic droit (RMB) : activer le mode camera");
        bullet("W / A / S / D : deplacement avant/gauche/arriere/droite");
        bullet("Space / E : monter");
        bullet("Shift / Q : descendre");
        bullet("Molette : ajuster la vitesse de deplacement");
        ImGui::Spacing();

        subheading("Parametres");
        bullet("FOV : 60 degres (par defaut)");
        bullet("Near clip : 0.1");
        bullet("Far clip : 1000.0");
        bullet("Vitesse : ajustable a la molette (0.5 - 100.0)");
        bullet("Sensibilite souris : 0.1");
        ImGui::Spacing();

        subheading("Position initiale");
        ImGui::TextWrapped(
            "La camera demarre a (0, 2, 5) orientee vers l'origine, "
            "avec un pitch de -15 degres.");
        break;

    // =====================================================================
    case 11: // Raccourcis clavier
    // =====================================================================
        heading("RACCOURCIS CLAVIER");

        subheading("Navigation viewport");
        bullet("RMB + WASD : deplacer la camera");
        bullet("RMB + souris : regarder autour");
        bullet("Molette : vitesse de la camera");
        ImGui::Spacing();

        subheading("Gizmos");
        bullet("W : mode Translation");
        bullet("E : mode Rotation");
        bullet("R : mode Scale");
        ImGui::Spacing();

        subheading("Editeur");
        bullet("Ctrl+S / Cmd+S : sauvegarder la scene");
        bullet("F1 : ouvrir/fermer la documentation");
        ImGui::Spacing();

        subheading("Blueprint / Editeur de code");
        bullet("Ctrl+S / Cmd+S : sauvegarder le script");
        ImGui::Spacing();

        subheading("Menu");
        bullet("File > New Project : nouveau projet");
        bullet("File > Open Project : ouvrir un projet");
        bullet("File > Save Scene : sauvegarder");
        bullet("File > Import Asset : importer un asset");
        break;

    // =====================================================================
    case 12: // Architecture moteur
    // =====================================================================
        heading("ARCHITECTURE MOTEUR");

        subheading("Structure des modules");
        ImGui::TextWrapped(
            "Engine/\n"
            "  Core/        - Boucle principale, initialisation, projet\n"
            "  Renderer/    - Vulkan, swapchain, pipeline, camera\n"
            "  Window/      - Fenetre GLFW, gestion resize\n"
            "  Input/       - Clavier, souris, scroll\n"
            "  ECS/         - Entity, Component, systeme de registres\n"
            "  Scene/       - Scene, SceneManager, SceneSerializer\n"
            "  Assets/      - AssetManager, types d'assets\n"
            "  Physics/     - PhysicsWorld, composants physiques\n"
            "  Scripting/   - ScriptGenerator, ScriptRuntime\n"
            "  Editor/      - EditorUI, ImGuiBackend, panels");
        ImGui::Spacing();

        subheading("Boucle principale");
        ImGui::TextWrapped(
            "while (running && !shouldClose) {\n"
            "    PollEvents();\n"
            "    Input::update();\n"
            "    EditorCamera::update(dt);\n"
            "    ScriptRuntime::updateAll(dt);  // si Play\n"
            "    ImGui::newFrame();\n"
            "    EditorUI::onUpdate();\n"
            "    Renderer::drawFrame();\n"
            "}");
        ImGui::Spacing();

        subheading("ECS - Entity Component System");
        ImGui::TextWrapped(
            "Le systeme ECS separe les donnees (Components) de la logique (Systems). "
            "Chaque Entity a un ID unique et peut posseder n'importe quelle "
            "combinaison de composants. Le ComponentRegistry utilise des "
            "unordered_map pour stocker les composants par EntityID.");
        ImGui::Spacing();

        subheading("SceneSerializer");
        ImGui::TextWrapped(
            "Le serializer sauvegarde/charge les scenes en format texte (.scene). "
            "Chaque entite et ses composants sont serialises ligne par ligne. "
            "La fonction syncEntityFiles() genere les fichiers .cpp/.hpp pour "
            "chaque entite possedant un ScriptComponent.");
        break;

    // =====================================================================
    case 13: // Build & Export
    // =====================================================================
        heading("BUILD & EXPORT");

        subheading("Mode Play (test rapide)");
        ImGui::TextWrapped(
            "Le bouton Play dans la toolbar compile les scripts en librairie "
            "dynamique (.dylib sur macOS, .dll sur Windows, .so sur Linux), "
            "la charge et execute les scripts. Stop arrete tout et restaure "
            "l'etat de la scene d'avant le Play.");
        ImGui::Spacing();

        subheading("Compilation des scripts");
        ImGui::TextWrapped(
            "Les scripts sont compiles via le compilateur systeme :");
        bullet("macOS : clang++ avec -dynamiclib");
        bullet("Windows : cl.exe ou g++ avec -shared");
        bullet("Linux : g++ avec -shared");
        ImGui::Spacing();

        subheading("Export standalone (en cours)");
        ImGui::TextWrapped(
            "Le bouton Build genere un dossier Export/ dans le projet "
            "avec un CMakeLists.txt et un main.cpp de base. "
            "L'export standalone complet est en cours de developpement.");
        ImGui::Spacing();

        subheading("Compilation du moteur");
        ImGui::TextWrapped(
            "Le moteur se compile via CMake :");
        ImGui::TextWrapped(
            "  mkdir build && cd build\n"
            "  cmake .. -DCMAKE_BUILD_TYPE=Debug\n"
            "  cmake --build . -j 12");
        ImGui::TextWrapped(
            "Prerequis : Vulkan SDK, compilateur C++20, CMake >= 3.20.");
        break;

    // =====================================================================
    case 14: // FAQ & Troubleshooting
    // =====================================================================
        heading("FAQ & TROUBLESHOOTING");

        subheading("Le viewport est tout gris, rien ne s'affiche ?");
        ImGui::TextWrapped(
            "Verifiez qu'une entite possede un MeshComponent visible. "
            "Ajoutez un mesh via Properties > Add Component > Mesh, "
            "puis choisissez un mesh builtin (Cube, Sphere, Plane) ou "
            "importez un fichier .obj.");
        ImGui::Spacing();

        subheading("Les gizmos ne bougent pas / bougent mal ?");
        ImGui::TextWrapped(
            "Selectionnez une entite dans la Scene Hierarchy. "
            "Assurez-vous de ne pas etre en mode Play. "
            "Utilisez W (translate), E (rotate), R (scale).");
        ImGui::Spacing();

        subheading("Le mode Play ne fonctionne pas ?");
        ImGui::TextWrapped(
            "Verifiez que :");
        bullet("Au moins une entite a un ScriptComponent");
        bullet("Le fichier .cpp du script existe et compile sans erreur");
        bullet("Le compilateur (clang++/g++) est installe et dans le PATH");
        ImGui::TextWrapped(
            "Consultez la Console pour les erreurs de compilation.");
        ImGui::Spacing();

        subheading("Erreur : __next_prime overflow ?");
        ImGui::TextWrapped(
            "Ce crash peut survenir si trop d'entites sont creees "
            "sans etre supprimees. Limitez le nombre d'entites ou "
            "verifiez les boucles infinies dans vos scripts.");
        ImGui::Spacing();

        subheading("Vulkan validation warnings (semaphore reuse) ?");
        ImGui::TextWrapped(
            "Ces warnings sont lies a la reutilisation de semaphores "
            "lors de la presentation. Ils n'affectent pas le fonctionnement "
            "mais indiquent un point d'optimisation a traiter. "
            "Solution : utiliser un semaphore par image de la swapchain.");
        ImGui::Spacing();

        subheading("Le projet ne se charge pas ?");
        ImGui::TextWrapped(
            "Verifiez que le dossier selectionne contient bien un fichier "
            "project.m3d. Si le fichier est corrompu, recreez un projet "
            "et copiez vos fichiers de scene et d'entites.");
        ImGui::Spacing();

        subheading("Comment importer un mesh FBX ?");
        ImGui::TextWrapped(
            "Le format FBX ASCII basique est partiellement supporte. "
            "Pour de meilleurs resultats, convertissez en .obj ou .dae "
            "(Collada) via Blender. Le format .dae est supporte nativement.");
        ImGui::Spacing();

        subheading("Ma texture ne s'affiche pas ?");
        ImGui::TextWrapped(
            "Les textures sont chargees dans l'AssetManager et associees "
            "aux materiaux (.mat). Actuellement, la couleur albedo du materiau "
            "est appliquee en teinture sur les vertices. Le binding complet "
            "des textures via descriptors Vulkan est en cours d'integration. "
            "Ajoutez un MaterialComponent a votre entite pour definir la couleur.");
        ImGui::Spacing();

        subheading("Comment creer un materiau ?");
        ImGui::TextWrapped(
            "Methode 1 : Importez un mesh avec + Add > Import Mesh. "
            "Un fichier .mat est automatiquement cree dans Assets/Materials/. "
            "Methode 2 : Ajoutez un MaterialComponent a une entite via "
            "Properties > Add Component > Material, puis editez les proprietes.");
        break;

    default:
        ImGui::TextWrapped("Selectionnez une categorie dans le menu de gauche.");
        break;
    }

    ImGui::EndChild();
    ImGui::End();
}

} // namespace Engine

