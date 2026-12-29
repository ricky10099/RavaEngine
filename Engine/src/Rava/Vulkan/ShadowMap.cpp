#include "ravapch.h"

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/ShadowMap.h"

namespace Vulkan {
ShadowMap::ShadowMap() {
	m_format = FindSupportedFormat(
		{VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM},
		VK_IMAGE_TILING_OPTIMAL,
		VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT
			| VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT
	);
	CreateRenderPass();
	CreateSampler();
}

ShadowMap::~ShadowMap() {
	DestroyImageResources();
	vkDestroySampler(VKContext->GetLogicalDevice(), m_sampler, nullptr);
	vkDestroyRenderPass(VKContext->GetLogicalDevice(), m_renderPass, nullptr);
}

bool ShadowMap::SetResolution(u32 resolution) {
	m_enable = resolution > 0;

	// the shader still has an image without shadows, so keep the smallest one
	const auto& limits = VKContext->properties.limits;
	resolution         = glm::clamp(resolution, 1u, glm::min(limits.maxImageDimension2D, limits.maxFramebufferWidth));
	if (resolution == m_resolution) {
		return false;
	}

	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
	DestroyImageResources();
	m_resolution = resolution;
	CreateImageResources();
	return true;
}

void ShadowMap::Update(GlobalUbo& ubo) const {
	ubo.shadowDistance = 0.0f;

	const glm::vec3 direction = ubo.directionalLight.direction;
	if (!m_enable || ubo.directionalLight.color.w <= 0.0f || glm::length(direction) == 0.0f) {
		return;
	}

	// A corner of the picture, as near and as far as the camera sees. x and y are the same for the other corners.
	const glm::mat4 inverseProjection = glm::inverse(ubo.projection);
	glm::vec4 nearCorner              = inverseProjection * glm::vec4(1.0f, 1.0f, 0.0f, 1.0f);
	glm::vec4 farCorner               = inverseProjection * glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
	nearCorner /= nearCorner.w;
	farCorner /= farCorner.w;

	const float nearDepth = -nearCorner.z;
	const float farDepth  = glm::min(-farCorner.z, SHADOW_DISTANCE);
	if (farDepth <= nearDepth) {
		return;
	}
	farCorner = glm::mix(nearCorner, farCorner, (farDepth - nearDepth) / (nearCorner.z - farCorner.z));

	// The smallest sphere around what the camera sees. Its size stays the same while the camera turns, as a box would not.
	const float nearSquare  = nearCorner.x * nearCorner.x + nearCorner.y * nearCorner.y;
	const float farSquare   = farCorner.x * farCorner.x + farCorner.y * farCorner.y;
	const float centerDepth = glm::clamp(
		(farDepth + nearDepth + (farSquare - nearSquare) / (farDepth - nearDepth)) * 0.5f, nearDepth, farDepth
	);
	const float radius = glm::sqrt(glm::max(
		farSquare + (farDepth - centerDepth) * (farDepth - centerDepth),
		nearSquare + (nearDepth - centerDepth) * (nearDepth - centerDepth)
	));

	const glm::vec3 forward  = glm::normalize(direction);
	const glm::vec3 up       = glm::abs(forward.y) > 0.99f ? glm::vec3{0.0f, 0.0f, 1.0f} : glm::vec3{0.0f, 1.0f, 0.0f};
	const glm::mat4 rotation = glm::lookAt(glm::vec3{0.0f}, forward, up);
	const float texelSize    = 2.0f * radius / static_cast<float>(m_resolution);

	// only move by whole texels, or the edges of the shadows would flicker while the camera moves
	glm::vec3 center = rotation * ubo.inverseView * glm::vec4(0.0f, 0.0f, -centerDepth, 1.0f);
	center.x         = glm::floor(center.x / texelSize) * texelSize;
	center.y         = glm::floor(center.y / texelSize) * texelSize;

	ubo.lightMatrix = glm::ortho(
						  center.x - radius,
						  center.x + radius,
						  center.y - radius,
						  center.y + radius,
						  -center.z - radius - CASTER_DISTANCE,
						  -center.z + radius
					  )
					* rotation;
	ubo.shadowTexelSize = texelSize;
	ubo.shadowDistance  = SHADOW_DISTANCE;
}

void ShadowMap::Begin(VkCommandBuffer commandBuffer) const {
	const VkExtent2D extent{m_resolution, m_resolution};

	VkClearValue clearValue{};
	clearValue.depthStencil = {1.0f, 0};

	VkRenderPassBeginInfo renderPassInfo{};
	renderPassInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassInfo.renderPass        = m_renderPass;
	renderPassInfo.framebuffer       = m_framebuffer;
	renderPassInfo.renderArea.extent = extent;
	renderPassInfo.clearValueCount   = 1;
	renderPassInfo.pClearValues      = &clearValue;
	vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

	VkViewport viewport{};
	viewport.width    = static_cast<float>(extent.width);
	viewport.height   = static_cast<float>(extent.height);
	viewport.maxDepth = 1.0f;
	VkRect2D scissor{
		{0, 0},
        extent
	};
	vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
	vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
}

void ShadowMap::End(VkCommandBuffer commandBuffer) const {
	vkCmdEndRenderPass(commandBuffer);
}

void ShadowMap::CreateRenderPass() {
	VkAttachmentDescription depthAttachment{};
	depthAttachment.format         = m_format;
	depthAttachment.samples        = VK_SAMPLE_COUNT_1_BIT;
	depthAttachment.loadOp         = VK_ATTACHMENT_LOAD_OP_CLEAR;
	depthAttachment.storeOp        = VK_ATTACHMENT_STORE_OP_STORE;
	depthAttachment.stencilLoadOp  = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	depthAttachment.initialLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
	depthAttachment.finalLayout    = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

	VkAttachmentReference depthAttachmentRef{};
	depthAttachmentRef.attachment = 0;
	depthAttachmentRef.layout     = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	VkSubpassDescription subpass{};
	subpass.pipelineBindPoint       = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.pDepthStencilAttachment = &depthAttachmentRef;

	std::array<VkSubpassDependency, 2> dependencies{};
	// the frame before this one still reads the same image
	dependencies[0].srcSubpass    = VK_SUBPASS_EXTERNAL;
	dependencies[0].dstSubpass    = 0;
	dependencies[0].srcStageMask  = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	dependencies[0].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	dependencies[0].dstStageMask  = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	dependencies[0].dstAccessMask =
		VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

	// the 3D render pass reads it
	dependencies[1].srcSubpass    = 0;
	dependencies[1].dstSubpass    = VK_SUBPASS_EXTERNAL;
	dependencies[1].srcStageMask  = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	dependencies[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	dependencies[1].dstStageMask  = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
	dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

	VkRenderPassCreateInfo renderPassInfo{};
	renderPassInfo.sType           = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
	renderPassInfo.attachmentCount = 1;
	renderPassInfo.pAttachments    = &depthAttachment;
	renderPassInfo.subpassCount    = 1;
	renderPassInfo.pSubpasses      = &subpass;
	renderPassInfo.dependencyCount = static_cast<u32>(dependencies.size());
	renderPassInfo.pDependencies   = dependencies.data();

	VkResult result = vkCreateRenderPass(VKContext->GetLogicalDevice(), &renderPassInfo, nullptr, &m_renderPass);
	VK_CHECK(result, "Failed to create the Render Pass of the shadow map!");
}

void ShadowMap::CreateSampler() {
	VkSamplerCreateInfo samplerInfo{};
	samplerInfo.sType        = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	samplerInfo.magFilter    = VK_FILTER_LINEAR;
	samplerInfo.minFilter    = VK_FILTER_LINEAR;
	samplerInfo.mipmapMode   = VK_SAMPLER_MIPMAP_MODE_NEAREST;
	samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	samplerInfo.borderColor  = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;  // no shadow outside of the image
	// the sampler returns how much is not behind the depth in the image, instead of that depth
	samplerInfo.compareEnable = VK_TRUE;
	samplerInfo.compareOp     = VK_COMPARE_OP_LESS_OR_EQUAL;

	VkResult result = vkCreateSampler(VKContext->GetLogicalDevice(), &samplerInfo, nullptr, &m_sampler);
	VK_CHECK(result, "Failed to create the Sampler of the shadow map!");
}

void ShadowMap::CreateImageResources() {
	CreateImage(
		m_resolution,
		m_resolution,
		m_format,
		VK_IMAGE_TILING_OPTIMAL,
		VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		m_imageMemory,
		m_image
	);
	CreateImageView(m_image, m_format, VK_IMAGE_ASPECT_DEPTH_BIT, m_imageView);

	VkFramebufferCreateInfo framebufferInfo{};
	framebufferInfo.sType           = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	framebufferInfo.renderPass      = m_renderPass;
	framebufferInfo.attachmentCount = 1;
	framebufferInfo.pAttachments    = &m_imageView;
	framebufferInfo.width           = m_resolution;
	framebufferInfo.height          = m_resolution;
	framebufferInfo.layers          = 1;

	VkResult result = vkCreateFramebuffer(VKContext->GetLogicalDevice(), &framebufferInfo, nullptr, &m_framebuffer);
	VK_CHECK(result, "Failed to create the Framebuffer of the shadow map!");
}

void ShadowMap::DestroyImageResources() {
	VkDevice device = VKContext->GetLogicalDevice();
	vkDestroyFramebuffer(device, m_framebuffer, nullptr);
	vkDestroyImageView(device, m_imageView, nullptr);
	vkDestroyImage(device, m_image, nullptr);
	vkFreeMemory(device, m_imageMemory, nullptr);
}
}  // namespace Vulkan
