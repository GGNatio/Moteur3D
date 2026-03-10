#include "ImGuiBackend.h"
#include "Renderer/VulkanContext.h"
#include "Core/Log.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#include <imgui_internal.h>
#include <GLFW/glfw3.h>

#include <stdexcept>
#include <array>

namespace Engine {

static void applyUnrealTheme() {
    ImGuiStyle& style = ImGui::GetStyle();

    // Spacing & rounding
    style.WindowPadding     = ImVec2(8, 8);
    style.FramePadding      = ImVec2(6, 4);
    style.CellPadding       = ImVec2(4, 3);
    style.ItemSpacing       = ImVec2(8, 5);
    style.ItemInnerSpacing  = ImVec2(6, 4);
    style.IndentSpacing     = 18.0f;
    style.ScrollbarSize     = 14.0f;
    style.GrabMinSize       = 10.0f;

    style.WindowRounding    = 2.0f;
    style.ChildRounding     = 2.0f;
    style.FrameRounding     = 3.0f;
    style.PopupRounding     = 3.0f;
    style.ScrollbarRounding = 3.0f;
    style.GrabRounding      = 2.0f;
    style.TabRounding       = 3.0f;

    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.FrameBorderSize   = 0.0f;
    style.PopupBorderSize   = 1.0f;
    style.TabBorderSize     = 0.0f;

    style.WindowTitleAlign  = ImVec2(0.5f, 0.5f);
    style.SeparatorTextAlign = ImVec2(0.0f, 0.5f);

    auto& c = style.Colors;
    // Background
    c[ImGuiCol_WindowBg]             = ImVec4(0.118f, 0.118f, 0.118f, 1.00f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.118f, 0.118f, 0.118f, 1.00f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.141f, 0.141f, 0.141f, 0.98f);

    // Borders
    c[ImGuiCol_Border]               = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    c[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    // Frame (input fields, checkboxes…)
    c[ImGuiCol_FrameBg]              = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);

    // Title bar
    c[ImGuiCol_TitleBg]              = ImVec4(0.082f, 0.082f, 0.082f, 1.00f);
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.082f, 0.082f, 0.082f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.082f, 0.082f, 0.082f, 0.75f);

    // Menu bar
    c[ImGuiCol_MenuBarBg]            = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);

    // Scrollbar
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);

    // Buttons — accent blue
    c[ImGuiCol_Button]               = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.16f, 0.42f, 0.73f, 1.00f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.12f, 0.35f, 0.65f, 1.00f);

    // Header (collapsing headers, tree nodes…)
    c[ImGuiCol_Header]               = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.16f, 0.42f, 0.73f, 0.80f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.16f, 0.42f, 0.73f, 1.00f);

    // Separator
    c[ImGuiCol_Separator]            = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    c[ImGuiCol_SeparatorHovered]     = ImVec4(0.16f, 0.42f, 0.73f, 0.78f);
    c[ImGuiCol_SeparatorActive]      = ImVec4(0.16f, 0.42f, 0.73f, 1.00f);

    // Resize grip
    c[ImGuiCol_ResizeGrip]           = ImVec4(0.16f, 0.42f, 0.73f, 0.20f);
    c[ImGuiCol_ResizeGripHovered]    = ImVec4(0.16f, 0.42f, 0.73f, 0.67f);
    c[ImGuiCol_ResizeGripActive]     = ImVec4(0.16f, 0.42f, 0.73f, 0.95f);

    // Tabs
    c[ImGuiCol_Tab]                  = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    c[ImGuiCol_TabHovered]           = ImVec4(0.16f, 0.42f, 0.73f, 0.80f);
    c[ImGuiCol_TabSelected]          = ImVec4(0.16f, 0.42f, 0.73f, 1.00f);
    c[ImGuiCol_TabDimmed]            = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);
    c[ImGuiCol_TabDimmedSelected]    = ImVec4(0.14f, 0.26f, 0.42f, 1.00f);

    // Docking
    c[ImGuiCol_DockingPreview]       = ImVec4(0.16f, 0.42f, 0.73f, 0.70f);
    c[ImGuiCol_DockingEmptyBg]       = ImVec4(0.08f, 0.08f, 0.08f, 1.00f);

    // Check mark & slider
    c[ImGuiCol_CheckMark]            = ImVec4(0.30f, 0.60f, 1.00f, 1.00f);
    c[ImGuiCol_SliderGrab]           = ImVec4(0.30f, 0.60f, 1.00f, 1.00f);
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.40f, 0.70f, 1.00f, 1.00f);

    // Text
    c[ImGuiCol_Text]                 = ImVec4(0.86f, 0.86f, 0.86f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
    c[ImGuiCol_TextSelectedBg]       = ImVec4(0.16f, 0.42f, 0.73f, 0.35f);

    // Misc
    c[ImGuiCol_NavHighlight]         = ImVec4(0.16f, 0.42f, 0.73f, 1.00f);
    c[ImGuiCol_TableHeaderBg]        = ImVec4(0.13f, 0.13f, 0.13f, 1.00f);
    c[ImGuiCol_TableBorderStrong]    = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    c[ImGuiCol_TableBorderLight]     = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
    c[ImGuiCol_TableRowBg]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_TableRowBgAlt]        = ImVec4(1.00f, 1.00f, 1.00f, 0.03f);
}

ImGuiBackend::ImGuiBackend(GLFWwindow* window, VulkanContext& context,
                           VkRenderPass renderPass, uint32_t imageCount)
{
    m_device = context.getDevice();

    createDescriptorPool(m_device);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Apply Unreal-like theme
    applyUnrealTheme();

    // Init GLFW backend
    ImGui_ImplGlfw_InitForVulkan(window, true);

    // Init Vulkan backend
    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo.Instance       = context.getInstance();
    initInfo.PhysicalDevice = context.getPhysicalDevice();
    initInfo.Device         = context.getDevice();
    initInfo.QueueFamily    = context.getQueueFamilies().graphicsFamily.value();
    initInfo.Queue          = context.getGraphicsQueue();
    initInfo.DescriptorPool = m_descriptorPool;
    initInfo.MinImageCount  = imageCount;
    initInfo.ImageCount     = imageCount;
    initInfo.RenderPass     = renderPass;
    initInfo.MSAASamples    = VK_SAMPLE_COUNT_1_BIT;

    ImGui_ImplVulkan_Init(&initInfo);
    uploadFonts(context);

    LOG_INFO("ImGui backend initialized.");
}

ImGuiBackend::~ImGuiBackend() {
    vkDeviceWaitIdle(m_device);
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    if (m_descriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(m_device, m_descriptorPool, nullptr);
    }
    LOG_INFO("ImGui backend destroyed.");
}

void ImGuiBackend::newFrame() {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void ImGuiBackend::render(VkCommandBuffer commandBuffer) {
    ImGui::Render();
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer);
}

void ImGuiBackend::createDescriptorPool(VkDevice device) {
    std::array<VkDescriptorPoolSize, 11> poolSizes = {{
        { VK_DESCRIPTOR_TYPE_SAMPLER,                1000 },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,          1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,          1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,   1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER,   1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,       1000 },
    }};

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags         = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets       = 1000 * poolSizes.size();
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes    = poolSizes.data();

    if (vkCreateDescriptorPool(device, &poolInfo, nullptr, &m_descriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create ImGui descriptor pool!");
    }
}

void ImGuiBackend::uploadFonts(VulkanContext& context) {
    ImGui_ImplVulkan_CreateFontsTexture();
}

} // namespace Engine

