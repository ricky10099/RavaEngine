#pragma once

namespace Vulkan {
// An image that the 3D render pass draws to instead of the window, so that the editor can show it in a panel.
class ViewportImage {
   public:
	ViewportImage(VkRenderPass renderPass, VkFormat colorFormat, VkExtent2D extent);
	~ViewportImage();

	NO_COPY(ViewportImage)

	VkFramebuffer GetFramebuffer() const { return m_framebuffer; }
	VkImageView GetTextureView() const { return m_textureView; }
	VkExtent2D GetExtent() const { return m_extent; }
	float ExtentAspectRatio() const { return static_cast<float>(m_extent.width) / static_cast<float>(m_extent.height); }

   private:
	VkExtent2D m_extent;

	VkImage m_colorImage              = VK_NULL_HANDLE;
	VkDeviceMemory m_colorImageMemory = VK_NULL_HANDLE;
	VkImageView m_colorImageView      = VK_NULL_HANDLE;
	VkImageView m_textureView         = VK_NULL_HANDLE;  // to show the image, without its alpha

	VkImage m_depthImage              = VK_NULL_HANDLE;
	VkDeviceMemory m_depthImageMemory = VK_NULL_HANDLE;
	VkImageView m_depthImageView      = VK_NULL_HANDLE;

	VkFramebuffer m_framebuffer = VK_NULL_HANDLE;

   private:
	void CreateColorResources(VkFormat format);
	void CreateDepthResources();
	void CreateFramebuffer(VkRenderPass renderPass);
};
}  // namespace Vulkan
