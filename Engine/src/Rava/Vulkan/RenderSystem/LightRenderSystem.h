#pragma once

#include "Rava/Vulkan/Pipeline.h"

namespace Vulkan {
class LightRenderSystem {
   public:
	LightRenderSystem(VkRenderPass renderPass, VkDescriptorSetLayout globalSetLayout);
	~LightRenderSystem();

	NO_COPY(LightRenderSystem)

	void Update(FrameInfo& frameInfo, GlobalUbo& ubo, entt::registry& registry);
	void Render(FrameInfo& frameInfo, entt::registry& registry);

   private:
	void CreatePipelineLayout(VkDescriptorSetLayout globalSetLayout);
	void CreatePipeline(VkRenderPass renderPass);

	Unique<Pipeline> m_pipeline;
	VkPipelineLayout m_pipelineLayout;

	std::map<float, entt::entity> m_SortedLight;
};
}  // namespace Vulkan
