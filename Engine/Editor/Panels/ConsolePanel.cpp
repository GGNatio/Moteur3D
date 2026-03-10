#include "ConsolePanel.h"
#include "Core/Log.h"

#include <imgui.h>

namespace Engine {

void ConsolePanel::onImGui() {
    ImGui::Begin("Console");

    // Clear button
    if (ImGui::Button("Clear")) {
        LogBuffer::instance().clear();
    }
    ImGui::SameLine();

    // Filter buttons
    static bool showInfo  = true;
    static bool showWarn  = true;
    static bool showError = true;
    static bool showDebug = true;

    ImGui::Checkbox("Info", &showInfo);   ImGui::SameLine();
    ImGui::Checkbox("Warn", &showWarn);   ImGui::SameLine();
    ImGui::Checkbox("Error", &showError); ImGui::SameLine();
    ImGui::Checkbox("Debug", &showDebug);

    ImGui::Separator();

    // Scrollable log region
    ImGui::BeginChild("LogScroll", ImVec2(0, 0), false,
                      ImGuiWindowFlags_HorizontalScrollbar);

    const auto& entries = LogBuffer::instance().getEntries();
    for (const auto& entry : entries) {
        ImVec4 color;
        const char* prefix;

        switch (entry.level) {
            case LogLevel::Debug:
                if (!showDebug) continue;
                color  = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
                prefix = "[DEBUG] ";
                break;
            case LogLevel::Info:
                if (!showInfo) continue;
                color  = ImVec4(0.8f, 0.8f, 0.8f, 1.0f);
                prefix = "[INFO]  ";
                break;
            case LogLevel::Warn:
                if (!showWarn) continue;
                color  = ImVec4(1.0f, 0.85f, 0.2f, 1.0f);
                prefix = "[WARN]  ";
                break;
            case LogLevel::Error:
                if (!showError) continue;
                color  = ImVec4(1.0f, 0.3f, 0.3f, 1.0f);
                prefix = "[ERROR] ";
                break;
        }

        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextWrapped("%s%s", prefix, entry.message.c_str());
        ImGui::PopStyleColor();
    }

    // Auto-scroll
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }

    ImGui::EndChild();
    ImGui::End();
}

} // namespace Engine

