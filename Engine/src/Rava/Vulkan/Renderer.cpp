#include "ravapch.h"

#include "Rava/Core/Engine.h"
#include "Rava/Vulkan/Renderer.h"
#include "Rava/Resources/Texture.h"
#include "Rava/Resources/Skeleton.h"
#include "Rava/Scene/Components.h"

std::shared_ptr<Rava::Texture> g_TextureAtlas;
std::shared_ptr<Rava::Texture> g_TextureFontAtlas;
std::shared_ptr<Rava::Texture> g_DefaultTexture;

namespace Vulkan {
std::unique_ptr<DescriptorPool> Renderer::s_descriptorPool;
Renderer::Renderer(Rava::Window* window)
	: m_ravaWindow{window}
	, m_frameCounter{0}
	, m_currentImageIndex{0}  //, m_ambientLightIntensity{0.0f}
	, m_currentFrameIndex{0}  //, m_showDebugShadowMap{false}
	, m_frameInProgress{false} {
	// Init();
}

Renderer::~Renderer() {
	FreeCommandBuffers();

	// they have descriptor sets of the pool
	m_uiRenderSystem.reset();
	m_canvasRenderSystem.reset();

	// release the globals while the context still exists
	g_TextureAtlas.reset();
	g_TextureFontAtlas.reset();
	g_DefaultTexture.reset();
	s_descriptorPool.reset();
}

void Renderer::Init() {
	RecreateSwapChain();
	RecreateRenderpass();
	CreateCommandBuffers();

	for (auto uniformBuffers : {&m_uniformBuffers, &m_shadowUniformBuffers}) {
		for (auto& uniformBuffer : *uniformBuffers) {
			uniformBuffer = std::make_unique<Buffer>(
				sizeof(GlobalUbo),
				1,  // u32 instanceCount
				VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
				VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
				VKContext->properties.limits.minUniformBufferOffsetAlignment
			);
			uniformBuffer->Map();
		}
	}

	// create a global pool for desciptor sets
	static constexpr u32 POOL_SIZE = 10000;

	s_descriptorPool = DescriptorPool::Builder()
						   .SetMaxSets(MAX_FRAMES_SYNC * POOL_SIZE)
						   .SetPoolFlags(VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT)
						   .AddPoolSize(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, MAX_FRAMES_SYNC * 2500)
						   .AddPoolSize(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MAX_FRAMES_SYNC * 7500)
						   .AddPoolSize(VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, MAX_FRAMES_SYNC * 2450)
						   .Build();

	g_DefaultTexture = std::make_shared<Rava::Texture>(true);
	g_DefaultTexture->Init("Assets/System/Images/Rava.png", Rava::Texture::USE_SRGB);

	m_globalDescriptorSetLayout =
		DescriptorSetLayout::Builder()
			.AddBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)  // projection, view , lights
			.AddBinding(1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)  // shadow map
			//.AddBinding(2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)  // font atlas
			//.AddBinding(3, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)
			.Build();
	const VkDescriptorSetLayout globalSetLayout = m_globalDescriptorSetLayout->GetDescriptorSetLayout();

