#include "Renderer.h"
#include "VulkanContext.h"
#include "Swapchain.h"
#include "Pipeline.h"
#include "MeshBuffer.h"
#include "VulkanBuffer.h"
#include "EditorCamera.h"
#include "Window/Window.h"
#include "Core/Log.h"
#include "Editor/ImGuiBackend.h"
#include "Scene/Scene.h"
#include "ECS/Components.h"
#include "Assets/AssetManager.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <stdexcept>
#include <array>

namespace Engine {

struct PushConstantData {
    glm::mat4 mvp;
    glm::mat4 model;
};

Renderer::Renderer(Window& window)
    : m_window(window)
{
    m_context   = std::make_unique<VulkanContext>(window);
    m_swapchain = std::make_unique<Swapchain>(*m_context, window.getWidth(), window.getHeight());
    m_pipeline  = std::make_unique<Pipeline>(*m_context, *m_swapchain,
                                              "Shaders/mesh.vert.spv",
                                              "Shaders/mesh.frag.spv");
    createDepthResources();
    createFramebuffers();
    createCommandPool();
    createCommandBuffers();
    createSyncObjects();

    LOG_INFO("Renderer initialized.");
}

Renderer::~Renderer() {
    VkDevice device = m_context->getDevice();

    m_meshBuffers.clear();

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        vkDestroySemaphore(device, m_imageAvailableSemaphores[i], nullptr);
        vkDestroySemaphore(device, m_renderFinishedSemaphores[i], nullptr);
        vkDestroyFence(device, m_inFlightFences[i], nullptr);
    }

    vkDestroyCommandPool(device, m_commandPool, nullptr);

    cleanupSwapchain();

    m_pipeline.reset();
    m_context.reset();

    LOG_INFO("Renderer destroyed.");
}

void Renderer::cleanupSwapchain() {
    VkDevice device = m_context->getDevice();

    if (m_depthImageView != VK_NULL_HANDLE) {
        vkDestroyImageView(device, m_depthImageView, nullptr);
        m_depthImageView = VK_NULL_HANDLE;
    }
    if (m_depthImage != VK_NULL_HANDLE) {
        vkDestroyImage(device, m_depthImage, nullptr);
        m_depthImage = VK_NULL_HANDLE;
    }
    if (m_depthImageMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, m_depthImageMemory, nullptr);
        m_depthImageMemory = VK_NULL_HANDLE;
    }

    for (auto fb : m_framebuffers)
        vkDestroyFramebuffer(device, fb, nullptr);
    m_framebuffers.clear();
    m_swapchain.reset();
}

void Renderer::recreateSwapchain() {
    int width = m_window.getWidth();
    int height = m_window.getHeight();

    while (width == 0 || height == 0) {
        m_window.pollEvents();
        width = m_window.getWidth();
        height = m_window.getHeight();
    }

    vkDeviceWaitIdle(m_context->getDevice());
    cleanupSwapchain();

    m_swapchain = std::make_unique<Swapchain>(*m_context, width, height);
    m_pipeline.reset();
    m_pipeline = std::make_unique<Pipeline>(*m_context, *m_swapchain,
                                             "Shaders/mesh.vert.spv",
                                             "Shaders/mesh.frag.spv");
    createDepthResources();
    createFramebuffers();

    // Reset per-image fences
    m_imagesInFlight.assign(m_swapchain->imageCount(), VK_NULL_HANDLE);

    m_window.resetResizedFlag();
    LOG_INFO("Swapchain recreated: " << width << "x" << height);
}

