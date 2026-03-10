#include "PropertiesPanel.h"
#include "Scene/Scene.h"
#include "ECS/Components.h"
#include "Assets/AssetManager.h"
#include "Core/Log.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <tinyfiledialogs.h>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <cstring>
#include <filesystem>
#include <filesystem>

namespace Engine {

// ── Custom Vec3 control with colored X/Y/Z buttons ──────────────────────────

void PropertiesPanel::drawVec3Control(const std::string& label, float* values,
                                       float resetValue, float speed) {
    ImGui::PushID(label.c_str());

    float lineHeight = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.0f;
    ImVec2 buttonSize = { lineHeight + 3.0f, lineHeight };

    ImGui::Columns(2, nullptr, false);
    ImGui::SetColumnWidth(0, 90.0f);
    ImGui::Text("%s", label.c_str());
    ImGui::NextColumn();

    ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2, 2));

    // X — red
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.15f, 0.15f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0.15f, 0.15f, 1.0f));
    if (ImGui::Button("X", buttonSize)) values[0] = resetValue;
    ImGui::PopStyleColor(3);
    ImGui::SameLine();
    ImGui::DragFloat("##X", &values[0], speed);
    ImGui::PopItemWidth();
    ImGui::SameLine();

    // Y — green
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.60f, 0.15f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.75f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.15f, 0.60f, 0.15f, 1.0f));
    if (ImGui::Button("Y", buttonSize)) values[1] = resetValue;
    ImGui::PopStyleColor(3);
    ImGui::SameLine();
    ImGui::DragFloat("##Y", &values[1], speed);
    ImGui::PopItemWidth();
    ImGui::SameLine();

    // Z — blue
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.30f, 0.75f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.40f, 0.88f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.15f, 0.30f, 0.75f, 1.0f));
    if (ImGui::Button("Z", buttonSize)) values[2] = resetValue;
    ImGui::PopStyleColor(3);
    ImGui::SameLine();
    ImGui::DragFloat("##Z", &values[2], speed);
    ImGui::PopItemWidth();

    ImGui::PopStyleVar();
    ImGui::Columns(1);
    ImGui::PopID();
}

// ── Component header helper ──────────────────────────────────────────────────

template<typename T, typename UIFunc>
void PropertiesPanel::drawComponent(const std::string& name, Scene* scene,
                                     EntityID entityId, UIFunc uiFunc)
{
    if (!scene->hasComponent<T>(entityId)) return;

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen
                             | ImGuiTreeNodeFlags_Framed
                             | ImGuiTreeNodeFlags_SpanAvailWidth
                             | ImGuiTreeNodeFlags_AllowOverlap
                             | ImGuiTreeNodeFlags_FramePadding;

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6, 5));
    ImVec2 contentRegion = ImGui::GetContentRegionAvail();
    float lineHeight = ImGui::GetFrameHeight();

    bool open = ImGui::TreeNodeEx((void*)typeid(T).hash_code(), flags, "%s", name.c_str());
    ImGui::PopStyleVar();

    // Settings / delete button (right-aligned)
    ImGui::SameLine(contentRegion.x - lineHeight * 0.5f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    if (ImGui::Button("...", ImVec2(lineHeight, lineHeight))) {
        ImGui::OpenPopup("ComponentSettings");
    }
    ImGui::PopStyleColor();

    bool removeComponent = false;
    if (ImGui::BeginPopup("ComponentSettings")) {
        if (ImGui::MenuItem("Remove Component")) {
            removeComponent = true;
        }
        ImGui::EndPopup();
    }

    if (open) {
        ImGui::Spacing();
        auto& component = scene->getComponent<T>(entityId);
        uiFunc(component);
        ImGui::Spacing();
        ImGui::TreePop();
    }

    if (removeComponent) {
        scene->removeComponent<T>(entityId);
    }
}

// ── Main Properties Panel ────────────────────────────────────────────────────

