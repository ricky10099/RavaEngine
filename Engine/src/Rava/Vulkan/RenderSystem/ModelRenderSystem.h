#pragma once

#include "Rava/Vulkan/Pipeline.h"

namespace Vulkan {
class ModelRenderSystem {
   public:
	ModelRenderSystem(VkRenderPass renderPass, std::vector<VkDescriptorSetLayout> globalSetLayouts);
	~ModelRenderSystem();

	NO_COPY(ModelRenderSystem)

	void Render(FrameInfo& frameInfo, entt::registry& registry);

   private:
	void CreatePipelineLayout(std::vector<VkDescriptorSetLayout> globalSetLayout);
	void CreatePipeline(VkRenderPass renderPass);

	Unique<Pipeline> m_pipeline;
	VkPipelineLayout m_pipelineLayout;
};
}  // namespace Vulkan
