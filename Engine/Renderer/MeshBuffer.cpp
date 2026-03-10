#include "MeshBuffer.h"
#include "VulkanContext.h"

namespace Engine {

void MeshBuffer::upload(VulkanContext& ctx, const MeshData& meshData) {
    destroy();

    m_vertexCount = static_cast<uint32_t>(meshData.vertices.size());
    m_indexCount  = static_cast<uint32_t>(meshData.indices.size());
    m_hasIndices  = m_indexCount > 0;

    // Vertex buffer
    VkDeviceSize vbSize = sizeof(Vertex) * m_vertexCount;
    m_vertexBuffer.create(ctx, vbSize,
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    m_vertexBuffer.upload(ctx, meshData.vertices.data(), vbSize);

    // Index buffer
    if (m_hasIndices) {
        VkDeviceSize ibSize = sizeof(uint32_t) * m_indexCount;
        m_indexBuffer.create(ctx, ibSize,
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        m_indexBuffer.upload(ctx, meshData.indices.data(), ibSize);
    }
}

void MeshBuffer::destroy() {
    m_vertexBuffer.destroy();
    m_indexBuffer.destroy();
    m_vertexCount = 0;
    m_indexCount = 0;
}

void MeshBuffer::bind(VkCommandBuffer cmd) const {
    VkBuffer buffers[] = { m_vertexBuffer.getBuffer() };
    VkDeviceSize offsets[] = { 0 };
    vkCmdBindVertexBuffers(cmd, 0, 1, buffers, offsets);

    if (m_hasIndices) {
        vkCmdBindIndexBuffer(cmd, m_indexBuffer.getBuffer(), 0, VK_INDEX_TYPE_UINT32);
    }
}

void MeshBuffer::draw(VkCommandBuffer cmd) const {
    if (m_hasIndices) {
        vkCmdDrawIndexed(cmd, m_indexCount, 1, 0, 0, 0);
    } else {
        vkCmdDraw(cmd, m_vertexCount, 1, 0, 0);
    }
}

} // namespace Engine

