#pragma once

namespace Rava {
class Scene;

// Something that runs on top of the engine, such as the editor.
// Without a layer, the engine just plays the current scene.
class EngineLayer {
   public:
	virtual ~EngineLayer() = default;

	virtual void Init(VkRenderPass renderPass, const std::vector<VkImageView>& swapChainImages) = 0;
	virtual void SwapChainRecreated(const std::vector<VkImageView>& swapChainImages)            = 0;
	virtual void SceneLoaded()                                                                  = 0;

	// every frame, in this order
	virtual void Update()                              = 0;  // after the scene is updated
	virtual void NewFrame()                            = 0;
	virtual void Organize(Scene* scene)                = 0;
	virtual void Render(VkCommandBuffer commandBuffer) = 0;
};
}  // namespace Rava
