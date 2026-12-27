#pragma once

namespace Rava {
class Scene;

// Something that runs on top of the engine, such as the editor.
// Without a layer, the engine just plays the current scene in the whole window.
class EngineLayer {
   public:
	virtual ~EngineLayer() = default;

	virtual void Init(VkRenderPass renderPass, u32 imageCount) = 0;
	virtual void ViewportRecreated(VkImageView viewportImage)  = 0;  // the image with the scene, for the layer to show
	virtual void CanvasImageRecreated(VkImageView canvasImage) = 0;  // the image of the canvas view, the same
	virtual void SceneLoaded()                                 = 0;

	// every frame, in this order
	virtual void Update()                              = 0;  // after the scene is updated
	virtual void NewFrame()                            = 0;
	virtual void Organize(Scene* scene)                = 0;
	virtual void Render(VkCommandBuffer commandBuffer) = 0;
	virtual void RenderOtherWindows()                  = 0;  // after the frame is submitted
};
}  // namespace Rava
