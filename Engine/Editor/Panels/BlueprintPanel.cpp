#include "BlueprintPanel.h"
#include "Scene/Scene.h"
#include "ECS/Components.h"
#include "Core/Log.h"

#include <imgui.h>
#include <ImGuizmo.h>
#include <fstream>
#include <sstream>
#include <filesystem>

namespace Engine {

void BlueprintPanel::open(Entity* entity, Scene* scene, const std::string& entitiesDir) {
    if (!entity || !scene) return;

    m_entity = entity;
    m_scene = scene;
    m_entitiesDir = entitiesDir;
    m_isOpen = true;
    m_dirty = false;

    // Find script info
    EntityID id = entity->getId();
    if (scene->hasComponent<ScriptComponent>(id)) {
        auto& sc = scene->getComponent<ScriptComponent>(id);
        m_className = sc.className;
        m_scriptPath = sc.sourcePath;
        m_headerPath = sc.headerPath;
    } else {
        m_className = entity->getName();
        m_scriptPath.clear();
        m_headerPath.clear();
    }

    // If no explicit path, try to find it in Entities/
    if (m_scriptPath.empty() && !m_className.empty() && !m_entitiesDir.empty()) {
        namespace fs = std::filesystem;
        fs::path cppPath = fs::path(m_entitiesDir) / m_className / (m_className + ".cpp");
        if (fs::exists(cppPath)) {
            m_scriptPath = cppPath.string();
            m_headerPath = (fs::path(m_entitiesDir) / m_className / (m_className + ".hpp")).string();
        }
    }

    loadScript();
    LOG_INFO("Blueprint opened: " << entity->getName() << " (" << m_className << ")");
}

void BlueprintPanel::close() {
    if (m_dirty) {
        saveScript();
    }
    m_isOpen = false;
    m_entity = nullptr;
    m_scene = nullptr;
    m_scriptPath.clear();
    m_textBuffer.clear();
}

void BlueprintPanel::loadScript() {
    m_textBuffer.resize(TEXT_BUFFER_SIZE, '\0');

    if (m_scriptPath.empty()) {
        std::string placeholder = "// No script file found for this entity.\n"
                                  "// Create the entity in a project to generate script files.\n";
        strncpy(m_textBuffer.data(), placeholder.c_str(), TEXT_BUFFER_SIZE - 1);
        return;
    }

    std::ifstream ifs(m_scriptPath);
    if (!ifs.is_open()) {
        std::string msg = "// Could not open: " + m_scriptPath + "\n";
        strncpy(m_textBuffer.data(), msg.c_str(), TEXT_BUFFER_SIZE - 1);
        return;
    }

    std::ostringstream oss;
    oss << ifs.rdbuf();
    std::string content = oss.str();

    memset(m_textBuffer.data(), 0, TEXT_BUFFER_SIZE);
    strncpy(m_textBuffer.data(), content.c_str(), TEXT_BUFFER_SIZE - 1);
}

void BlueprintPanel::saveScript() {
    if (m_scriptPath.empty()) return;

    std::ofstream ofs(m_scriptPath);
    if (!ofs.is_open()) {
        LOG_ERROR("Failed to save script: " << m_scriptPath);
        return;
    }
    ofs << m_textBuffer.data();
    ofs.close();
    m_dirty = false;
    LOG_INFO("Script saved: " << m_scriptPath);
}

void BlueprintPanel::onImGui() {
    if (!m_isOpen) return;

    // Ctrl+S / Cmd+S shortcut for save
    if (m_dirty) {
        bool ctrlOrCmd = ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeySuper; // Cmd on mac
        if (ctrlOrCmd && ImGui::IsKeyPressed(ImGuiKey_S)) {
            saveScript();
        }
    }

    std::string title = "Blueprint: " + (m_entity ? m_entity->getName() : "Unknown") + "###Blueprint";

    // Cover the entire workspace with an opaque window
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowBgAlpha(1.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.12f, 0.12f, 0.14f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.10f, 0.12f, 1.0f));
    if (ImGui::Begin(title.c_str(), &m_isOpen,
            ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize)) {

        // Menu bar
        if (ImGui::BeginMenuBar()) {
            if (ImGui::MenuItem("Save Script", "Ctrl+S")) {
                saveScript();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Back to Scene")) {
                close();
                ImGui::EndMenuBar();
                ImGui::End();
                ImGui::PopStyleColor(2); // WindowBg + ChildBg
                return;
            }
            ImGui::EndMenuBar();
        }

        // Top bar
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.42f, 0.73f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
        if (ImGui::Button("< Back to Scene", ImVec2(150, 28))) {
            close();
            ImGui::PopStyleColor(2); // Button colors
            ImGui::End();
            ImGui::PopStyleColor(2); // WindowBg + ChildBg
            return;
        }
        ImGui::PopStyleColor(2);

        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.4f, 0.75f, 1.0f, 1.0f), "Entity: %s",
                           m_entity ? m_entity->getName().c_str() : "?");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "Class: %s", m_className.c_str());

        if (m_dirty) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "(unsaved)");
        }

        ImGui::Separator();

        // ── Two-column layout: left = entity info, right = script editor ─
        float availWidth = ImGui::GetContentRegionAvail().x;
        float leftWidth = availWidth * 0.30f;

        // LEFT COLUMN — Entity properties & components
        ImGui::BeginChild("##BlueprintLeft", ImVec2(leftWidth, 0), true);
        {
            // Entity details header
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.75f, 1.0f, 1.0f));
            ImGui::Text("ENTITY DETAILS");
            ImGui::PopStyleColor();
            ImGui::Separator();

            if (m_entity && m_scene) {
                EntityID eid = m_entity->getId();

                // Transform
                if (m_scene->hasComponent<TransformComponent>(eid)) {
                    auto& t = m_scene->getComponent<TransformComponent>(eid);
                    ImGui::Text("Transform");
                    ImGui::Indent(8);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat3("Position", &t.position.x, 0.1f);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat3("Rotation", &t.rotation.x, 1.0f);
                    ImGui::SetNextItemWidth(-1);
                    ImGui::DragFloat3("Scale", &t.scale.x, 0.1f);
                    ImGui::Unindent(8);
                    ImGui::Spacing();
                }

                // Mesh info
                if (m_scene->hasComponent<MeshComponent>(eid)) {
                    auto& mc = m_scene->getComponent<MeshComponent>(eid);
                    ImGui::Separator();
                    ImGui::Text("Mesh");
                    ImGui::Indent(8);
                    ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "%s", mc.meshPath.c_str());
                    ImGui::Checkbox("Visible", &mc.visible);
                    ImGui::Unindent(8);
                    ImGui::Spacing();
                }

                // Camera info
                if (m_scene->hasComponent<CameraComponent>(eid)) {
                    auto& cam = m_scene->getComponent<CameraComponent>(eid);
                    ImGui::Separator();
                    ImGui::Text("Camera");
                    ImGui::Indent(8);
                    ImGui::DragFloat("FOV", &cam.fov, 1.0f, 10.0f, 170.0f);
                    ImGui::DragFloat("Near", &cam.nearClip, 0.01f, 0.001f, 10.0f);
                    ImGui::DragFloat("Far", &cam.farClip, 10.0f, 10.0f, 100000.0f);
                    ImGui::Unindent(8);
                    ImGui::Spacing();
                }

                // Light info
                if (m_scene->hasComponent<LightComponent>(eid)) {
                    auto& li = m_scene->getComponent<LightComponent>(eid);
                    ImGui::Separator();
                    ImGui::Text("Light");
                    ImGui::Indent(8);
                    ImGui::ColorEdit3("Color", &li.color.x);
                    ImGui::DragFloat("Intensity", &li.intensity, 0.05f, 0.0f, 100.0f);
                    ImGui::Unindent(8);
                    ImGui::Spacing();
                }

                // Script info
                ImGui::Separator();
                ImGui::Text("Script");
                ImGui::Indent(8);
                ImGui::TextColored(ImVec4(0.3f, 0.8f, 0.3f, 1.0f), "%s", m_className.c_str());
                if (!m_scriptPath.empty()) {
                    namespace fs = std::filesystem;
                    ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%s",
                                       fs::path(m_scriptPath).filename().string().c_str());
                }
                ImGui::Unindent(8);
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // RIGHT COLUMN — Script editor
        ImGui::BeginChild("##BlueprintRight", ImVec2(0, 0), true);
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.75f, 1.0f, 1.0f));
            ImGui::Text("SCRIPT EDITOR");
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (!m_scriptPath.empty()) {
                namespace fs = std::filesystem;
                ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "- %s",
                                   fs::path(m_scriptPath).filename().string().c_str());
            }
            ImGui::Separator();

            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.06f, 0.06f, 0.08f, 1.0f));

            ImVec2 editorSize = ImGui::GetContentRegionAvail();
            editorSize.y = std::max(editorSize.y, 200.0f);

            if (!m_textBuffer.empty()) {
                if (ImGui::InputTextMultiline("##ScriptEditor",
                        m_textBuffer.data(), TEXT_BUFFER_SIZE,
                        editorSize,
                        ImGuiInputTextFlags_AllowTabInput)) {
                    m_dirty = true;
                }
            }

            ImGui::PopStyleColor();
        }
        ImGui::EndChild();
    }

    // Handle window close (X button)
    if (!m_isOpen) {
        close();
    }

    ImGui::End();
    ImGui::PopStyleColor(2); // WindowBg + ChildBg
}

} // namespace Engine

