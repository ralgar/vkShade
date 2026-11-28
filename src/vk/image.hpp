#pragma once

#include <functional>
#include <optional>
#include <string>

#include <vk_mem_alloc.h>
#include <vulkan/vulkan_core.h>

#include "object.hpp"

namespace reshadefx
{
    struct texture;
    enum class texture_format : uint8_t;
}

namespace vkShade
{
    class VulkanImage : public VulkanObject
    {
    public:
        // Owning constructor: creates or loads an image according to info struct
        VulkanImage(VulkanDevice& device, const reshadefx::texture& info);

        // Owning constructor: creates image + view
        VulkanImage(VulkanDevice& device, VkExtent2D size, VkFormat format, VkImageUsageFlags usageFlags);

        // Non-owning constructor: wraps existing image + creates its own view
        VulkanImage(VulkanDevice& device, VkImage image, VkExtent2D size, VkFormat format);

        ~VulkanImage() override;

        // Blit mip 0 of this image into mip 0 of destination, scaling if the sizes differ.
        void blit(VkCommandBuffer cmd, VulkanImage& destination);

        // Regenerate all levels below mip 0
        void generate_mipmaps(VkCommandBuffer cmd);

        // Transition the image from its current layout into a new layout
        void transition_layout(VkCommandBuffer cmd, VkImageLayout newLayout);

        // Getters for handles
        const VkImage& image() const { return m_image; }
        const VkFormat format() const { return m_format; }  // Image's native format
        const VkFormat view_format(bool srgb) const { return srgb ? m_srgbFormat : m_linearFormat; }
        const VkExtent3D extent() const { return m_extent; }

        // Effects choose the encoding per sampler (SRGBTexture) and per pass (SRGBWriteEnable).
        // Images without an sRGB pair return native format views for both.
        const VkImageView& all_mips_view(bool srgb) const { return m_allMipsViews[srgb]; }  // For sampling
        const VkImageView& base_mip_view(bool srgb) const { return m_baseMipViews[srgb]; }  // For attachments

        // For vkShade's own rendering only. Effect code must use the effect's sRGB flags.
        bool is_srgb() const { return m_format != m_linearFormat; }  // Is the native format sRGB?

    private:
        // Delegation target, so the destructor runs if a delegating constructor throws.
        explicit VulkanImage(VulkanDevice& device) : VulkanObject(device) {}

        bool               m_owning = true;
        VkExtent3D         m_extent {0, 0, 0};
        VkImage            m_image = VK_NULL_HANDLE;
        VkImageUsageFlags  m_usageFlags = 0;
        VkImageAspectFlags m_aspectFlags = VK_IMAGE_ASPECT_COLOR_BIT;
        VmaAllocation      m_allocation = VK_NULL_HANDLE;
        VkImageLayout      m_currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        uint32_t           m_mipLevels = 1;

        // m_format is the image's native format, and always matches one of the other two.
        // All three are equal if there's no sRGB pair.
        VkFormat m_format = VK_FORMAT_UNDEFINED;
        VkFormat m_linearFormat = VK_FORMAT_UNDEFINED;
        VkFormat m_srgbFormat = VK_FORMAT_UNDEFINED;

        std::array<VkImageView, 2> m_allMipsViews {};
        std::array<VkImageView, 2> m_baseMipViews {};

        // Filter for mip generation, empty if this image has no mips or can't blit them.
        std::optional<VkFilter> m_mipFilter;

        void clear_to_zero();
        void create_image();
        void create_image_view();

        void immediate_submit(const std::function<void(VkCommandBuffer cmd)>& function);

        void load_from_file(const std::string& filePath);

        void upload(const void* data, size_t size);

        static VkFormat convert_format(reshadefx::texture_format format);
    };
} // namespace vkShade
