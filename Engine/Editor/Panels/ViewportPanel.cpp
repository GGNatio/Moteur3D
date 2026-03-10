#include "ViewportPanel.h"
#include <imgui.h>
#include <imgui_internal.h>

namespace Engine {

void ViewportPanel::onImGui() {
    // Find the central node of the dockspace to overlay on it
    ImGuiID dockspaceId = ImGui::GetID("MainDockSpace");
    ImGuiDockNode* centralNode = ImGui::DockBuilderGetCentralNode(dockspaceId);

    if (centralNode) {
        m_position = centralNode->Pos;
        m_size = centralNode->Size;

        // Check if the mouse is over this region
        ImVec2 mousePos = ImGui::GetMousePos();
        m_hovered = (mousePos.x >= m_position.x && mousePos.x <= m_position.x + m_size.x &&
                     mousePos.y >= m_position.y && mousePos.y <= m_position.y + m_size.y);

        // Draw an overlay with viewport info
        ImGui::SetNextWindowPos(ImVec2(m_position.x + 8, m_position.y + 4));
        ImGui::SetNextWindowBgAlpha(0.3f);
        ImGui::Begin("##ViewportOverlay", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoDocking |
                     ImGuiWindowFlags_NoNav);
        ImGui::TextColored(ImVec4(1, 1, 1, 0.7f),
                           "%.0f x %.0f  |  RMB+WASD to navigate", m_size.x, m_size.y);
        ImGui::End();
    } else {
        m_hovered = false;
    }
}

} // namespace Engine