void PropertiesPanel::onImGui(Scene* scene, Entity* selectedEntity) {
    ImGui::Begin("Properties");

    if (!selectedEntity || !scene) {
        ImGui::Spacing();
        ImGui::TextDisabled("  Select an entity to view properties");
        ImGui::End();
        return;
    }

    EntityID id = selectedEntity->getId();

    // ── Entity name (Tag) ────────────────────────────────────────────────
    if (scene->hasComponent<TagComponent>(id)) {
        auto& tag = scene->getComponent<TagComponent>(id);
        char buffer[256];
        memset(buffer, 0, sizeof(buffer));
        strncpy(buffer, tag.tag.c_str(), sizeof(buffer) - 1);

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6, 6));
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputText("##Tag", buffer, sizeof(buffer))) {
            tag.tag = std::string(buffer);
            selectedEntity->setName(tag.tag);
        }
        ImGui::PopStyleVar();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // ── Transform ────────────────────────────────────────────────────────
    drawComponent<TransformComponent>("Transform", scene, id,
        [](TransformComponent& tc) {
            drawVec3Control("Position", glm::value_ptr(tc.position), 0.0f, 0.1f);
            drawVec3Control("Rotation", glm::value_ptr(tc.rotation), 0.0f, 1.0f);
            drawVec3Control("Scale",    glm::value_ptr(tc.scale),    1.0f, 0.05f);
        });

    // ── Camera ───────────────────────────────────────────────────────────
    drawComponent<CameraComponent>("Camera", scene, id,
        [](CameraComponent& cc) {
            ImGui::DragFloat("FOV",       &cc.fov,      0.5f, 1.0f, 179.0f);
            ImGui::DragFloat("Near Clip", &cc.nearClip, 0.01f, 0.001f, 100.0f);
            ImGui::DragFloat("Far Clip",  &cc.farClip,  1.0f, 1.0f, 100000.0f);
            ImGui::Checkbox("Primary",    &cc.primary);
        });

    // ── Light ────────────────────────────────────────────────────────────
    drawComponent<LightComponent>("Light", scene, id,
        [](LightComponent& lc) {
            const char* lightTypes[] = { "Directional", "Point", "Spot" };
            int currentType = static_cast<int>(lc.type);
            if (ImGui::Combo("Type", &currentType, lightTypes, 3)) {
                lc.type = static_cast<LightType>(currentType);
            }
            ImGui::ColorEdit3("Color", glm::value_ptr(lc.color));
            ImGui::DragFloat("Intensity", &lc.intensity, 0.1f, 0.0f, 100.0f);
            if (lc.type == LightType::Point || lc.type == LightType::Spot) {
                ImGui::DragFloat("Range", &lc.range, 0.1f, 0.0f, 1000.0f);
            }
            if (lc.type == LightType::Spot) {
                ImGui::DragFloat("Spot Angle", &lc.spotAngle, 0.5f, 1.0f, 179.0f);
            }
        });

    // ── Mesh ─────────────────────────────────────────────────────────────
    drawComponent<MeshComponent>("Mesh", scene, id,
        [this](MeshComponent& mc) {
            // Build the list: None, Cube, Sphere, Plane, [imported meshes...], Browse...
            std::vector<std::string> meshLabels = { "None", "Cube", "Sphere", "Plane" };
            std::vector<std::string> meshPaths  = { "", "__builtin_cube", "__builtin_sphere", "__builtin_plane" };

            // Add imported meshes from AssetManager
            if (m_assetManager) {
                auto imported = m_assetManager->getImportedMeshNames();
                for (auto& path : imported) {
                    std::string label = std::filesystem::path(path).stem().string();
                    meshLabels.push_back(label);
                    meshPaths.push_back(path);
                }
            }

            // Also scan project Meshes/ directory for any mesh files not yet loaded
            // (they'll appear after being imported)

            meshLabels.push_back("Browse...");
            meshPaths.push_back("__browse__");

            // Find current selection
            int currentIdx = 0;
            for (int i = 0; i < (int)meshPaths.size(); i++) {
                if (meshPaths[i] == mc.meshPath) {
                    currentIdx = i;
                    break;
                }
            }
            // If path is set but not in list, it's a custom path — show it as last before Browse
            if (currentIdx == 0 && !mc.meshPath.empty()) {
                // Insert before Browse
                std::string label = std::filesystem::path(mc.meshPath).stem().string() + " (custom)";
                meshLabels.insert(meshLabels.end() - 1, label);
                meshPaths.insert(meshPaths.end() - 1, mc.meshPath);
                currentIdx = (int)meshLabels.size() - 2;
            }

            // Build C-string array for ImGui::Combo
            std::vector<const char*> items;
            items.reserve(meshLabels.size());
            for (auto& l : meshLabels) items.push_back(l.c_str());

            if (ImGui::Combo("Mesh", &currentIdx, items.data(), (int)items.size())) {
                std::string selected = meshPaths[currentIdx];
                if (selected == "__browse__") {
                    const char* filters[] = { "*.obj", "*.dae", "*.fbx", "*.gltf", "*.glb" };
                    const char* result = tinyfd_openFileDialog(
                        "Select Mesh", "", 5, filters, "3D Meshes (*.obj, *.dae, *.fbx)", 0);
                    if (result) mc.meshPath = result;
                } else {
                    mc.meshPath = selected;
                }
            }

            // Show current path for non-builtin
            if (!mc.meshPath.empty() && mc.meshPath[0] != '_') {
                ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%s",
                    std::filesystem::path(mc.meshPath).filename().string().c_str());
            }

            ImGui::Checkbox("Visible", &mc.visible);
        });

    // ── Material ─────────────────────────────────────────────────────────
    drawComponent<MaterialComponent>("Material", scene, id,
        [](MaterialComponent& mat) {
            ImGui::ColorEdit3("Albedo", glm::value_ptr(mat.albedoColor));
            ImGui::DragFloat("Opacity", &mat.opacity, 0.01f, 0.0f, 1.0f);
            ImGui::DragFloat("Roughness", &mat.roughness, 0.01f, 0.0f, 1.0f);
            ImGui::DragFloat("Metallic", &mat.metallic, 0.01f, 0.0f, 1.0f);
            ImGui::Spacing();

            ImGui::ColorEdit3("Emissive", glm::value_ptr(mat.emissiveColor));
            ImGui::DragFloat("Emissive Strength", &mat.emissiveStrength, 0.1f, 0.0f, 100.0f);
            ImGui::Spacing();

            // Texture paths (display only for now — textures applied via descriptor sets later)
            if (ImGui::TreeNode("Textures")) {
                auto textureField = [](const char* label, std::string& path) {
                    char buf[512];
                    memset(buf, 0, sizeof(buf));
                    strncpy(buf, path.c_str(), sizeof(buf) - 1);
                    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 80);
                    if (ImGui::InputText(label, buf, sizeof(buf))) {
                        path = std::string(buf);
                    }
                    ImGui::SameLine();
                    std::string btnId = std::string("...##") + label;
                    if (ImGui::Button(btnId.c_str())) {
                        const char* filters[] = { "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.tga" };
                        const char* result = tinyfd_openFileDialog("Select Texture", "", 5, filters, "Images", 0);
                        if (result) path = result;
                    }
                };
                textureField("##AlbedoTex", mat.albedoTexture);
                ImGui::SameLine(); ImGui::TextDisabled("Albedo");
                textureField("##NormalTex", mat.normalTexture);
                ImGui::SameLine(); ImGui::TextDisabled("Normal");
                ImGui::TreePop();
            }

            if (!mat.materialPath.empty()) {
                ImGui::Spacing();
                ImGui::TextDisabled("Material: %s",
                    std::filesystem::path(mat.materialPath).filename().string().c_str());
            }
        });

    // ── Rigidbody ────────────────────────────────────────────────────────
    drawComponent<RigidbodyComponent>("Rigidbody", scene, id,
        [](RigidbodyComponent& rb) {
            const char* rbTypes[] = { "Static", "Dynamic", "Kinematic" };
            int currentType = static_cast<int>(rb.type);
            if (ImGui::Combo("Type", &currentType, rbTypes, 3)) {
                rb.type = static_cast<RigidbodyType>(currentType);
            }
            if (rb.type == RigidbodyType::Dynamic) {
                ImGui::DragFloat("Mass", &rb.mass, 0.1f, 0.01f, 10000.0f);
                ImGui::DragFloat("Drag", &rb.drag, 0.01f, 0.0f, 10.0f);
                ImGui::DragFloat("Angular Drag", &rb.angularDrag, 0.01f, 0.0f, 10.0f);
                ImGui::Checkbox("Use Gravity", &rb.useGravity);

                if (ImGui::TreeNode("Freeze Rotation")) {
                    ImGui::Checkbox("X", &rb.freezeRotX);
                    ImGui::SameLine();
                    ImGui::Checkbox("Y", &rb.freezeRotY);
                    ImGui::SameLine();
                    ImGui::Checkbox("Z", &rb.freezeRotZ);
                    ImGui::TreePop();
                }

                ImGui::Spacing();
                ImGui::TextDisabled("Velocity: %.2f, %.2f, %.2f",
                    rb.velocity.x, rb.velocity.y, rb.velocity.z);
            }
        });

    // ── Collider ─────────────────────────────────────────────────────────
    drawComponent<ColliderComponent>("Collider", scene, id,
        [](ColliderComponent& col) {
            const char* shapes[] = { "Box", "Sphere", "Capsule" };
            int currentShape = static_cast<int>(col.shape);
            if (ImGui::Combo("Shape", &currentShape, shapes, 3)) {
                col.shape = static_cast<ColliderShape>(currentShape);
            }
            drawVec3Control("Center", &col.center.x, 0.0f, 0.05f);

            if (col.shape == ColliderShape::Box) {
                drawVec3Control("Size", &col.size.x, 0.5f, 0.05f);
            } else if (col.shape == ColliderShape::Sphere) {
                ImGui::DragFloat("Radius", &col.radius, 0.01f, 0.01f, 100.0f);
            } else {
                ImGui::DragFloat("Radius", &col.radius, 0.01f, 0.01f, 100.0f);
                ImGui::DragFloat("Height", &col.height, 0.01f, 0.01f, 100.0f);
            }
            ImGui::Checkbox("Is Trigger", &col.isTrigger);
        });

    // ── Script ───────────────────────────────────────────────────────────
    drawComponent<ScriptComponent>("Script", scene, id,
        [](ScriptComponent& sc) {
            // Show class name (read-only)
            ImGui::Text("Class: %s", sc.className.c_str());

            if (sc.generated && !sc.sourcePath.empty()) {
                ImGui::TextColored(ImVec4(0.3f, 0.8f, 0.3f, 1.0f), "Script ready");
                // Show just the filename
                namespace fs = std::filesystem;
                ImGui::TextDisabled("Header: %s", fs::path(sc.headerPath).filename().string().c_str());
                ImGui::TextDisabled("Source: %s", fs::path(sc.sourcePath).filename().string().c_str());
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "Files will be generated on Save/Play");
            }
        });

    ImGui::Spacing();
    ImGui::Spacing();

    // ── Add Component ────────────────────────────────────────────────────
    drawAddComponentMenu(scene, id);

    ImGui::End();
}

