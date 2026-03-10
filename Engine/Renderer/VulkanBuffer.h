#pragma once

#include <vulkan/vulkan.h>
#include <cstddef>

namespace Engine {

class VulkanContext;

class VulkanBuffer {
public:
    VulkanBuffer() = default;
    ~VulkanBuffer();

    VulkanBuffer(const VulkanBuffer&) = delete;
    VulkanBuffer& operator=(const VulkanBuffer&) = delete;
    VulkanBuffer(VulkanBuffer&& o) noexcept;
    VulkanBuffer& operator=(VulkanBuffer&& o) noexcept;

    void create(VulkanContext& ctx, VkDeviceSize size,
                VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
    void destroy();

    void upload(VulkanContext& ctx, const void* data, VkDeviceSize size);

    VkBuffer     getBuffer() const { return m_buffer; }
    VkDeviceSize getSize()   const { return m_size; }
    bool         isValid()   const { return m_buffer != VK_NULL_HANDLE; }

    static uint32_t findMemoryType(VkPhysicalDevice physDev, uint32_t typeFilter,
                                    VkMemoryPropertyFlags properties);

    static void copyBuffer(VulkanContext& ctx, VkBuffer src, VkBuffer dst, VkDeviceSize size);

private:
    VkDevice       m_device = VK_NULL_HANDLE;
    VkBuffer       m_buffer = VK_NULL_HANDLE;
    VkDeviceMemory m_memory = VK_NULL_HANDLE;
    VkDeviceSize   m_size   = 0;
};

} // namespace Engine

