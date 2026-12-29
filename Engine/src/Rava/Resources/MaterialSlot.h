#pragma once

#include "Rava/Resources/Material.h"
#include "Rava/Vulkan/VKUtils.h"

namespace Rava {
// What an entity changes of one material of its model. Everything that is not set is as in the model file.
class MaterialSlot {
   public:
	struct Picture {
		std::string filePath;
		Shared<Texture> texture;  // nullptr when it could not be loaded
	};

   public:
	glm::vec4 color{1.0f};  // multiplied with the color of the material. An alpha below 1 is transparent
	std::optional<float> roughness;  // from 0 to 1, not used when there is a picture for it. The same for metallic
	std::optional<float> metallic;

	void SetPicture(Material::TextureIndices index, const std::string& filePath);  // an empty path removes it
	const Picture& GetPicture(Material::TextureIndices index) const { return m_pictures[index]; }

	// modelMaterial with the changes, for the frame that is being recorded. The color is not in it, it is a push constant.
	const Material& GetMaterial(const Material& modelMaterial, int frameIndex);

   private:
	// one for each frame, because the GPU can still draw the last one
	struct FrameMaterials {
		std::array<Material, MAX_FRAMES_SYNC> materials;

		~FrameMaterials();
	};

	std::array<Picture, Material::NUM_TEXTURES> m_pictures;
	Unique<FrameMaterials> m_frameMaterials;  // nullptr while the one of the model can be used
};
}  // namespace Rava