	Unique<DescriptorSetLayout> pbrMaterialDescriptorSetLayout =
		DescriptorSetLayout::Builder()
			.AddBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT)  // PBRUbo
			.AddBinding(
				1,
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
				VK_SHADER_STAGE_FRAGMENT_BIT
			)  // diffuse color map
			.AddBinding(
				2,
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
				VK_SHADER_STAGE_FRAGMENT_BIT
			)  // normal map
			.AddBinding(
				3,
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
				VK_SHADER_STAGE_FRAGMENT_BIT
			)  // roughness metallic map
			.AddBinding(
				4,
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
				VK_SHADER_STAGE_FRAGMENT_BIT
			)  // emissive map
			.AddBinding(
				5,
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
				VK_SHADER_STAGE_FRAGMENT_BIT
			)  // roughness map
			.AddBinding(
				6,
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
				VK_SHADER_STAGE_FRAGMENT_BIT
			)  // metallic map
			.Build();

	Unique<DescriptorSetLayout> animationDescriptorSetLayout =
		DescriptorSetLayout::Builder()
			.AddBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_VERTEX_BIT)  // shader data for animation
			.Build();

	std::vector<VkDescriptorSetLayout> descriptorSetLayoutsPBR = {
		globalSetLayout, pbrMaterialDescriptorSetLayout->GetDescriptorSetLayout()
	};
	std::vector<VkDescriptorSetLayout> descriptorSetLayoutsAnimation = {
		globalSetLayout,
		pbrMaterialDescriptorSetLayout->GetDescriptorSetLayout(),
		animationDescriptorSetLayout->GetDescriptorSetLayout()
	};

	for (u32 i = 0; i < MAX_FRAMES_SYNC; i++) {
		VkDescriptorBufferInfo bufferInfo = m_uniformBuffers[i]->DescriptorInfo();
		DescriptorWriter(*m_globalDescriptorSetLayout, *s_descriptorPool)
			.WriteBuffer(0, &bufferInfo)
			//.WriteImage(2, imageInfo1)
			.Build(m_globalDescriptorSets[i]);

		// without the shadow map, which cannot be read while it is drawn
		VkDescriptorBufferInfo shadowBufferInfo = m_shadowUniformBuffers[i]->DescriptorInfo();
		DescriptorWriter(*m_globalDescriptorSetLayout, *s_descriptorPool)
			.WriteBuffer(0, &shadowBufferInfo)
			.Build(m_shadowDescriptorSets[i]);
	}
	m_shadowMap = std::make_unique<ShadowMap>();

	const VkRenderPass renderPass       = m_renderPass->Get3DRenderPass();
	const VkRenderPass shadowRenderPass = m_shadowMap->GetRenderPass();
	m_modelRenderSystem     = std::make_unique<ModelRenderSystem>(renderPass, shadowRenderPass, descriptorSetLayoutsPBR);
	m_modelAnimationSystem  = std::make_unique<ModelAnimationSystem>(renderPass, shadowRenderPass, descriptorSetLayoutsAnimation);
	m_lightRenderSystem     = std::make_unique<LightRenderSystem>(renderPass, globalSetLayout);
	m_wireframeRenderSystem = std::make_unique<WireframeRenderSystem>(renderPass, globalSetLayout);
	m_gridRenderSystem      = std::make_unique<GridRenderSystem>(renderPass, globalSetLayout);
	m_uiRenderSystem        = std::make_unique<UIRenderSystem>(renderPass);
}

void Renderer::AttachLayer(Rava::EngineLayer* layer) {
	m_layer = layer;
	m_layer->Init(m_renderPass->GetGUIRenderPass(), GetImageCount());
	SetViewportSize(m_swapChain->Width(), m_swapChain->Height());
	m_canvasRenderSystem = std::make_unique<UIRenderSystem>(m_renderPass->Get3DRenderPass());
}

void Renderer::SetViewportSize(u32 width, u32 height) {
	if (!m_layer || width == 0 || height == 0) {
		return;
	}
	if (m_viewportImage && m_viewportImage->GetExtent().width == width && m_viewportImage->GetExtent().height == height) {
		return;
	}

	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
	m_viewportImage.reset();
	m_viewportImage = std::make_unique<ViewportImage>(
		m_renderPass->GetViewportRenderPass(), m_swapChain->GetSwapChainImageFormat(), VkExtent2D{width, height}
	);
	m_layer->ViewportRecreated(m_viewportImage->GetTextureView());
}

void Renderer::SetCanvasImageSize(u32 width, u32 height) {
	if (!m_layer || width == 0 || height == 0) {
		return;
	}
	if (m_canvasImage && m_canvasImage->GetExtent().width == width && m_canvasImage->GetExtent().height == height) {
		return;
	}

	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
	m_canvasImage.reset();
	m_canvasImage = std::make_unique<ViewportImage>(
		m_renderPass->GetViewportRenderPass(), m_swapChain->GetSwapChainImageFormat(), VkExtent2D{width, height}
	);
	m_layer->CanvasImageRecreated(m_canvasImage->GetTextureView());
}

