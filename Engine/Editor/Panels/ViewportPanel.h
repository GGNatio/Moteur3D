#pragma once

#include <imgui.h>

namespace Engine {

class ViewportPanel {
public:
    ViewportPanel() = default;

    void onImGui();
    bool isHovered() const { return m_hovered; }
    ImVec2 getSize() const { return m_size; }
    ImVec2 getPosition() const { return m_position; }

private:
    bool m_hovered = false;
    ImVec2 m_size = {0, 0};
    ImVec2 m_position = {0, 0};
};

} // namespace Engine

