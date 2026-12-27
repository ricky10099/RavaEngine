#pragma once

#include "Rava/Resources/Skeleton.h"
#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/Buffer.h"

namespace Rava {
// Where the bones of one entity are. Entities with the same file share the model, so each has its own copy of the bones.
class ModelPose {
   public:
	ModelPose(const Skeleton& skeleton);
	~ModelPose();

	NO_COPY(ModelPose)

	// Copies the bones to the GPU, for the frame that is being recorded.
	void Upload(int frameIndex);
	VkDescriptorSet GetDescriptorSet(int frameIndex) const { return m_descriptorSets[frameIndex]; }

	Skeleton skeleton;

   private:
	// one for each frame, because the GPU can still draw the last one
	std::array<Unique<Vulkan::Buffer>, MAX_FRAMES_SYNC> m_buffers;
	std::array<VkDescriptorSet, MAX_FRAMES_SYNC> m_descriptorSets{};
};
}  // namespace Rava
