#pragma once

namespace Vulkan {
// The depth of the scene as the directional light sees it. What is behind that depth is in shadow.
class ShadowMap {
   public:
	ShadowMap();
	~ShadowMap();

	NO_COPY(ShadowMap)

	// Returns true when the image is another one, so that the descriptor sets need it. 0 is for no shadows.
	bool SetResolution(u32 resolution);
	// Fits the shadow map to what the camera of the ubo sees, and writes how to use it to the ubo.
	void Update(GlobalUbo& ubo) const;
	void Begin(VkCommandBuffer commandBuffer) const;
	void End(VkCommandBuffer commandBuffer) const;

	VkRenderPass GetRenderPass() const { return m_renderPass; }
	u32 GetResolution() const { return m_resolution; }
	VkDescriptorImageInfo GetDescriptorImageInfo() const {
		return {m_sampler, m_imageView, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
	}

   private:
	static constexpr float SHADOW_DISTANCE = 50.0f;   // from the camera
	static constexpr float CASTER_DISTANCE = 100.0f;  // how far towards the light a model can be to have a shadow there

	bool m_enable    = false;
	u32 m_resolution = 0;
	VkFormat m_format;

	VkImage m_image              = VK_NULL_HANDLE;
	VkDeviceMemory m_imageMemory = VK_NULL_HANDLE;
	VkImageView m_imageView      = VK_NULL_HANDLE;
	VkFramebuffer m_framebuffer  = VK_NULL_HANDLE;
	VkRenderPass m_renderPass    = VK_NULL_HANDLE;
	VkSampler m_sampler          = VK_NULL_HANDLE;

   private:
	void CreateRenderPass();
	void CreateSampler();
	void CreateImageResources();
	void DestroyImageResources();
};
}  // namespace Vulkan
