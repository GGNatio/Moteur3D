#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <memory>
#include <unordered_map>
#include <string>

namespace Engine {

class Window;
class VulkanContext;
class Swapchain;
class Pipeline;
class ImGuiBackend;
class MeshBuffer;
class EditorCamera;
class Scene;
class AssetManager;
struct MeshData;

class Renderer {
public:
    Renderer(Window& window);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void drawFrame();
    void waitIdle();

    // Set scene & camera for 3D rendering
    void setScene(Scene* scene) { m_scene = scene; }
    void setEditorCamera(EditorCamera* cam) { m_editorCamera = cam; }
    void setAssetManager(AssetManager* am) { m_assetManager = am; }

    /// Set the visible viewport rect (in pixels, from the central node)
    /// This ensures the 3D projection matches the ImGuizmo overlay
    void setViewportRect(float x, float y, float w, float h) {
        m_vpX = x; m_vpY = y; m_vpW = w; m_vpH = h;
    }

    VulkanContext& getVulkanContext() const { return *m_context; }
    VkRenderPass   getRenderPass()   const;
    uint32_t       getSwapchainImageCount() const;
    Window&        getWindow()       const { return m_window; }

    void setImGuiBackend(ImGuiBackend* backend) { m_imguiBackend = backend; }

    // Get or create a GPU mesh buffer from MeshData
    MeshBuffer* getOrCreateMeshBuffer(const std::string& key, const MeshData& data);

private:
    void createDepthResources();
    void createFramebuffers();
    void createCommandPool();
    void createCommandBuffers();
    void createSyncObjects();
    void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    void recreateSwapchain();
    void cleanupSwapchain();

    Window& m_window;

    std::unique_ptr<VulkanContext> m_context;
    std::unique_ptr<Swapchain>    m_swapchain;
    std::unique_ptr<Pipeline>     m_pipeline;

    ImGuiBackend*  m_imguiBackend  = nullptr;
    Scene*         m_scene         = nullptr;
    EditorCamera*  m_editorCamera  = nullptr;
    AssetManager*  m_assetManager  = nullptr;

    VkCommandPool                m_commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> m_commandBuffers;
    std::vector<VkFramebuffer>   m_framebuffers;

    // Depth buffer
    VkImage        m_depthImage       = VK_NULL_HANDLE;
    VkDeviceMemory m_depthImageMemory = VK_NULL_HANDLE;
    VkImageView    m_depthImageView   = VK_NULL_HANDLE;

    // GPU mesh cache
    std::unordered_map<std::string, std::unique_ptr<MeshBuffer>> m_meshBuffers;

    // Synchronization
    static constexpr int MAX_FRAMES_IN_FLIGHT = 2;
    std::vector<VkSemaphore> m_imageAvailableSemaphores;  // per frame in flight
    std::vector<VkSemaphore> m_renderFinishedSemaphores;  // per frame in flight
    std::vector<VkFence>     m_inFlightFences;            // per frame in flight
    std::vector<VkFence>     m_imagesInFlight;            // per swapchain image
    uint32_t m_currentFrame = 0;

    // Viewport rect (from editor central node)
    float m_vpX = 0, m_vpY = 0, m_vpW = 0, m_vpH = 0;
};

} // namespace Engine

