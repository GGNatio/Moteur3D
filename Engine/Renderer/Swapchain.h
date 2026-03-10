#pragma once

#include <vulkan/vulkan.h>
#include <vector>

namespace Engine {

class VulkanContext;

struct SwapchainSupportDetails {
    VkSurfaceCapabilitiesKHR        capabilities;
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR>   presentModes;
};

class Swapchain {
public:
    Swapchain(VulkanContext& context, int width, int height);
    ~Swapchain();

    Swapchain(const Swapchain&) = delete;
    Swapchain& operator=(const Swapchain&) = delete;

    VkSwapchainKHR   getSwapchain()   const { return m_swapchain; }
    VkFormat         getImageFormat() const { return m_imageFormat; }
    VkExtent2D       getExtent()      const { return m_extent; }
    const std::vector<VkImageView>& getImageViews() const { return m_imageViews; }
    size_t           imageCount()     const { return m_images.size(); }

    static SwapchainSupportDetails querySupport(VkPhysicalDevice device, VkSurfaceKHR surface);

private:
    void createSwapchain(int width, int height);
    void createImageViews();

    VkSurfaceFormatKHR chooseFormat(const std::vector<VkSurfaceFormatKHR>& formats);
    VkPresentModeKHR   choosePresentMode(const std::vector<VkPresentModeKHR>& modes);
    VkExtent2D         chooseExtent(const VkSurfaceCapabilitiesKHR& capabilities, int width, int height);

    VulkanContext& m_context;

    VkSwapchainKHR             m_swapchain  = VK_NULL_HANDLE;
    VkFormat                   m_imageFormat;
    VkExtent2D                 m_extent;
    std::vector<VkImage>       m_images;
    std::vector<VkImageView>   m_imageViews;
};

} // namespace Engine