void Renderer::RecreateSwapChain() {
	auto extent = m_ravaWindow->GetExtent();
	while (extent.width == 0 || extent.height == 0) {
		extent = m_ravaWindow->GetExtent();
		glfwWaitEvents();
	}

	vkDeviceWaitIdle(VKContext->GetLogicalDevice());

	// create the swapchain
	if (m_swapChain == nullptr) {
		m_swapChain = std::make_unique<SwapChain>(extent);
	} else {
		ENGINE_TRACE("recreating swapchain at frame {0}", m_frameCounter);
		std::shared_ptr<SwapChain> oldSwapChain = std::move(m_swapChain);
		m_swapChain                             = std::make_unique<SwapChain>(extent, oldSwapChain);
		if (!oldSwapChain->CompareSwapFormats(*m_swapChain.get())) {
			ENGINE_CRITICAL("swap chain image or depth format has changed");
		}
	}
}

void Renderer::RecreateRenderpass() {
	m_renderPass = std::make_shared<RenderPass>(m_swapChain.get());
}

void Renderer::CreateCommandBuffers() {
	// Resize command buffer count to have one for each framebuffer
	m_commandBuffers.resize(MAX_FRAMES_SYNC);
	VkCommandBufferAllocateInfo allocateInfo{};
	allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;  // VK_COMMAND_BUFFER_LEVEL_PRIMARY : Buffer you submit firectly to
														   // queue. Can't be called by other buffers.
														   // VK_COMMAND_BUFFER_LEVEL_SECONDARY : Buffer can't ve called directly.
														   // Can be called from other buffers via "vkCmdExxcuteCommands" when
														   // recording commands in primary buffer.
	allocateInfo.commandPool        = VKContext->GetCommandPool();
	allocateInfo.commandBufferCount = static_cast<u32>(m_commandBuffers.size());

	// Allocate command buffers and place handles in array of buffers
	VkResult result = vkAllocateCommandBuffers(VKContext->GetLogicalDevice(), &allocateInfo, m_commandBuffers.data());
	VK_CHECK(result, "Failed to allocate Command Buffers!");
}

void Renderer::FreeCommandBuffers() {
	vkFreeCommandBuffers(
		VKContext->GetLogicalDevice(),
		VKContext->GetCommandPool(),
		static_cast<u32>(m_commandBuffers.size()),
		m_commandBuffers.data()
	);
	m_commandBuffers.clear();
}

void Renderer::BeginFrame() {
	ENGINE_ASSERT(!m_frameInProgress, "Can't Call BeginFrame while already in progress!");

	auto result = m_swapChain->AcquireNextImage(&m_currentImageIndex);
	while (result == VK_ERROR_OUT_OF_DATE_KHR) {
		Recreate();
		result = m_swapChain->AcquireNextImage(&m_currentImageIndex);
	}

	if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
		ENGINE_CRITICAL("Failed to Acquire Swap Chain Image!");
	}

	m_frameInProgress = true;
	m_frameCounter++;

	auto commandBuffer = GetCurrentCommandBuffer();
	VkCommandBufferBeginInfo beginInfo{};
	beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

	result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
	VK_CHECK(result, "Failed to Begin Recording Command Buffer!")

	m_currentCommandBuffer = commandBuffer;
	// return commandBuffer;
	if (m_currentCommandBuffer) {
		m_frameInfo = {
			m_currentFrameIndex,
			0.0f, /* m_FrameTime */
			m_currentCommandBuffer,

			m_globalDescriptorSets[m_currentFrameIndex]
		};
	}

	if (m_layer) {
		m_layer->NewFrame();
	}
}

void Renderer::UpdateAnimations(entt::registry& registry) {
	auto view = registry.view<Rava::Component::Model, Rava::Component::Transform, Rava::Component::Animation>();
	for (auto entity : view) {
		auto& mesh      = view.get<Rava::Component::Model>(entity);
		auto& animation = view.get<Rava::Component::Animation>(entity);
		// the model or the animation can fail to load, and a model does not need to have a skeleton
		if (mesh.enable && mesh.HasSkeleton() && animation.animationList) {
			animation.animationList->Update(mesh.pose->skeleton, m_frameCounter);
			mesh.pose->skeleton.Update();
		}
	}
}

