#include "SceneHierarchyPanel.h"
#include "Scene/Scene.h"
#include "Scene/SceneSerializer.h"
#include "ECS/Components.h"
#include "Core/Log.h"

#include <imgui.h>
#include <string>
#include <cctype>
#include <filesystem>

namespace Engine {

// Same sanitization as SceneSerializer
static std::string sanitizeClassName(const std::string& name) {
    std::string result;
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') result += c;
        else if (c == ' ') result += '_';
    }
    if (!result.empty() && std::isdigit(static_cast<unsigned char>(result[0]))) result = "_" + result;
    if (result.empty()) result = "Entity";
    return result;
}

// Helper: create an entity with automatic ScriptComponent + file generation
static Entity& createScriptedEntity(Scene* scene, const std::string& name,
                                     const std::string& entitiesDir) {
    auto& entity = scene->createEntity(name);

    // Auto-add ScriptComponent
    ScriptComponent sc;
    sc.className = sanitizeClassName(name);
    sc.generated = true;
    scene->addComponent<ScriptComponent>(entity.getId(), sc);

    // Generate files immediately
    if (!entitiesDir.empty()) {
        SceneSerializer::syncEntityFiles(*scene, entitiesDir);
        // Update paths in the component
        auto& scRef = scene->getComponent<ScriptComponent>(entity.getId());
        namespace fs = std::filesystem;
        fs::path entityDir = fs::path(entitiesDir) / scRef.className;
        scRef.headerPath = (entityDir / (scRef.className + ".hpp")).string();
        scRef.sourcePath = (entityDir / (scRef.className + ".cpp")).string();
    }

    return entity;
}

const char* SceneHierarchyPanel::getEntityIcon(Scene* scene, EntityID id) {
    if (scene->hasComponent<CameraComponent>(id))  return "[Cam]";
    if (scene->hasComponent<LightComponent>(id))   return "[Lit]";
    if (scene->hasComponent<MeshComponent>(id))    return "[Msh]";
    if (scene->hasComponent<ScriptComponent>(id))  return "[Scr]";
    return "[Ent]";
}

void SceneHierarchyPanel::onImGui(Scene* scene) {
    ImGui::Begin("Scene Hierarchy");

    if (!scene) {
        ImGui::TextDisabled("No active scene");
        ImGui::End();
        return;
    }

    // Scene name header
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.75f, 1.0f, 1.0f));
    ImGui::Text("%s", scene->getName().c_str());
    ImGui::PopStyleColor();
    ImGui::Separator();
    ImGui::Spacing();

    // Draw root entities
    auto roots = scene->getRootEntities();
    for (auto* entity : roots) {
        drawEntityNode(entity, scene);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Create entity buttons at bottom
    float w = ImGui::GetContentRegionAvail().x;

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.42f, 0.73f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
    if (ImGui::Button("+ Entity", ImVec2(w, 25))) {
        createScriptedEntity(scene, "New Entity", m_entitiesDir);
    }
    ImGui::PopStyleColor(2);

    // Right-click on blank space
    if (ImGui::BeginPopupContextWindow("HierarchyContextMenu",
            ImGuiPopupFlags_NoOpenOverItems | ImGuiPopupFlags_MouseButtonRight)) {
        if (ImGui::MenuItem("Create Empty Entity")) {
            createScriptedEntity(scene, "New Entity", m_entitiesDir);
        }
        if (ImGui::BeginMenu("Create 3D Object")) {
            if (ImGui::MenuItem("Cube")) {
                auto& e = createScriptedEntity(scene, "Cube", m_entitiesDir);
                scene->addComponent<MeshComponent>(e.getId(), MeshComponent{"__builtin_cube", true});
            }
            if (ImGui::MenuItem("Sphere")) {
                auto& e = createScriptedEntity(scene, "Sphere", m_entitiesDir);
                scene->addComponent<MeshComponent>(e.getId(), MeshComponent{"__builtin_sphere", true});
            }
            if (ImGui::MenuItem("Plane")) {
                auto& e = createScriptedEntity(scene, "Plane", m_entitiesDir);
                scene->addComponent<MeshComponent>(e.getId(), MeshComponent{"__builtin_plane", true});
            }
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("Create Camera")) {
            auto& e = createScriptedEntity(scene, "Camera", m_entitiesDir);
            scene->addComponent<CameraComponent>(e.getId());
        }
        if (ImGui::MenuItem("Create Light")) {
            auto& e = createScriptedEntity(scene, "Light", m_entitiesDir);
            scene->addComponent<LightComponent>(e.getId());
        }
        ImGui::EndPopup();
    }

    // Click on empty space to deselect
    if (ImGui::IsMouseDown(0) && ImGui::IsWindowHovered()) {
        m_selectedEntity = nullptr;
    }

    ImGui::End();
}

