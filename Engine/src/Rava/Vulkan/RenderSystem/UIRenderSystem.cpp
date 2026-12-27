#include "ravapch.h"

#include <ranges>

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/Descriptor.h"
#include "Rava/Vulkan/RenderSystem/UIRenderSystem.h"
#include "Rava/Scene/Components.h"
#include "Rava/UI/UISystem.h"
#include "Rava/UI/UITexture.h"

namespace Vulkan {
struct UIPushConstants {
	glm::mat4 pixelToClip{1.0f};
	glm::vec4 rect{0.0f};                      // left, top, right, bottom in pixels
	glm::vec4 uvRect{0.0f, 0.0f, 1.0f, 1.0f};  // the same of the texture
	glm::vec4 color{1.0f};
};

namespace {
glm::mat4 GetScreenToClip(const glm::vec2& size) {
	return glm::ortho(0.0f, size.x, size.y, 0.0f, -1.0f, 1.0f);
}
}  // namespace

UIRenderSystem::UIRenderSystem(VkRenderPass renderPass) {
	constexpr u32 WHITE = 0xffffffff;
	m_whiteTexture      = Rava::UITexture::Create(1, 1, &WHITE);

	CreatePipelineLayout();
	m_pipeline                = CreatePipeline(renderPass, false);
	m_hiddenByObjectsPipeline = CreatePipeline(renderPass, true);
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

Unique<Pipeline> UIRenderSystem::CreatePipeline(VkRenderPass renderPass, bool isHiddenByObjects) {
	ENGINE_ASSERT(m_pipelineLayout != nullptr, "Cannot Create Pipeline before Pipeline Layout!");

	PipelineConfig pipelineConfig{};
	Pipeline::DefaultPipelineConfig(pipelineConfig);
	pipelineConfig.depthStencilInfo.depthTestEnable  = isHiddenByObjects;
	pipelineConfig.depthStencilInfo.depthWriteEnable = VK_FALSE;
	pipelineConfig.bindingDescriptions.clear();
	pipelineConfig.attributeDescriptions.clear();
	pipelineConfig.renderPass     = renderPass;
	pipelineConfig.pipelineLayout = m_pipelineLayout;
	return std::make_unique<Pipeline>("Shaders/UI.vert.spv", "Shaders/UI.frag.spv", pipelineConfig);
}

void UIRenderSystem::Render(
	FrameInfo& frameInfo,
	entt::registry& registry,
	const Rava::Camera& camera,
	const VkExtent2D& screen,
	bool showScreenSpace
) {
	const glm::vec2 screenSize{screen.width, screen.height};
	std::vector<PlacedCanvas> canvases = PlaceWorldCanvases(registry, camera, screenSize);
	if (showScreenSpace) {
		for (const auto* canvas : Rava::UISystem::GetScreenCanvases(registry)) {
			// The canvas always covers the whole screen, so that the anchors are at the real edges.
			const float scale = canvas->GetScale(screenSize);
			canvases.push_back({canvas, screenSize / scale, {0.0f, 0.0f}, scale, GetScreenToClip(screenSize)});
		}
	}

	// all glyphs have to be in the atlas before the first one is drawn
	PrepareTexts(canvases);
	for (const auto& placed : canvases) {
		DrawCanvas(frameInfo, placed);
	}
}

std::vector<UIRenderSystem::PlacedCanvas> UIRenderSystem::PlaceWorldCanvases(
	entt::registry& registry, const Rava::Camera& camera, const glm::vec2& screenSize
) {
	const glm::mat4& projection    = camera.GetProjection();
	const bool isPerspective       = camera.GetProjectionType() == Rava::Camera::ProjectionType::Perspective;
	const glm::quat cameraRotation = glm::quat_cast(glm::mat3(camera.GetInverseView()));

	std::vector<PlacedCanvas> canvases;
	for (auto [entity, canvas] : registry.view<Rava::Component::Canvas>().each()) {
		if (!canvas.enable || canvas.space != Rava::Component::Canvas::Space::World || canvas.elements.empty()
			|| canvas.worldWidth <= 0.0f) {
			continue;
		}

		const auto transform     = Rava::Component::GetWorldTransform(registry, entity);
		const glm::quat rotation = canvas.isBillboard ? cameraRotation : transform.GetQuaternion();
		const glm::vec3 offset   = canvas.isBillboard ? canvas.offset : rotation * canvas.offset;
		const glm::vec3 position = transform.position + offset;
		const float distance     = -(camera.GetView() * glm::vec4(position, 1.0f)).z;
		if (isPerspective && distance <= 0.0f) {
			continue;  // behind the camera
		}

		const glm::vec2 size = canvas.GetReferenceSize();
		float unitSize       = canvas.worldWidth / size.x;  // in meters
		if (isPerspective && canvas.isConstantSize) {
			unitSize *= distance / Rava::Component::Canvas::CONSTANT_SIZE_DISTANCE;
		}

		// The size on the screen changes all the time, but new glyphs are only made when it is 1.4 times as large.
		// They are never smaller than on the screen, so that they stay sharp.
		const float metersToPixels = projection[1][1] * screenSize.y / 2.0f / (isPerspective ? distance : 1.0f);
		const float scale          = std::exp2(std::ceil(std::log2(unitSize * metersToPixels) * 2.0f) / 2.0f);

		glm::mat4 pixelToWorld = glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation);
		pixelToWorld           = glm::scale(pixelToWorld, glm::vec3{unitSize / scale, -unitSize / scale, 1.0f});
		pixelToWorld           = glm::translate(pixelToWorld, glm::vec3{-size.x / 2.0f, -size.y, 0.0f} * scale);
		const glm::mat4 pixelToClip = projection * camera.GetView() * pixelToWorld;
		canvases.push_back({&canvas, size, {0.0f, 0.0f}, scale, pixelToClip, canvas.isHiddenByObjects, distance});
	}
	std::ranges::stable_sort(canvases, std::ranges::greater{}, &PlacedCanvas::distance);
	return canvases;
}

void UIRenderSystem::RenderCanvas(
	FrameInfo& frameInfo,
	const Rava::Component::Canvas& canvas,
	const glm::vec2& position,
	float scale,
	const VkExtent2D& image
) {
	constexpr glm::vec4 SCREEN_COLOR{0.2f, 0.2f, 0.2f, 1.0f};

	const PlacedCanvas placed{
		&canvas, canvas.GetReferenceSize(), position, scale, GetScreenToClip({image.width, image.height})
	};
	PrepareTexts({placed});

	m_pipeline->Bind(frameInfo.commandBuffer);
	m_pixelToClip = placed.pixelToClip;
	DrawRect(
		frameInfo, *m_whiteTexture, {position, position + placed.size * scale}, {0.0f, 0.0f, 1.0f, 1.0f}, SCREEN_COLOR
	);
	DrawCanvas(frameInfo, placed);
}

void UIRenderSystem::DrawCanvas(FrameInfo& frameInfo, const PlacedCanvas& placed) {
	(placed.isHiddenByObjects ? m_hiddenByObjectsPipeline : m_pipeline)->Bind(frameInfo.commandBuffer);
	m_pixelToClip = placed.pixelToClip;

	// the first element of the list is in front, so it is drawn last
	for (const auto& element : placed.canvas->elements | std::views::reverse) {
		if (!element->enable) {
			continue;
		}
		const auto rect     = element->GetRect(placed.size);
		const glm::vec2 min = placed.position + rect.min * placed.scale;
		const glm::vec2 max = placed.position + rect.max * placed.scale;
		if (auto* image = dynamic_cast<const Rava::UIImage*>(element.get())) {
			DrawImage(frameInfo, *image, min, max);
		}
		if (auto* text = dynamic_cast<const Rava::UITextContent*>(element.get())) {
			auto* button = dynamic_cast<const Rava::UIButton*>(element.get());
			DrawText(frameInfo, *text, min, max, button ? button->GetDrawTextColor() : element->color);
		}
	}
}

void UIRenderSystem::PrepareTexts(const std::vector<PlacedCanvas>& canvases) {
	constexpr float MAX_GLYPH_HEIGHT = 256.0f;  // larger ones are made in this size and enlarged

	m_preparedTexts.clear();
	for (const auto& placed : canvases) {
		for (const auto& element : placed.canvas->elements) {
			auto* text = dynamic_cast<const Rava::UITextContent*>(element.get());
			if (!text || !element->enable || text->text.empty() || text->fontSize <= 0.0f) {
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
			const float height = std::max(std::round(text->fontSize * placed.scale), 1.0f);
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
	FrameInfo& frameInfo, const Rava::UIImage& image, const glm::vec2& min, const glm::vec2& max
) {
	const float fillAmount = glm::clamp(image.fillAmount, 0.0f, 1.0f);
	if (fillAmount == 0.0f) {
		return;
	}

	// cut off the right side of the picture, do not make the whole picture narrower
	DrawRect(
		frameInfo,
		image.texture ? *image.texture : *m_whiteTexture,
		{min.x, min.y, glm::mix(min.x, max.x, fillAmount), max.y},
		{0.0f, 0.0f, fillAmount, 1.0f},
		image.GetDrawColor()
	);
}

void UIRenderSystem::DrawText(
	FrameInfo& frameInfo,
	const Rava::UITextContent& text,
	const glm::vec2& min,
	const glm::vec2& max,
	const glm::vec4& color
) {
	auto found = m_preparedTexts.find(&text);
	if (found == m_preparedTexts.end()) {
		return;
	}
	const PreparedText& prepared = found->second;
	const auto& layout           = prepared.layout;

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
			DrawRect(frameInfo, m_glyphAtlas.GetTexture(), {position, position + size}, glyph->uvRect, color);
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
	const UIPushConstants push{m_pixelToClip, rect, uvRect, color};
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