void PropertiesPanel::drawAddComponentMenu(Scene* scene, EntityID entityId) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.42f, 0.73f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.52f, 0.85f, 1.0f));
    float width = ImGui::GetContentRegionAvail().x;
    if (ImGui::Button("Add Component", ImVec2(width, 30))) {
        ImGui::OpenPopup("AddComponentPopup");
    }
    ImGui::PopStyleColor(2);

    if (ImGui::BeginPopup("AddComponentPopup")) {
        if (!scene->hasComponent<CameraComponent>(entityId)) {
            if (ImGui::MenuItem("Camera")) {
                scene->addComponent<CameraComponent>(entityId);
                ImGui::CloseCurrentPopup();
            }
        }
        if (!scene->hasComponent<LightComponent>(entityId)) {
            if (ImGui::MenuItem("Light")) {
                scene->addComponent<LightComponent>(entityId);
                ImGui::CloseCurrentPopup();
            }
        }
        if (!scene->hasComponent<MeshComponent>(entityId)) {
            if (ImGui::MenuItem("Mesh")) {
                MeshComponent mc;
                mc.meshPath = "__builtin_cube";
                mc.visible = true;
                scene->addComponent<MeshComponent>(entityId, mc);
                ImGui::CloseCurrentPopup();
            }
        }
        if (!scene->hasComponent<MaterialComponent>(entityId)) {
            if (ImGui::MenuItem("Material")) {
                scene->addComponent<MaterialComponent>(entityId);
                ImGui::CloseCurrentPopup();
            }
        }
        if (!scene->hasComponent<RigidbodyComponent>(entityId)) {
            if (ImGui::MenuItem("Rigidbody")) {
                scene->addComponent<RigidbodyComponent>(entityId);
                ImGui::CloseCurrentPopup();
            }
        }
        if (!scene->hasComponent<ColliderComponent>(entityId)) {
            if (ImGui::MenuItem("Collider")) {
                scene->addComponent<ColliderComponent>(entityId);
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }
}

} // namespace Engine

