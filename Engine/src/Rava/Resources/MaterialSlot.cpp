#include "ravapch.h"

#include "Rava/Resources/MaterialSlot.h"
#include "Rava/Vulkan/MaterialDescriptor.h"

namespace Rava {
MaterialSlot::FrameMaterials::~FrameMaterials() {
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
}

void MaterialSlot::SetPicture(Material::TextureIndices index, const std::string& filePath) {
	m_pictures[index].filePath = filePath;
	m_pictures[index].texture  = filePath.empty() ? nullptr : Texture::Load(filePath, Material::IsSRGB(index));
}

const Material& MaterialSlot::GetMaterial(const Material& modelMaterial, int frameIndex) {
	const bool hasPicture = std::ranges::any_of(m_pictures, [](const Picture& picture) { return picture.texture != nullptr; });
	if (!hasPicture && !roughness && !metallic) {
		m_frameMaterials.reset();
		return modelMaterial;
	}

	Material::PBRMaterial pbrMaterial   = modelMaterial.pbrMaterial;
	Material::MaterialTextures textures = modelMaterial.materialTextures;
	if (roughness) {
		pbrMaterial.roughness = *roughness;
		pbrMaterial.features &= ~Material::HAS_ROUGHNESS_MAP;
	}
	if (metallic) {
		pbrMaterial.metallic = *metallic;
		pbrMaterial.features &= ~Material::HAS_METALLIC_MAP;
	}

	constexpr std::array<u32, Material::NUM_TEXTURES> FEATURES{
		Material::HAS_DIFFUSE_MAP,
		Material::HAS_NORMAL_MAP,
		Material::HAS_ROUGHNESS_MAP,
		Material::HAS_METALLIC_MAP,
		Material::HAS_ROUGHNESS_METALLIC_MAP,
		Material::HAS_EMISSIVE_MAP
	};
	for (int i = 0; i < Material::NUM_TEXTURES; ++i) {
		if (m_pictures[i].texture) {
			textures[i] = m_pictures[i].texture;
			pbrMaterial.features |= FEATURES[i];
		}
	}
	// the colors of the file belong to its own pictures
	if (m_pictures[Material::DIFFUSE_MAP_INDEX].texture) {
		pbrMaterial.diffuseColor = glm::vec4(1.0f);
	}
	if (m_pictures[Material::EMISSIVE_MAP_INDEX].texture) {
		pbrMaterial.emissiveColor    = glm::vec3(1.0f);
		pbrMaterial.emissiveStrength = 1.0f;
	}

	if (!m_frameMaterials) {
		m_frameMaterials = std::make_unique<FrameMaterials>();
	}
	Material& material   = m_frameMaterials->materials[frameIndex];
	material.pbrMaterial = pbrMaterial;
	if (!material.materialDescriptor || material.materialTextures != textures) {
		// the GPU has finished the last frame with this index, so it does not use the old one any more
		material.materialTextures   = textures;
		material.materialDescriptor = std::make_shared<Vulkan::MaterialDescriptor>(material, material.materialTextures);
	}
	material.materialBuffer->WriteToBuffer(&material.pbrMaterial);
	material.materialBuffer->Flush();
	return material;
}
}  // namespace Rava
