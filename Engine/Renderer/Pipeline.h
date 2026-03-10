#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <string>

namespace Engine {

class VulkanContext;
class Swapchain;

class Pipeline {
public:
    Pipeline(VulkanContext& context, Swapchain& swapchain, const std::string& vertPath, const std::string& fragPath);
    ~Pipeline();

    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;

    VkRenderPass     getRenderPass() const { return m_renderPass; }
    VkPipeline       getPipeline()   const { return m_pipeline; }
    VkPipelineLayout getLayout()     const { return m_pipelineLayout; }

private:
    void createRenderPass();
    void createPipeline(const std::string& vertPath, const std::string& fragPath);

    VulkanContext& m_context;
    Swapchain&     m_swapchain;

    VkRenderPass     m_renderPass     = VK_NULL_HANDLE;
    VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
    VkPipeline       m_pipeline       = VK_NULL_HANDLE;
};

} // namespace Engine