void Renderer::RenderpassEntities(entt::registry& registry, Rava::Camera& currentCamera) {
	if (m_currentCommandBuffer) {
		GlobalUbo ubo{};
		ubo.projection  = currentCamera.GetProjection();
		ubo.view        = currentCamera.GetView();
		ubo.inverseView = currentCamera.GetInverseView();
		ubo.gamma       = Rava::Engine::s_Instance->GetGamma();
		ubo.exposure    = Rava::Engine::s_Instance->GetExposure();
		// ubo.Projection        = m_frameInfo.m_Camera->GetProjectionMatrix();
		// ubo.View              = m_frameInfo.m_Camera->GetViewMatrix();
		// ubo.AmbientLightColor = {1.0f, 1.0f, 1.0f, m_AmbientLightIntensity};
		// m_LightSystem->Update(m_FrameInfo, ubo, registry);
		// m_UniformBuffers[m_CurrentFrameIndex]->WriteToBuffer(&ubo);
		// m_UniformBuffers[m_CurrentFrameIndex]->Flush();

		// for (auto [entity, cam] : registry.view<Rava::Component::Camera>().each()) {
		//	if (cam.currentCamera) {
		//		ubo.projection  = cam.view.GetProjection();
		//		ubo.view        = cam.view.GetView();
		//		ubo.inverseView = cam.view.GetInverseView();
		//	}
		// }
		m_lightRenderSystem->Update(m_frameInfo, ubo, registry);
		if (m_shadowMap->SetResolution(Rava::Engine::s_Instance->GetShadowResolution())) {
			WriteShadowMapDescriptors();
		}
		m_shadowMap->Update(ubo);
		m_uniformBuffers[m_currentFrameIndex]->WriteToBuffer(&ubo);
		m_uniformBuffers[m_currentFrameIndex]->Flush();

		RenderShadowMap(registry, ubo);
		Begin3DRenderPass(/*m_currentCommandBuffer*/);
		// BeginGUIRenderPass();
	}
}

// The vertex shaders of the models are the same, they only get the matrix of the light for the one of the camera.
void Renderer::RenderShadowMap(entt::registry& registry, const GlobalUbo& ubo) {
	m_shadowMap->Begin(m_currentCommandBuffer);  // also without shadows, to clear the image that the shader has
	if (ubo.shadowDistance > 0.0f) {
		GlobalUbo shadowUbo{};
		shadowUbo.projection = ubo.lightMatrix;
		m_shadowUniformBuffers[m_currentFrameIndex]->WriteToBuffer(&shadowUbo);
		m_shadowUniformBuffers[m_currentFrameIndex]->Flush();

		FrameInfo frameInfo           = m_frameInfo;
		frameInfo.globalDescriptorSet = m_shadowDescriptorSets[m_currentFrameIndex];
		m_modelRenderSystem->RenderShadow(frameInfo, registry);
		m_modelAnimationSystem->RenderShadow(frameInfo, registry);
	}
	m_shadowMap->End(m_currentCommandBuffer);
}

void Renderer::WriteShadowMapDescriptors() {
	VkDescriptorImageInfo imageInfo = m_shadowMap->GetDescriptorImageInfo();
	for (auto& descriptorSet : m_globalDescriptorSets) {
		DescriptorWriter(*m_globalDescriptorSetLayout, *s_descriptorPool).WriteImage(1, &imageInfo).Overwrite(descriptorSet);
	}
}

void Renderer::RenderpassGUI(const CanvasView& canvasView) {
	if (m_currentCommandBuffer) {
		EndRenderPass();  // end 3D renderpass
		//m_swapChain->TransitionSwapChainImageLayout(
		//	VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
		//	VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		//	m_currentImageIndex,
		//	m_currentCommandBuffer
		//);
		if (m_layer) {
			if (canvasView.canvas && m_canvasImage) {
				constexpr glm::vec4 OUTSIDE_COLOR{0.08f, 0.08f, 0.08f, 1.0f};
				BeginRenderPass(
					m_renderPass->GetViewportRenderPass(),
					m_canvasImage->GetFramebuffer(),
					m_canvasImage->GetExtent(),
					OUTSIDE_COLOR
				);
				m_canvasRenderSystem->RenderCanvas(
					m_frameInfo, *canvasView.canvas, canvasView.position, canvasView.scale, m_canvasImage->GetExtent()
				);
				EndRenderPass();
			}
			BeginGUIRenderPass();
			m_layer->Render(m_currentCommandBuffer);
			EndRenderPass();  // end GUI render pass
		}
	}
}

