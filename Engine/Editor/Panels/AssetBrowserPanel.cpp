#include "AssetBrowserPanel.h"
#include <imgui.h>

namespace Engine {

AssetBrowserPanel::AssetBrowserPanel() {
    m_rootPath    = std::filesystem::current_path();
    m_currentPath = m_rootPath;
}

void AssetBrowserPanel::setRootPath(const std::string& path) {
    m_rootPath    = path;
    m_currentPath = m_rootPath;
}

void AssetBrowserPanel::onImGui() {
    ImGui::Begin("Asset Browser");

    // ── Toolbar: Back + Add+ ─────────────────────────────────────────────
    if (m_currentPath != m_rootPath) {
        if (ImGui::Button("<- Back")) {
            m_currentPath = m_currentPath.parent_path();
        }
        ImGui::SameLine();
    }

    // Add+ button with dropdown
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.55f, 0.25f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.22f, 0.65f, 0.30f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.12f, 0.45f, 0.20f, 1.0f));
    if (ImGui::Button("+ Add")) {
        ImGui::OpenPopup("AddAssetPopup");
    }
    ImGui::PopStyleColor(3);

    if (ImGui::BeginPopup("AddAssetPopup")) {
        ImGui::TextColored(ImVec4(0.4f, 0.75f, 1.0f, 1.0f), "Import Asset");
        ImGui::Separator();

        if (ImGui::MenuItem("Import Mesh (.obj, .fbx, .dae, .gltf)")) {
            if (m_importCallback) m_importCallback(0);
        }
        if (ImGui::MenuItem("Import Texture (.png, .jpg, .bmp, .tga)")) {
            if (m_importCallback) m_importCallback(1);
        }
        if (ImGui::MenuItem("Import Shader (.spv, .glsl)")) {
            if (m_importCallback) m_importCallback(2);
        }

        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.4f, 0.75f, 1.0f, 1.0f), "Import From Project");
        ImGui::Separator();

        if (ImGui::MenuItem("Import Entity (folder with .cpp/.hpp)")) {
            if (m_importCallback) m_importCallback(3);
        }

        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.4f, 0.75f, 1.0f, 1.0f), "Create New");
        ImGui::Separator();

        if (ImGui::MenuItem("New Folder")) {
            // Create a new folder in the current directory
            namespace fs = std::filesystem;
            std::string folderName = "New Folder";
            fs::path newPath = m_currentPath / folderName;
            int counter = 1;
            while (fs::exists(newPath)) {
                newPath = m_currentPath / (folderName + " " + std::to_string(counter++));
            }
            fs::create_directories(newPath);
        }

        ImGui::EndPopup();
    }

    ImGui::SameLine();

    // Refresh button
    if (ImGui::Button("Refresh")) {
        // Just forces a re-scan on next frame (directory_iterator is live)
    }

    ImGui::SameLine();

    // Current path display
    std::string relPath = std::filesystem::relative(m_currentPath, m_rootPath).string();
    if (relPath == ".") relPath = "/";
    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Path: %s", relPath.c_str());
    ImGui::Separator();

    // ── File/Folder grid ─────────────────────────────────────────────────
    float padding   = 8.0f;
    float cellSize  = 80.0f;
    float panelWidth = ImGui::GetContentRegionAvail().x;
    int columns = static_cast<int>(panelWidth / (cellSize + padding));
    if (columns < 1) columns = 1;

    ImGui::Columns(columns, nullptr, false);

    if (std::filesystem::exists(m_currentPath) && std::filesystem::is_directory(m_currentPath)) {
        for (auto& entry : std::filesystem::directory_iterator(m_currentPath)) {
            std::string filename = entry.path().filename().string();

            // Skip hidden files
            if (!filename.empty() && filename[0] == '.') continue;

            bool isDir = entry.is_directory();
            std::string ext = entry.path().extension().string();

            ImGui::PushID(filename.c_str());

            // Determine icon/color based on type
            const char* icon = "[F]";
            ImVec4 iconColor = ImVec4(0.7f, 0.7f, 0.7f, 1.0f);

            if (isDir) {
                icon = "[D]";
                iconColor = ImVec4(1.0f, 0.85f, 0.3f, 1.0f);
            } else if (ext == ".obj" || ext == ".fbx" || ext == ".gltf" || ext == ".glb" || ext == ".dae") {
                icon = "[M]";  // Mesh
                iconColor = ImVec4(0.3f, 0.8f, 0.5f, 1.0f);
            } else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga") {
                icon = "[T]";  // Texture
                iconColor = ImVec4(0.8f, 0.5f, 0.3f, 1.0f);
            } else if (ext == ".spv" || ext == ".glsl" || ext == ".vert" || ext == ".frag") {
                icon = "[S]";  // Shader
                iconColor = ImVec4(0.5f, 0.3f, 0.8f, 1.0f);
            } else if (ext == ".mat") {
                icon = "[Mt]"; // Material
                iconColor = ImVec4(0.9f, 0.4f, 0.6f, 1.0f);
            } else if (ext == ".cpp" || ext == ".hpp" || ext == ".h") {
                icon = "[C]";  // Code
                iconColor = ImVec4(0.3f, 0.6f, 1.0f, 1.0f);
            } else if (ext == ".scene") {
                icon = "[Sc]"; // Scene
                iconColor = ImVec4(1.0f, 0.6f, 0.3f, 1.0f);
            }

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_Text, iconColor);
            ImGui::Button(icon, ImVec2(cellSize, cellSize * 0.6f));
            ImGui::PopStyleColor(2);

            // Double-click to navigate into directory
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                if (isDir) {
                    m_currentPath = entry.path();
                }
            }

            // Tooltip with full filename
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", filename.c_str());
            }

            // Right-click context on files
            if (ImGui::BeginPopupContextItem()) {
                if (ImGui::MenuItem("Delete")) {
                    namespace fs = std::filesystem;
                    if (isDir) {
                        fs::remove_all(entry.path());
                    } else {
                        fs::remove(entry.path());
                    }
                    ImGui::EndPopup();
                    ImGui::PopID();
                    continue;
                }
                ImGui::EndPopup();
            }

            // Filename label (truncated)
            std::string displayName = filename;
            if (displayName.length() > 12) {
                displayName = displayName.substr(0, 10) + "..";
            }
            ImGui::TextWrapped("%s", displayName.c_str());

            ImGui::NextColumn();
            ImGui::PopID();
        }
    }

    ImGui::Columns(1);

    // ── Stats at bottom ──────────────────────────────────────────────────
    ImGui::Separator();
    if (std::filesystem::exists(m_currentPath)) {
        int fileCount = 0, dirCount = 0;
        for (auto& entry : std::filesystem::directory_iterator(m_currentPath)) {
            std::string fn = entry.path().filename().string();
            if (!fn.empty() && fn[0] == '.') continue;
            if (entry.is_directory()) dirCount++;
            else fileCount++;
        }
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "%d folders, %d files", dirCount, fileCount);
    }

    ImGui::End();
}

} // namespace Engine

