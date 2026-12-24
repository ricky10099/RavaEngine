#pragma once

#include "Rava/Vulkan/Pipeline.h"

namespace Vulkan {
class ModelAnimationSystem {
   public:
	ModelAnimationSystem(VkRenderPass renderPass, std::vector<VkDescriptorSetLayout>& globalSetLayouts);
	~ModelAnimationSystem();

	NO_COPY(ModelAnimationSystem)

	void Render(FrameInfo& frameInfo, entt::registry& registry);

   private:
	void CreatePipelineLayout(std::vector<VkDescriptorSetLayout>& globalSetLayout);
	void CreatePipeline(VkRenderPass renderPass);

	Unique<Pipeline> m_pipeline;
	VkPipelineLayout m_pipelineLayout;
};
}  // namespace Vulkan
