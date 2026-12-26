#include "ravapch.h"

#include <ranges>

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/Descriptor.h"
#include "Rava/Vulkan/RenderSystem/UIRenderSystem.h"
#include "Rava/Scene/Components.h"
#include "Rava/UI/UITexture.h"

namespace Vulkan {
struct UIPushConstants {
	glm::mat4 screenToClip{1.0f};
	glm::vec4 rect{0.0f};                    // left, top, right, bottom in pixels of the screen
	glm::vec4 uvRect{0.0f, 0.0f, 1.0f, 1.0f};  // the same of the texture
	glm::vec4 color{1.0f};
};

UIRenderSystem::UIRenderSystem(VkRenderPass renderPass) {
	constexpr u32 WHITE = 0xffffffff;
	m_whiteTexture      = Rava::UITexture::Create(1, 1, &WHITE);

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
		if (canvas.enable && !canvas.elements.empty()) {
			canvases.push_back(&canvas);
		}
	}
	if (canvases.empty()) {
		return;
	}
	std::ranges::stable_sort(canvases, {}, [](const auto* canvas) { return canvas->order; });

	const glm::vec2 screenSize{screen.width, screen.height};
	// all glyphs have to be in the atlas before the first one is drawn
	PrepareTexts(canvases, screenSize);

	m_screenToClip = glm::ortho(0.0f, screenSize.x, screenSize.y, 0.0f, -1.0f, 1.0f);
	m_pipeline->Bind(frameInfo.commandBuffer);
	for (const auto* canvas : canvases) {
		// The canvas always covers the whole screen, so that the anchors are at the real edges.
		const float scale          = canvas->GetScale(screenSize);
		const glm::vec2 canvasSize = screenSize / scale;

		// the first element of the list is in front, so it is drawn last
		for (const auto& element : canvas->elements | std::views::reverse) {
			if (!element->enable) {
				continue;
			}
			if (auto* image = dynamic_cast<const Rava::UIImage*>(element.get())) {
				DrawImage(frameInfo, *image, canvasSize, scale);
			} else if (auto* text = dynamic_cast<const Rava::UIText*>(element.get())) {
				DrawText(frameInfo, *text, canvasSize, scale);
			}
		}
	}
}

void UIRenderSystem::PrepareTexts(
	const std::vector<const Rava::Component::Canvas*>& canvases, const glm::vec2& screenSize
) {
	constexpr float MAX_GLYPH_HEIGHT = 256.0f;  // larger ones are made in this size and enlarged

	m_preparedTexts.clear();
	for (const auto* canvas : canvases) {
		const float scale = canvas->GetScale(screenSize);
		for (const auto& element : canvas->elements) {
			auto* text = dynamic_cast<const Rava::UIText*>(element.get());
			if (!text || !text->enable || text->text.empty() || text->fontSize <= 0.0f) {
				continue;
			}

			if (!text->font && !m_isDefaultFontLoaded) {
				m_defaultFont         = Rava::Font::Load(Rava::Font::DEFAULT_FILE);
				m_isDefaultFontLoaded = true;
			}
			const Shared<Rava::Font>& font = text->font ? text->font : m_defaultFont;
			if (!font) {
				continue;
			}

			// whole pixels, so that the glyphs are sharp
			const float height = std::max(std::round(text->fontSize * scale), 1.0f);
			PreparedText prepared;
			prepared.font        = font;
			prepared.layout      = font->CreateLayout(text->text, height);
			prepared.glyphHeight = static_cast<u32>(std::min(height, MAX_GLYPH_HEIGHT));
			prepared.glyphScale  = height / prepared.glyphHeight;
			m_preparedTexts.emplace(text, std::move(prepared));
		}
	}
	if (m_preparedTexts.empty()) {
		return;
	}

	if (!AddGlyphs()) {
		// remove the glyphs that are not on the screen anymore, and use a larger atlas when that is not enough
		m_glyphAtlas.Clear();
		while (!AddGlyphs()) {
			if (!m_glyphAtlas.Grow()) {
				break;  // the glyphs without space are not drawn
			}
		}
	}
	m_glyphAtlas.UpdateTexture();
}

bool UIRenderSystem::AddGlyphs() {
	bool isComplete = true;
	for (const auto& [text, prepared] : m_preparedTexts) {
		for (const auto& line : prepared.layout.lines) {
			for (const auto& placed : line.glyphs) {
				isComplete &= m_glyphAtlas.Add(*prepared.font, placed.glyph, prepared.glyphHeight);
			}
		}
	}
	return isComplete;
}

void UIRenderSystem::DrawImage(
	FrameInfo& frameInfo, const Rava::UIImage& image, const glm::vec2& canvasSize, float scale
) {
	const float fillAmount = glm::clamp(image.fillAmount, 0.0f, 1.0f);
	if (fillAmount == 0.0f) {
		return;
	}

	// cut off the right side of the picture, do not make the whole picture narrower
	const auto rect     = image.GetRect(canvasSize);
	const glm::vec2 min = rect.min * scale;
	const glm::vec2 max = rect.max * scale;
	DrawRect(
		frameInfo,
		image.texture ? *image.texture : *m_whiteTexture,
		{min.x, min.y, glm::mix(min.x, max.x, fillAmount), max.y},
		{0.0f, 0.0f, fillAmount, 1.0f},
		image.color
	);
}

void UIRenderSystem::DrawText(
	FrameInfo& frameInfo, const Rava::UIText& text, const glm::vec2& canvasSize, float scale
) {
	auto found = m_preparedTexts.find(&text);
	if (found == m_preparedTexts.end()) {
		return;
	}
	const PreparedText& prepared = found->second;
	const auto& layout           = prepared.layout;

	const auto rect     = text.GetRect(canvasSize);
	const glm::vec2 min = rect.min * scale;
	const glm::vec2 max = rect.max * scale;

	// the gap between lines is not needed below the last one
	const float textHeight = (layout.lines.size() - 1) * layout.lineHeight + prepared.glyphHeight * prepared.glyphScale;

	glm::vec2 start;
	start.y = glm::mix(min.y, max.y - textHeight, text.alignment.y) + layout.ascent;
	for (const auto& line : layout.lines) {
		start.x = glm::mix(min.x, max.x - line.width, text.alignment.x);
		for (const auto& placed : line.glyphs) {
			const auto* glyph = m_glyphAtlas.Find(*prepared.font, placed.glyph, prepared.glyphHeight);
			if (!glyph || glyph->size.x == 0.0f) {
				continue;
			}
			// on whole pixels, otherwise the glyphs are blurry
			const glm::vec2 position = glm::round(glm::vec2{start.x + placed.x, start.y}) + glyph->offset * prepared.glyphScale;
			const glm::vec2 size     = glyph->size * prepared.glyphScale;
			DrawRect(frameInfo, m_glyphAtlas.GetTexture(), {position, position + size}, glyph->uvRect, text.color);
		}
		start.y += layout.lineHeight;
	}
}

void UIRenderSystem::DrawRect(
	FrameInfo& frameInfo,
	const Rava::UITexture& texture,
	const glm::vec4& rect,
	const glm::vec4& uvRect,
	const glm::vec4& color
) {
	const UIPushConstants push{m_screenToClip, rect, uvRect, color};
	vkCmdPushConstants(
		frameInfo.commandBuffer,
		m_pipelineLayout,
		VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		0,
		sizeof(UIPushConstants),
		&push
	);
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
