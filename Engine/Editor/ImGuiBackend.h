#pragma once

#include <vulkan/vulkan.h>

struct GLFWwindow;

namespace Engine {

class VulkanContext;

class ImGuiBackend {
public:
    ImGuiBackend(GLFWwindow* window, VulkanContext& context,
                 VkRenderPass renderPass, uint32_t imageCount);
    ~ImGuiBackend();

    ImGuiBackend(const ImGuiBackend&) = delete;
    ImGuiBackend& operator=(const ImGuiBackend&) = delete;

    void newFrame();
    void render(VkCommandBuffer commandBuffer);

private:
    void createDescriptorPool(VkDevice device);
    void uploadFonts(VulkanContext& context);

    VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
    VkDevice         m_device         = VK_NULL_HANDLE;
};

} // namespace Engine