void Renderer::createDepthResources() {
    VkDevice device = m_context->getDevice();
    VkExtent2D extent = m_swapchain->getExtent();

    VkImageCreateInfo imageInfo{};
    imageInfo.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType     = VK_IMAGE_TYPE_2D;
    imageInfo.format        = VK_FORMAT_D32_SFLOAT;
    imageInfo.extent.width  = extent.width;
    imageInfo.extent.height = extent.height;
    imageInfo.extent.depth  = 1;
    imageInfo.mipLevels     = 1;
    imageInfo.arrayLayers   = 1;
    imageInfo.samples       = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling        = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage         = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    imageInfo.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (vkCreateImage(device, &imageInfo, nullptr, &m_depthImage) != VK_SUCCESS)
        throw std::runtime_error("Failed to create depth image!");

    VkMemoryRequirements memReq;
    vkGetImageMemoryRequirements(device, m_depthImage, &memReq);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize  = memReq.size;
    allocInfo.memoryTypeIndex = VulkanBuffer::findMemoryType(
        m_context->getPhysicalDevice(), memReq.memoryTypeBits,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &m_depthImageMemory) != VK_SUCCESS)
        throw std::runtime_error("Failed to allocate depth image memory!");

    vkBindImageMemory(device, m_depthImage, m_depthImageMemory, 0);

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image    = m_depthImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format   = VK_FORMAT_D32_SFLOAT;
    viewInfo.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.baseMipLevel   = 0;
    viewInfo.subresourceRange.levelCount     = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount     = 1;

    if (vkCreateImageView(device, &viewInfo, nullptr, &m_depthImageView) != VK_SUCCESS)
        throw std::runtime_error("Failed to create depth image view!");
}

void Renderer::createFramebuffers() {
    const auto& imageViews = m_swapchain->getImageViews();
    m_framebuffers.resize(imageViews.size());

    for (size_t i = 0; i < imageViews.size(); i++) {
        std::array<VkImageView, 2> attachments = { imageViews[i], m_depthImageView };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass      = m_pipeline->getRenderPass();
        framebufferInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
        framebufferInfo.pAttachments    = attachments.data();
        framebufferInfo.width           = m_swapchain->getExtent().width;
        framebufferInfo.height          = m_swapchain->getExtent().height;
        framebufferInfo.layers          = 1;

        if (vkCreateFramebuffer(m_context->getDevice(), &framebufferInfo, nullptr, &m_framebuffers[i]) != VK_SUCCESS)
            throw std::runtime_error("Failed to create framebuffer!");
    }
}

void Renderer::createCommandPool() {
    auto queueFamilyIndices = m_context->getQueueFamilies();

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = queueFamilyIndices.graphicsFamily.value();

    if (vkCreateCommandPool(m_context->getDevice(), &poolInfo, nullptr, &m_commandPool) != VK_SUCCESS)
        throw std::runtime_error("Failed to create command pool!");
}

void Renderer::createCommandBuffers() {
    m_commandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool        = m_commandPool;
    allocInfo.level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = static_cast<uint32_t>(m_commandBuffers.size());

    if (vkAllocateCommandBuffers(m_context->getDevice(), &allocInfo, m_commandBuffers.data()) != VK_SUCCESS)
        throw std::runtime_error("Failed to allocate command buffers!");
}

void Renderer::createSyncObjects() {
    m_imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    m_renderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    m_inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);

    uint32_t imageCount = static_cast<uint32_t>(m_swapchain->imageCount());
    m_imagesInFlight.resize(imageCount, VK_NULL_HANDLE);

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        if (vkCreateSemaphore(m_context->getDevice(), &semaphoreInfo, nullptr, &m_imageAvailableSemaphores[i]) != VK_SUCCESS ||
            vkCreateSemaphore(m_context->getDevice(), &semaphoreInfo, nullptr, &m_renderFinishedSemaphores[i]) != VK_SUCCESS ||
            vkCreateFence(m_context->getDevice(), &fenceInfo, nullptr, &m_inFlightFences[i]) != VK_SUCCESS)
            throw std::runtime_error("Failed to create sync objects!");
    }
}

MeshBuffer* Renderer::getOrCreateMeshBuffer(const std::string& key, const MeshData& data) {
    auto it = m_meshBuffers.find(key);
    if (it != m_meshBuffers.end()) return it->second.get();

    LOG_DEBUG("Uploading mesh to GPU: " << key
              << " (" << data.vertices.size() << " verts, "
              << data.indices.size() << " indices)");

    auto buf = std::make_unique<MeshBuffer>();
    buf->upload(*m_context, data);
    auto* ptr = buf.get();
    m_meshBuffers[key] = std::move(buf);
    return ptr;
}

