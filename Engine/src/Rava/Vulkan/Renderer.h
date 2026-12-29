#pragma once

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/SwapChain.h"
#include "Rava/Vulkan/RenderPass.h"
#include "Rava/Vulkan/ViewportImage.h"
#include "Rava/Vulkan/ShadowMap.h"
#include "Rava/Vulkan/Descriptor.h"
#include "Rava/Vulkan/RenderSystem/LightRenderSystem.h"
#include "Rava/Vulkan/RenderSystem/ModelRenderSystem.h"
#include "Rava/Vulkan/RenderSystem/ModelAnimationSystem.h"
#include "Rava/Vulkan/RenderSystem/WireframeRenderSystem.h"
#include "Rava/Vulkan/RenderSystem/GridRenderSystem.h"
#include "Rava/Vulkan/RenderSystem/UIRenderSystem.h"
#include "Rava/Vulkan/Buffer.h"
#include "Rava/Scene/Camera.h"
#include "Rava/Core/EngineLayer.h"
#include "Rava/Scene/Scene.h"


namespace Vulkan {
// Drawn on top of the scene to help editing it, so all of it is off in the game.
struct OverlaySetting {
	bool showGrid       = false;
	bool showCollider   = false;
	bool showBone       = false;
	bool showNavigation = false;
};

// A canvas that is drawn to its own image, for the editor to show it in a panel.
struct CanvasView {
	const Rava::Component::Canvas* canvas = nullptr;  // nullptr when it is not shown
	glm::vec2 position{0.0f};                         // of the top left of the canvas in the image, in pixels
	float scale = 1.0f;                               // from units of the canvas to pixels
};

class Renderer {
   public:
	static std::unique_ptr<DescriptorPool> s_descriptorPool;

   public:
	Renderer(Rava::Window* window);
	~Renderer();

	NO_COPY(Renderer)

	void Init();
	void AttachLayer(Rava::EngineLayer* layer);
	void SetViewportSize(u32 width, u32 height);  // only with a layer
	void SetCanvasImageSize(u32 width, u32 height);
	void BeginFrame();
	void EndFrame();
	void Begin3DRenderPass();
	void BeginGUIRenderPass();
	void EndRenderPass() const;

	void UpdateAnimations(entt::registry& registry);

	void RenderpassEntities(entt::registry& registry, Rava::Camera& camera);
	void RenderEntities(Rava::Scene* scene);
	void RenderEnv(entt::registry& registry);
	void RenderOverlay(Rava::Scene* scene, const OverlaySetting& setting);
	// of the game, RenderpassGUI is for the layer
	void RenderUI(entt::registry& registry, const Rava::Camera& camera, bool showScreenSpace);
	void RenderpassGUI(const CanvasView& canvasView);
	void EndScene();

	int GetFrameIndex() const;
	VkCommandBuffer GetCurrentCommandBuffer() const;
	std::shared_ptr<RenderPass> GetRenderPass() { return m_renderPass; }
	u32 GetImageCount() { return static_cast<u32>(m_swapChain->ImageCount()); }
	u32 GetFrameCounter() const { return m_frameCounter; }
	// of the scene, which is not in the whole window when there is a layer
	float GetAspectRatio() const {
		return m_viewportImage ? m_viewportImage->ExtentAspectRatio() : m_swapChain->ExtentAspectRatio();
	}
	VkExtent2D GetSceneExtent() const {
		return m_viewportImage ? m_viewportImage->GetExtent() : m_swapChain->GetSwapChainExtent();
	}
	u32 GetContextWidth() const { return m_swapChain->Width(); }
	u32 GetContextHeight() const { return m_swapChain->Height(); }
	bool FrameInProgress() const { return m_frameInProgress; }

   private:
	Rava::Window* m_ravaWindow;
	std::unique_ptr<SwapChain> m_swapChain;

	std::shared_ptr<RenderPass> m_renderPass;
	std::unique_ptr<ViewportImage> m_viewportImage;  // only with a layer
	std::unique_ptr<ViewportImage> m_canvasImage;
	std::unique_ptr<ShadowMap> m_shadowMap;
	std::unique_ptr<ModelRenderSystem> m_modelRenderSystem;
	std::unique_ptr<ModelAnimationSystem> m_modelAnimationSystem;
	std::unique_ptr<LightRenderSystem> m_lightRenderSystem;
	std::unique_ptr<WireframeRenderSystem> m_wireframeRenderSystem;
	std::unique_ptr<GridRenderSystem> m_gridRenderSystem;
	std::unique_ptr<UIRenderSystem> m_uiRenderSystem;
	// for m_canvasImage, with its own glyphs because both are drawn in the same frame in other sizes
	std::unique_ptr<UIRenderSystem> m_canvasRenderSystem;

	std::vector<VkCommandBuffer> m_commandBuffers;
	VkCommandBuffer m_currentCommandBuffer = VK_NULL_HANDLE;
	std::unique_ptr<DescriptorSetLayout> m_globalDescriptorSetLayout;

	u32 m_currentImageIndex;
	int m_currentFrameIndex;
	u32 m_frameCounter;
	bool m_frameInProgress;
	FrameInfo m_frameInfo{};

	std::vector<VkDescriptorSet> m_globalDescriptorSets{MAX_FRAMES_SYNC};
	std::vector<std::unique_ptr<Buffer>> m_uniformBuffers{MAX_FRAMES_SYNC};
	// the same for the shadow map, where the light is the camera
	std::vector<VkDescriptorSet> m_shadowDescriptorSets{MAX_FRAMES_SYNC};
	std::vector<std::unique_ptr<Buffer>> m_shadowUniformBuffers{MAX_FRAMES_SYNC};

	Rava::EngineLayer* m_layer = nullptr;

	private:
	void BeginRenderPass(VkRenderPass renderPass, VkFramebuffer framebuffer, VkExtent2D extent, const glm::vec4& color);
	void RenderShadowMap(entt::registry& registry, const GlobalUbo& ubo);
	void WriteShadowMapDescriptors();
	void CreateCommandBuffers();
	void FreeCommandBuffers();
	void RecreateSwapChain();
	void RecreateRenderpass();
	void Recreate();
};
}  // namespace Vulkan