void Renderer::EndFrame() {
	ENGINE_ASSERT(m_frameInProgress, "Can't Call EndFrame while Frame is not in progress!");
	auto commandBuffer = GetCurrentCommandBuffer();

	VkResult result = vkEndCommandBuffer(commandBuffer);
	VK_CHECK(result, "Failed to Record Command buffer!")

	result = m_swapChain->SubmitCommandBuffers(&commandBuffer, &m_currentImageIndex);
	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || m_ravaWindow->IsWindowResized()) {
		m_ravaWindow->ResetWindowResizedFlag();
		Recreate();
	} else if (result != VK_SUCCESS) {
		ENGINE_CRITICAL("Failed to Present Swap Chain image!");
	}

	m_frameInProgress   = false;
	m_currentFrameIndex = (m_currentFrameIndex + 1) % MAX_FRAMES_SYNC;
}

void Renderer::Begin3DRenderPass(/*VkCommandBuffer commandBuffer*/) {
	assert(m_frameInProgress);
	// assert(commandBuffer == GetCurrentCommandBuffer());

	const glm::vec4& color = Rava::Engine::s_Instance->clearColor;
	if (m_viewportImage) {
		BeginRenderPass(
			m_renderPass->GetViewportRenderPass(), m_viewportImage->GetFramebuffer(), m_viewportImage->GetExtent(), color
		);
	} else {
		BeginRenderPass(
			m_renderPass->Get3DRenderPass(),
			m_renderPass->Get3DFrameBuffer(m_currentImageIndex),
			m_swapChain->GetSwapChainExtent(),
			color
		);
	}
}

void Renderer::BeginRenderPass(
	VkRenderPass renderPass, VkFramebuffer framebuffer, VkExtent2D extent, const glm::vec4& color
) {
	VkRenderPassBeginInfo renderPassInfo{};
	renderPassInfo.sType             = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassInfo.renderPass        = renderPass;
	renderPassInfo.framebuffer       = framebuffer;
	renderPassInfo.renderArea.offset = {0, 0};
	renderPassInfo.renderArea.extent = extent;

	std::array<VkClearValue, static_cast<u32>(RenderPass::RenderTargets3D::NUMBER_OF_ATTACHMENTS)> clearValues{};
	clearValues[0].color           = {color.r, color.g, color.b, color.a};
	clearValues[1].depthStencil    = {1.0f, 0};
	renderPassInfo.clearValueCount = static_cast<u32>(clearValues.size());
	renderPassInfo.pClearValues    = clearValues.data();

	// vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdBeginRenderPass(m_currentCommandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

	VkViewport viewport{};
	viewport.x        = 0.0f;
	viewport.y        = static_cast<float>(extent.height);
	viewport.width    = static_cast<float>(extent.width);
	viewport.height   = static_cast<float>(extent.height) * -1.0f;
	viewport.minDepth = 0.0f;
	viewport.maxDepth = 1.0f;
	VkRect2D scissor{
		{0, 0},
        extent
	};
	vkCmdSetViewport(m_currentCommandBuffer, 0, 1, &viewport);
	vkCmdSetScissor(m_currentCommandBuffer, 0, 1, &scissor);
}