void Renderer::recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS)
        throw std::runtime_error("Failed to begin recording command buffer!");

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType       = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass  = m_pipeline->getRenderPass();
    renderPassInfo.framebuffer = m_framebuffers[imageIndex];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = m_swapchain->getExtent();

    std::array<VkClearValue, 2> clearValues{};
    clearValues[0].color = {{0.05f, 0.05f, 0.07f, 1.0f}};
    clearValues[1].depthStencil = {1.0f, 0};
    renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    renderPassInfo.pClearValues    = clearValues.data();

    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeline->getPipeline());

    // Dynamic viewport & scissor
    // VIEWPORT = full framebuffer (defines the projection mapping)
    // SCISSOR  = central node only (clips pixels outside the editor viewport)
    // This ensures the 3D projection matches ImGuizmo (which also uses full-window coords)

    VkViewport viewport{};
    viewport.x        = 0.0f;
    viewport.y        = 0.0f;
    viewport.width    = static_cast<float>(m_swapchain->getExtent().width);
    viewport.height   = static_cast<float>(m_swapchain->getExtent().height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

    VkRect2D scissor{};
    if (m_vpW > 0 && m_vpH > 0) {
        // Clip rendering to the central node area
        float scaleX = m_window.getContentScaleX();
        float scaleY = m_window.getContentScaleY();
        scissor.offset = { static_cast<int32_t>(m_vpX * scaleX),
                           static_cast<int32_t>(m_vpY * scaleY) };
        scissor.extent = { static_cast<uint32_t>(m_vpW * scaleX),
                           static_cast<uint32_t>(m_vpH * scaleY) };
    } else {
        scissor.offset = {0, 0};
        scissor.extent = m_swapchain->getExtent();
    }
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

    // ── Render scene meshes ──────────────────────────────────────────────
    if (m_scene && m_editorCamera && m_assetManager) {
        // Use full framebuffer aspect ratio (matches ImGuizmo full-window rect)
        float aspect = viewport.width / std::max(viewport.height, 1.0f);
        glm::mat4 view = m_editorCamera->getViewMatrix();
        glm::mat4 proj = m_editorCamera->getProjectionMatrix(aspect);
        glm::mat4 vp   = proj * view;

        // ── Draw editor grid at Y=0 ─────────────────────────────────────
        {
            auto gridData = m_assetManager->getGridMesh();
            if (gridData && gridData->loaded) {
                MeshBuffer* gridBuf = getOrCreateMeshBuffer("__builtin_grid", *gridData);
                if (gridBuf && gridBuf->isValid()) {
                    glm::mat4 gridModel = glm::mat4(1.0f);
                    PushConstantData gridPc{};
                    gridPc.mvp   = vp * gridModel;
                    gridPc.model = gridModel;
                    vkCmdPushConstants(commandBuffer, m_pipeline->getLayout(),
                        VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstantData), &gridPc);
                    gridBuf->bind(commandBuffer);
                    gridBuf->draw(commandBuffer);
                }
            }
        }

        int drawCount = 0;
        for (auto& entityPtr : m_scene->getAllEntities()) {
            EntityID id = entityPtr->getId();
            if (!m_scene->hasComponent<MeshComponent>(id)) continue;
            if (!m_scene->hasComponent<TransformComponent>(id)) continue;

            auto& meshComp = m_scene->getComponent<MeshComponent>(id);
            if (!meshComp.visible || meshComp.meshPath.empty()) continue;

            auto& transform = m_scene->getComponent<TransformComponent>(id);

            // Get or load mesh data
            std::shared_ptr<MeshData> meshData;
            if (meshComp.meshPath == "__builtin_cube") {
                meshData = m_assetManager->getCubeMesh();
            } else if (meshComp.meshPath == "__builtin_sphere") {
                meshData = m_assetManager->getSphereMesh();
            } else if (meshComp.meshPath == "__builtin_plane") {
                meshData = m_assetManager->getPlaneMesh();
            } else {
                meshData = m_assetManager->loadMesh(meshComp.meshPath);
            }

            if (!meshData || !meshData->loaded) continue;

            MeshBuffer* gpuMesh = getOrCreateMeshBuffer(meshComp.meshPath, *meshData);
            if (!gpuMesh || !gpuMesh->isValid()) continue;

            // If entity has a MaterialComponent, tint vertex color
            // (actual texture binding requires descriptor sets — color tint is immediate)
            glm::vec3 materialColor(1.0f);
            if (m_scene->hasComponent<MaterialComponent>(id)) {
                auto& matComp = m_scene->getComponent<MaterialComponent>(id);
                materialColor = matComp.albedoColor;
            }

            // Build model matrix
            glm::mat4 model = glm::mat4(1.0f);
            model = glm::translate(model, transform.position);
            model = glm::rotate(model, glm::radians(transform.rotation.x), glm::vec3(1,0,0));
            model = glm::rotate(model, glm::radians(transform.rotation.y), glm::vec3(0,1,0));
            model = glm::rotate(model, glm::radians(transform.rotation.z), glm::vec3(0,0,1));
            model = glm::scale(model, transform.scale);

            PushConstantData pc{};
            pc.mvp   = vp * model;
            pc.model = model;

            vkCmdPushConstants(commandBuffer, m_pipeline->getLayout(),
                VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(PushConstantData), &pc);

            gpuMesh->bind(commandBuffer);
            gpuMesh->draw(commandBuffer);
            drawCount++;
        }

        // Log when draw count changes
        static int s_lastDrawCount = -1;
        if (drawCount != s_lastDrawCount) {
            LOG_DEBUG("Rendering: " << drawCount << " mesh(es) from "
                      << m_scene->getAllEntities().size() << " entities");
            s_lastDrawCount = drawCount;
        }
    }

    // Render ImGui
    if (m_imguiBackend) {
        m_imguiBackend->render(commandBuffer);
    }

    vkCmdEndRenderPass(commandBuffer);

    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS)
        throw std::runtime_error("Failed to record command buffer!");
}

