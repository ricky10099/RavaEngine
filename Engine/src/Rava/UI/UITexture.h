#pragma once

#include "Rava/Resources/Texture.h"

namespace Vulkan {
class DescriptorSetLayout;
}

namespace Rava {
// A picture that UIRenderSystem can draw.
class UITexture {
   public:
	// nullptr when the file could not be loaded. Images with the same file share the texture.
	static Shared<UITexture> Load(const std::string& filePath);
	static Shared<UITexture> Create(u32 width, u32 height, const u32* colors);  // 0xAABBGGRR

	static Unique<Vulkan::DescriptorSetLayout> CreateDescriptorSetLayout();

	UITexture() = default;
	~UITexture();

	NO_COPY(UITexture)

	const VkDescriptorSet& GetDescriptorSet() const { return m_descriptorSet; }
	glm::vec2 GetSize() const { return {m_texture.GetWidth(), m_texture.GetHeight()}; }

   private:
	void CreateDescriptorSet();

	Texture m_texture{false, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
	VkDescriptorSet m_descriptorSet = VK_NULL_HANDLE;
};
}  // namespace Rava
