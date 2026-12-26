#pragma once

#include "Rava/Vulkan/Pipeline.h"

namespace Vulkan {
// Draws the grid of the editor on the ground (y = 0): a line every meter, a brighter one every 10 meters,
// the x axis in red and the z axis in blue.
class GridRenderSystem {
   public:
	GridRenderSystem(VkRenderPass renderPass, VkDescriptorSetLayout globalSetLayout);
	~GridRenderSystem();

	NO_COPY(GridRenderSystem)

	void Render(FrameInfo& frameInfo);

   private:
	void CreatePipelineLayout(VkDescriptorSetLayout globalSetLayout);
	void CreatePipeline(VkRenderPass renderPass);

	Unique<Pipeline> m_pipeline;
	VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
};
}  // namespace Vulkan
