#include "ravapch.h"

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/ViewportImage.h"

namespace Vulkan {
ViewportImage::ViewportImage(VkRenderPass renderPass, VkFormat colorFormat, VkExtent2D extent)
	: m_extent{extent} {
	CreateColorResources(colorFormat);
	CreateDepthResources();
	CreateFramebuffer(renderPass);
}

ViewportImage::~ViewportImage() {
	VkDevice device = VKContext->GetLogicalDevice();
	vkDestroyFramebuffer(device, m_framebuffer, nullptr);

	vkDestroyImageView(device, m_depthImageView, nullptr);
	vkDestroyImage(device, m_depthImage, nullptr);
	vkFreeMemory(device, m_depthImageMemory, nullptr);

	vkDestroyImageView(device, m_textureView, nullptr);
	vkDestroyImageView(device, m_colorImageView, nullptr);
	vkDestroyImage(device, m_colorImage, nullptr);
	vkFreeMemory(device, m_colorImageMemory, nullptr);
}

void ViewportImage::CreateColorResources(VkFormat format) {
	CreateImage(
		m_extent.width,
		m_extent.height,
		format,
		VK_IMAGE_TILING_OPTIMAL,
		VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		m_colorImageMemory,
		m_colorImage
	);
	CreateImageView(m_colorImage, format, VK_IMAGE_ASPECT_COLOR_BIT, m_colorImageView);

	// The window ignores the alpha of the scene, but the GUI would blend with it.
	VkImageViewCreateInfo viewInfo           = {};
	viewInfo.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	viewInfo.image                           = m_colorImage;
	viewInfo.viewType                        = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format                          = format;
	viewInfo.components.a                    = VK_COMPONENT_SWIZZLE_ONE;
	viewInfo.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.baseMipLevel   = 0;
	viewInfo.subresourceRange.levelCount     = 1;
	viewInfo.subresourceRange.baseArrayLayer = 0;
	viewInfo.subresourceRange.layerCount     = 1;

	VkResult result = vkCreateImageView(VKContext->GetLogicalDevice(), &viewInfo, nullptr, &m_textureView);
	VK_CHECK(result, "Failed to create an Image View!");
}

void ViewportImage::CreateDepthResources() {
	VkFormat format = FindDepthFormat();
	CreateImage(
		m_extent.width,
		m_extent.height,
		format,
		VK_IMAGE_TILING_OPTIMAL,
		VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		m_depthImageMemory,
		m_depthImage
	);
	CreateImageView(m_depthImage, format, VK_IMAGE_ASPECT_DEPTH_BIT, m_depthImageView);
}

void ViewportImage::CreateFramebuffer(VkRenderPass renderPass) {
	std::array<VkImageView, 2> attachments = {m_colorImageView, m_depthImageView};

	VkFramebufferCreateInfo framebufferInfo = {};
	framebufferInfo.sType                   = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	framebufferInfo.renderPass              = renderPass;
	framebufferInfo.attachmentCount         = static_cast<u32>(attachments.size());
	framebufferInfo.pAttachments            = attachments.data();
	framebufferInfo.width                   = m_extent.width;
	framebufferInfo.height                  = m_extent.height;
	framebufferInfo.layers                  = 1;

	VkResult result = vkCreateFramebuffer(VKContext->GetLogicalDevice(), &framebufferInfo, nullptr, &m_framebuffer);
	VK_CHECK(result, "Failed to create a Framebuffer!")
}
}  // namespace Vulkan
