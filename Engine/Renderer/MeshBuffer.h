#pragma once

#include "VulkanBuffer.h"
#include "Assets/AssetTypes.h"
#include <memory>

namespace Engine {

class VulkanContext;

class MeshBuffer {
public:
    MeshBuffer() = default;

    void upload(VulkanContext& ctx, const MeshData& meshData);
    void destroy();
    bool isValid() const { return m_vertexBuffer.isValid(); }

    void bind(VkCommandBuffer cmd) const;
    void draw(VkCommandBuffer cmd) const;

    uint32_t getIndexCount()  const { return m_indexCount; }
    uint32_t getVertexCount() const { return m_vertexCount; }

private:
    VulkanBuffer m_vertexBuffer;
    VulkanBuffer m_indexBuffer;
    uint32_t     m_vertexCount = 0;
    uint32_t     m_indexCount  = 0;
    bool         m_hasIndices  = false;
};

} // namespace Engine