void SceneHierarchyPanel::drawEntityNode(Entity* entity, Scene* scene) {
    if (!entity) return;

    bool hasChildren = entity->hasChildren();
    bool isSelected  = (m_selectedEntity == entity);

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow
                             | ImGuiTreeNodeFlags_SpanAvailWidth
                             | ImGuiTreeNodeFlags_FramePadding;
    if (isSelected)   flags |= ImGuiTreeNodeFlags_Selected;
    if (!hasChildren) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 3));

    // Display name
    std::string label = entity->getName();
    if (scene->hasComponent<TagComponent>(entity->getId())) {
        label = scene->getComponent<TagComponent>(entity->getId()).tag;
    }

    // Icon + name
    const char* icon = getEntityIcon(scene, entity->getId());
    std::string nodeId = std::string(icon) + " " + label + "##" + std::to_string(entity->getId());

    bool opened = ImGui::TreeNodeEx(nodeId.c_str(), flags);
    ImGui::PopStyleVar();

    // Selection
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        m_selectedEntity = entity;
    }

    // Double-click → open blueprint view
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
        m_doubleClickedEntity = entity;
    }

    // Right-click context menu
    if (ImGui::BeginPopupContextItem()) {
        if (ImGui::MenuItem("Add Child Entity")) {
            auto& child = createScriptedEntity(scene, "Child Entity", m_entitiesDir);
            child.setParent(entity);
        }
        if (!scene->hasComponent<MeshComponent>(entity->getId())) {
            if (ImGui::BeginMenu("Add Mesh")) {
                if (ImGui::MenuItem("Cube")) {
                    scene->addComponent<MeshComponent>(entity->getId(), MeshComponent{"__builtin_cube", true});
                }
                if (ImGui::MenuItem("Sphere")) {
                    scene->addComponent<MeshComponent>(entity->getId(), MeshComponent{"__builtin_sphere", true});
                }
                if (ImGui::MenuItem("Plane")) {
                    scene->addComponent<MeshComponent>(entity->getId(), MeshComponent{"__builtin_plane", true});
                }
                ImGui::EndMenu();
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Duplicate Entity")) {
            auto& dup = createScriptedEntity(scene, label + "_copy", m_entitiesDir);
            if (scene->hasComponent<TransformComponent>(entity->getId())) {
                scene->addComponent<TransformComponent>(dup.getId(),
                    scene->getComponent<TransformComponent>(entity->getId()));
            }
            if (scene->hasComponent<MeshComponent>(entity->getId())) {
                scene->addComponent<MeshComponent>(dup.getId(),
                    scene->getComponent<MeshComponent>(entity->getId()));
            }
        }
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.3f, 0.3f, 1.0f));
        if (ImGui::MenuItem("Delete Entity")) {
            if (m_selectedEntity == entity) {
                m_selectedEntity = nullptr;
            }
            scene->destroyEntity(entity->getId());
            ImGui::PopStyleColor();
            ImGui::EndPopup();
            if (hasChildren && opened) ImGui::TreePop();
            return;
        }
        ImGui::PopStyleColor();
        ImGui::EndPopup();
    }

    if (hasChildren && opened) {
        for (auto* child : entity->getChildren()) {
            drawEntityNode(child, scene);
        }
        ImGui::TreePop();
    }
}

void SceneHierarchyPanel::syncEntityFilesIfNeeded(Scene* scene) {
    if (!m_entitiesDir.empty() && scene) {
        SceneSerializer::syncEntityFiles(*scene, m_entitiesDir);
    }
}

} // namespace Engine

