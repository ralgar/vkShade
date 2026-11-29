#pragma once

#include <vulkan/vulkan.h>

namespace vkShade
{
    struct SwapchainInfo
    {
        VkExtent2D      extent;
        VkFormat        format;
        VkFormat        linearFormat;
        VkFormat        srgbFormat;
        VkColorSpaceKHR colorSpace;
    };
} // namespace vkShade
