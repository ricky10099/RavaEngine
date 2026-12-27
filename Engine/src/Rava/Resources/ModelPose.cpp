#include "ravapch.h"

#include "Rava/Resources/ModelPose.h"
#include "Rava/Vulkan/Descriptor.h"
#include "Rava/Vulkan/Renderer.h"

namespace Rava {
ModelPose::ModelPose(const Skeleton& skeleton)
	: skeleton(skeleton) {
	const Unique<Vulkan::DescriptorSetLayout> layout =
		Vulkan::DescriptorSetLayout::Builder()
			.AddBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_VERTEX_BIT)
			.Build();

	for (int i = 0; i < MAX_FRAMES_SYNC; ++i) {
		m_buffers[i] = std::make_unique<Vulkan::Buffer>(skeleton.skeletonUbo.jointsMatrices.size() * sizeof(glm::mat4));
		m_buffers[i]->Map();

		VkDescriptorBufferInfo bufferInfo = m_buffers[i]->DescriptorInfo();
		Vulkan::DescriptorWriter(*layout, *Vulkan::Renderer::s_descriptorPool)
			.WriteBuffer(0, &bufferInfo)
			.Build(m_descriptorSets[i]);
	}
}

ModelPose::~ModelPose() {
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
	Vulkan::Renderer::s_descriptorPool->FreeDescriptors({m_descriptorSets.begin(), m_descriptorSets.end()});
}

void ModelPose::Upload(int frameIndex) {
	m_buffers[frameIndex]->WriteToBuffer(skeleton.skeletonUbo.jointsMatrices.data());
	m_buffers[frameIndex]->Flush();
}
}  // namespace Rava
