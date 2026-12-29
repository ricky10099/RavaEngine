#pragma once

#include "Rava/Vulkan/Pipeline.h"

namespace Vulkan {
class ModelRenderSystem {
   public:
	ModelRenderSystem(
		VkRenderPass renderPass, VkRenderPass shadowRenderPass, std::vector<VkDescriptorSetLayout> globalSetLayouts
	);
	~ModelRenderSystem();

	NO_COPY(ModelRenderSystem)

	void Render(FrameInfo& frameInfo, entt::registry& registry);
	// to the shadow map, with the light as the camera of the global descriptor set
	void RenderShadow(FrameInfo& frameInfo, entt::registry& registry);

   private:
	void CreatePipelineLayout(std::vector<VkDescriptorSetLayout> globalSetLayout);
	void CreatePipeline(VkRenderPass renderPass);
	void CreateShadowPipeline(VkRenderPass renderPass);
	void DrawModels(FrameInfo& frameInfo, entt::registry& registry);

	Unique<Pipeline> m_pipeline;
	Unique<Pipeline> m_shadowPipeline;
	VkPipelineLayout m_pipelineLayout;
};
}  // namespace Vulkan
