#pragma once

#include "Framework/Resources/Materials.h"

namespace Vulkan {
class MaterialDescriptor {
   public:
	MaterialDescriptor(Rava::Material& material, Rava::Material::MaterialTextures& textures);
	virtual ~MaterialDescriptor();

	NO_COPY(MaterialDescriptor)

   public:
	const VkDescriptorSet& GetDescriptorSet() const { return m_descriptorSet; }

   private:
	VkDescriptorSet m_descriptorSet = VK_NULL_HANDLE;
};
}  // namespace Vulkan