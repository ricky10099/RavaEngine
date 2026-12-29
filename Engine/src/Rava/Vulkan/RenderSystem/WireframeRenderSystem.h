#pragma once

#include "Rava/Vulkan/Pipeline.h"
#include "Rava/Vulkan/Buffer.h"
#include "Rava/Navigation/NavigationGrid.h"

namespace Vulkan {
// Draws the colliders of the physics, the bones of the models and the navigation grid as lines.
class WireframeRenderSystem {
   public:
	WireframeRenderSystem(VkRenderPass renderPass, VkDescriptorSetLayout globalSetLayout);
	~WireframeRenderSystem();

	NO_COPY(WireframeRenderSystem)

	// navigation is nullptr when it is not shown
	void Render(
		FrameInfo& frameInfo,
		entt::registry& registry,
		bool showCollider,
		bool showBone,
		const Rava::NavigationGrid* navigation
	);

   private:
	// Lines that are drawn together. Every two points are a line.
	struct LineBatch {
		glm::mat4 modelMatrix{1.0f};
		glm::vec4 color{1.0f};
		u32 firstPoint = 0;
		u32 pointCount = 0;
		bool isBone    = false;
	};

	void CreatePipelineLayout(VkDescriptorSetLayout globalSetLayout);
	void CreatePipelines(VkRenderPass renderPass);

	void AddColliders(entt::registry& registry);
	void AddBones(entt::registry& registry);
	void AddNavigation(const Rava::NavigationGrid& navigation);
	void UploadPoints(int frameIndex);
	void DrawBatch(FrameInfo& frameInfo, const LineBatch& batch, float alpha);

	Unique<Pipeline> m_pipeline;         // hidden by the models in front
	Unique<Pipeline> m_overlayPipeline;  // on top of everything
	VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;

	// of the current frame
	std::vector<glm::vec3> m_points;
	std::vector<LineBatch> m_batches;

	std::vector<Unique<Buffer>> m_vertexBuffers{MAX_FRAMES_SYNC};
};
}  // namespace Vulkan