void Renderer::drawFrame() {
    VkDevice device = m_context->getDevice();

    vkWaitForFences(device, 1, &m_inFlightFences[m_currentFrame], VK_TRUE, UINT64_MAX);

    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(device, m_swapchain->getSwapchain(),
                                             UINT64_MAX,
                                             m_imageAvailableSemaphores[m_currentFrame],
                                             VK_NULL_HANDLE, &imageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) { recreateSwapchain(); return; }
    else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
        throw std::runtime_error("Failed to acquire swapchain image!");

    // Wait if a previous frame is using this image
    if (m_imagesInFlight[imageIndex] != VK_NULL_HANDLE) {
        vkWaitForFences(device, 1, &m_imagesInFlight[imageIndex], VK_TRUE, UINT64_MAX);
    }
    m_imagesInFlight[imageIndex] = m_inFlightFences[m_currentFrame];

    vkResetFences(device, 1, &m_inFlightFences[m_currentFrame]);
    vkResetCommandBuffer(m_commandBuffers[m_currentFrame], 0);
    recordCommandBuffer(m_commandBuffers[m_currentFrame], imageIndex);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    VkSemaphore waitSemaphores[]      = { m_imageAvailableSemaphores[m_currentFrame] };
    VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
    submitInfo.waitSemaphoreCount     = 1;
    submitInfo.pWaitSemaphores        = waitSemaphores;
    submitInfo.pWaitDstStageMask      = waitStages;
    submitInfo.commandBufferCount     = 1;
    submitInfo.pCommandBuffers        = &m_commandBuffers[m_currentFrame];
    VkSemaphore signalSemaphores[]    = { m_renderFinishedSemaphores[m_currentFrame] };
    submitInfo.signalSemaphoreCount   = 1;
    submitInfo.pSignalSemaphores      = signalSemaphores;

    if (vkQueueSubmit(m_context->getGraphicsQueue(), 1, &submitInfo, m_inFlightFences[m_currentFrame]) != VK_SUCCESS)
        throw std::runtime_error("Failed to submit draw command buffer!");

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores    = signalSemaphores;
    VkSwapchainKHR swapChains[]    = { m_swapchain->getSwapchain() };
    presentInfo.swapchainCount     = 1;
    presentInfo.pSwapchains        = swapChains;
    presentInfo.pImageIndices      = &imageIndex;

    result = vkQueuePresentKHR(m_context->getPresentQueue(), &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_window.wasResized()) {
        m_window.resetResizedFlag();
        recreateSwapchain();
    } else if (result != VK_SUCCESS)
        throw std::runtime_error("Failed to present swapchain image!");

    m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void Renderer::waitIdle() { vkDeviceWaitIdle(m_context->getDevice()); }

VkRenderPass Renderer::getRenderPass() const { return m_pipeline->getRenderPass(); }

uint32_t Renderer::getSwapchainImageCount() const {
    return static_cast<uint32_t>(m_swapchain->imageCount());
}

} // namespace Engine

