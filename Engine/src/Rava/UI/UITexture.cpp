#include "ravapch.h"

#include "Rava/Vulkan/Renderer.h"
#include "Rava/UI/UITexture.h"

namespace Rava {
Shared<UITexture> UITexture::Load(const std::string& filePath) {
	static std::unordered_map<std::string, Weak<UITexture>> s_loadedTextures;

	if (Shared<UITexture> texture = s_loadedTextures[filePath].lock()) {
		return texture;
	}

	Shared<UITexture> texture = std::make_shared<UITexture>();
	// The colors of the UI are written to the screen as they are in the file, without lighting and gamma.
	if (!texture->m_texture.Init(filePath, Texture::USE_UNORM, false)) {
		return nullptr;
	}
	texture->CreateDescriptorSet();
	s_loadedTextures[filePath] = texture;
	return texture;
}

Shared<UITexture> UITexture::CreateWhite() {
	constexpr u32 WHITE     = 0xffffffff;
	constexpr int NO_FILTER = 9728;  // GL_NEAREST

	Shared<UITexture> texture = std::make_shared<UITexture>();
	texture->m_texture.Init(1, 1, Texture::USE_UNORM, &WHITE, NO_FILTER, NO_FILTER);
	texture->CreateDescriptorSet();
	return texture;
}

Unique<Vulkan::DescriptorSetLayout> UITexture::CreateDescriptorSetLayout() {
	return Vulkan::DescriptorSetLayout::Builder()
		.AddBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.Build();
}

void UITexture::CreateDescriptorSet() {
	Unique<Vulkan::DescriptorSetLayout> layout = CreateDescriptorSetLayout();
	Vulkan::DescriptorWriter(*layout, *Vulkan::Renderer::s_descriptorPool)
		.WriteImage(0, &m_texture.GetDescriptorImageInfo())
		.Build(m_descriptorSet);
}

UITexture::~UITexture() {
	// the last frame may still use it
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
	if (m_descriptorSet != VK_NULL_HANDLE) {
		Vulkan::Renderer::s_descriptorPool->FreeDescriptors({m_descriptorSet});
	}
}
}  // namespace Rava
