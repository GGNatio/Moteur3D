#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <string>

namespace Engine {

VkShaderModule createShaderModule(VkDevice device, const std::string& filepath);

} // namespace Engine

