#pragma once

#include "Rava/Vulkan/Pipeline.h"

namespace Rava {
class UITexture;
struct UIImage;
}  // namespace Rava

namespace Vulkan {
// Draws the canvases on top of the scene.
class UIRenderSystem {
   public:
	UIRenderSystem(VkRenderPass renderPass);
	~UIRenderSystem();

	NO_COPY(UIRenderSystem)

	void Render(FrameInfo& frameInfo, entt::registry& registry, const VkExtent2D& screen);

   private:
	void CreatePipelineLayout();
	void CreatePipeline(VkRenderPass renderPass);

	void DrawImage(
		FrameInfo& frameInfo, const Rava::UIImage& image, const glm::vec2& canvasSize, const glm::mat4& canvasToClip
	);

	Unique<Pipeline> m_pipeline;
	VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
	Shared<Rava::UITexture> m_whiteTexture;  // for images without a file
};
}  // namespace Vulkan
