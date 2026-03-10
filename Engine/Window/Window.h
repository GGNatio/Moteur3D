#pragma once

#include <string>
#include <vulkan/vulkan.h>

struct GLFWwindow;

namespace Engine {

class Window {
public:
    Window(int width, int height, const char* title);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool shouldClose() const;
    void pollEvents();

    VkSurfaceKHR createSurface(VkInstance instance);

    GLFWwindow* getHandle() const { return m_window; }
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }

    // Get content scale factor (Retina: 2.0 on macOS)
    float getContentScaleX() const;
    float getContentScaleY() const;

    bool wasResized() const { return m_framebufferResized; }
    void resetResizedFlag() { m_framebufferResized = false; }

private:
    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

    GLFWwindow* m_window = nullptr;
    int m_width;
    int m_height;
    bool m_framebufferResized = false;
};

} // namespace Engine