void Renderer::BeginGUIRenderPass(/*VkCommandBuffer commandBuffer*/) {
	assert(m_frameInProgress);
	// assert(commandBuffer == GetCurrentCommandBuffer());

	VkRenderPassBeginInfo renderPassInfo{};
	renderPassInfo.sType       = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassInfo.renderPass  = m_renderPass->GetGUIRenderPass();
	renderPassInfo.framebuffer = m_renderPass->GetGUIFrameBuffer(m_currentImageIndex);

	renderPassInfo.renderArea.offset = {0, 0};
	renderPassInfo.renderArea.extent = m_swapChain->GetSwapChainExtent();

	std::array<VkClearValue, 1> clearValues{};
	clearValues[0].color = {
		{0.01f, 0.01f, 0.01f, 1.0f}
	};
	renderPassInfo.clearValueCount = 1;
	renderPassInfo.pClearValues    = clearValues.data();

	vkCmdBeginRenderPass(m_currentCommandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

	VkViewport viewport{};
	viewport.x        = 0.0f;
	viewport.y        = 0.0f;
	viewport.width    = static_cast<float>(m_swapChain->GetSwapChainExtent().width);
	viewport.height   = static_cast<float>(m_swapChain->GetSwapChainExtent().height);
	viewport.minDepth = 0.0f;
	viewport.maxDepth = 1.0f;
	VkRect2D scissor{
		{0, 0},
        m_swapChain->GetSwapChainExtent()
	};
	vkCmdSetViewport(m_currentCommandBuffer, 0, 1, &viewport);
	vkCmdSetScissor(m_currentCommandBuffer, 0, 1, &scissor);
}

void Renderer::EndRenderPass(/*VkCommandBuffer commandBuffer*/) const {
	assert(m_frameInProgress);
	// assert(commandBuffer == GetCurrentCommandBuffer());

	// vkCmdEndRenderPass(commandBuffer);
	vkCmdEndRenderPass(m_currentCommandBuffer);
}

void Renderer::RenderEntities(Rava::Scene* scene) {
	if (m_currentCommandBuffer) {
		// UpdateTransformCache(scene, SceneGraph::ROOT_NODE, glm::mat4(1.0f), false);

		auto& registry = scene->GetRegistry();

		// 3D objects
		m_modelRenderSystem->Render(m_frameInfo, registry);
		m_modelAnimationSystem->Render(m_frameInfo, registry);
		// m_RenderSystemPbrSA->RenderEntities(m_frameInfo, registry);
		// m_RenderSystemGrass->RenderEntities(m_frameInfo, registry);
	}
}

void Renderer::RenderEnv(entt::registry& registry) {
	if (m_currentCommandBuffer) {
		m_lightRenderSystem->Render(m_frameInfo, registry);
	}
}

void Renderer::RenderOverlay(Rava::Scene* scene, const OverlaySetting& setting) {
	if (m_currentCommandBuffer) {
		if (setting.showGrid) {
			m_gridRenderSystem->Render(m_frameInfo);
		}
		m_wireframeRenderSystem->Render(
			m_frameInfo,
			scene->GetRegistry(),
			setting.showCollider,
			setting.showBone,
			setting.showNavigation ? &scene->GetNavigation() : nullptr
		);
	}
}

void Renderer::RenderUI(entt::registry& registry, const Rava::Camera& camera, bool showScreenSpace) {
	if (m_currentCommandBuffer) {
		m_uiRenderSystem->Render(m_frameInfo, registry, camera, GetSceneExtent(), showScreenSpace);
	}
}

void Renderer::EndScene() {
	if (m_currentCommandBuffer) {
		//m_swapChain->TransitionSwapChainImageLayout(
		//	VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
		//	VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		//	m_currentImageIndex,
		//	m_currentCommandBuffer
		//);
		/*m_swapChain->TransitionSwapChainImageLayout(
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, m_currentImageIndex, m_currentCommandBuffer
		);*/
		EndFrame();
		if (m_layer) {
			m_layer->RenderOtherWindows();
		}
		// m_swapChain->TransitionSwapChainImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
	}
}

void Renderer::Recreate() {
	RecreateSwapChain();
	RecreateRenderpass();
	// CreateLightingDescriptorSets();
	// CreateRenderSystemBloom();
	// CreatePostProcessingDescriptorSets();
}

int Renderer::GetFrameIndex() const {
	assert(m_frameInProgress);
	return m_currentFrameIndex;
}

VkCommandBuffer Renderer::GetCurrentCommandBuffer() const {
	assert(m_frameInProgress);
	return m_commandBuffers[m_currentFrameIndex];
}
}  // namespace Vulkan