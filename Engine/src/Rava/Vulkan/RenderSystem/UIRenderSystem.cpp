#include "ravapch.h"

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/Descriptor.h"
#include "Rava/Vulkan/RenderSystem/UIRenderSystem.h"
#include "Rava/Scene/Components.h"
#include "Rava/UI/UITexture.h"

namespace Vulkan {
struct UIPushConstants {
	glm::mat4 canvasToClip{1.0f};
	glm::vec4 rect{0.0f};                    // left, top, right, bottom on the canvas
	glm::vec4 uvRect{0.0f, 0.0f, 1.0f, 1.0f};  // the same of the texture
	glm::vec4 color{1.0f};
};

UIRenderSystem::UIRenderSystem(VkRenderPass renderPass)
	: m_whiteTexture(Rava::UITexture::CreateWhite()) {
	CreatePipelineLayout();
	CreatePipeline(renderPass);
}

UIRenderSystem::~UIRenderSystem() {
	vkDestroyPipelineLayout(VKContext->GetLogicalDevice(), m_pipelineLayout, nullptr);
}

void UIRenderSystem::CreatePipelineLayout() {
	VkPushConstantRange pushConstantRange{};
	pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	pushConstantRange.offset     = 0;
	pushConstantRange.size       = sizeof(UIPushConstants);

	Unique<DescriptorSetLayout> textureLayout = Rava::UITexture::CreateDescriptorSetLayout();
	VkDescriptorSetLayout setLayout           = textureLayout->GetDescriptorSetLayout();

	VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
	pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount         = 1;
	pipelineLayoutInfo.pSetLayouts            = &setLayout;
	pipelineLayoutInfo.pushConstantRangeCount = 1;
	pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

	VkResult result = vkCreatePipelineLayout(VKContext->GetLogicalDevice(), &pipelineLayoutInfo, nullptr, &m_pipelineLayout);
	VK_CHECK(result, "Failed to Create Pipeline Layout!");
}

void UIRenderSystem::CreatePipeline(VkRenderPass renderPass) {
	ENGINE_ASSERT(m_pipelineLayout != nullptr, "Cannot Create Pipeline before Pipeline Layout!");

	PipelineConfig pipelineConfig{};
	Pipeline::DefaultPipelineConfig(pipelineConfig);
	pipelineConfig.depthStencilInfo.depthTestEnable  = VK_FALSE;
	pipelineConfig.depthStencilInfo.depthWriteEnable = VK_FALSE;
	pipelineConfig.bindingDescriptions.clear();
	pipelineConfig.attributeDescriptions.clear();
	pipelineConfig.renderPass     = renderPass;
	pipelineConfig.pipelineLayout = m_pipelineLayout;
	m_pipeline = std::make_unique<Pipeline>("Shaders/UI.vert.spv", "Shaders/UI.frag.spv", pipelineConfig);
}

void UIRenderSystem::Render(FrameInfo& frameInfo, entt::registry& registry, const VkExtent2D& screen) {
	std::vector<const Rava::Component::Canvas*> canvases;
	for (auto [entity, canvas] : registry.view<Rava::Component::Canvas>().each()) {
		if (canvas.enable && !canvas.images.empty()) {
			canvases.push_back(&canvas);
		}
	}
	if (canvases.empty()) {
		return;
	}
	std::ranges::stable_sort(canvases, {}, [](const auto* canvas) { return canvas->order; });

	m_pipeline->Bind(frameInfo.commandBuffer);
	const glm::vec2 screenSize{screen.width, screen.height};
	for (const auto* canvas : canvases) {
		// The canvas always covers the whole screen, so that the anchors are at the real edges.
		const glm::vec2 canvasSize   = screenSize / canvas->GetScale(screenSize);
		const glm::mat4 canvasToClip = glm::ortho(0.0f, canvasSize.x, canvasSize.y, 0.0f, -1.0f, 1.0f);

		std::vector<const Rava::UIImage*> images;
		for (const auto& image : canvas->images) {
			if (image.enable) {
				images.push_back(&image);
			}
		}
		std::ranges::stable_sort(images, {}, [](const auto* image) { return image->order; });
		for (const auto* image : images) {
			DrawImage(frameInfo, *image, canvasSize, canvasToClip);
		}
	}
}

void UIRenderSystem::DrawImage(
	FrameInfo& frameInfo, const Rava::UIImage& image, const glm::vec2& canvasSize, const glm::mat4& canvasToClip
) {
	const float fillAmount = glm::clamp(image.fillAmount, 0.0f, 1.0f);
	if (fillAmount == 0.0f) {
		return;
	}

	// cut off the right side of the picture, do not make the whole picture narrower
	const auto rect = image.GetRect(canvasSize);
	UIPushConstants push{};
	push.canvasToClip = canvasToClip;
	push.rect         = {rect.min.x, rect.min.y, glm::mix(rect.min.x, rect.max.x, fillAmount), rect.max.y};
	push.uvRect       = {0.0f, 0.0f, fillAmount, 1.0f};
	push.color        = image.color;
	vkCmdPushConstants(
		frameInfo.commandBuffer,
		m_pipelineLayout,
		VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		0,
		sizeof(UIPushConstants),
		&push
	);

	const Rava::UITexture& texture = image.texture ? *image.texture : *m_whiteTexture;
	vkCmdBindDescriptorSets(
		frameInfo.commandBuffer,
		VK_PIPELINE_BIND_POINT_GRAPHICS,
		m_pipelineLayout,
		0,
		1,
		&texture.GetDescriptorSet(),
		0,
		nullptr
	);
	vkCmdDraw(frameInfo.commandBuffer, 6, 1, 0, 0);  // the vertex shader has the corners
}
}  // namespace Vulkan
