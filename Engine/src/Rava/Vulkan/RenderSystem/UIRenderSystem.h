#pragma once

#include "Rava/Vulkan/Pipeline.h"
#include "Rava/UI/Font.h"
#include "Rava/UI/GlyphAtlas.h"

namespace Rava {
class UITexture;
struct UIImage;
struct UITextContent;
}  // namespace Rava

namespace Rava::Component {
struct Canvas;
}

namespace Vulkan {
// Draws the canvases on top of the scene.
class UIRenderSystem {
   public:
	UIRenderSystem(VkRenderPass renderPass);
	~UIRenderSystem();

	NO_COPY(UIRenderSystem)

	void Render(FrameInfo& frameInfo, entt::registry& registry, const VkExtent2D& screen);
	// Only one canvas, also when it is disabled, as it looks on a screen of its reference resolution.
	void RenderCanvas(
		FrameInfo& frameInfo,
		const Rava::Component::Canvas& canvas,
		const glm::vec2& position,
		float scale,
		const VkExtent2D& image
	);

   private:
	void CreatePipelineLayout();
	void CreatePipeline(VkRenderPass renderPass);

	// A text in pixels of the screen.
	struct PreparedText {
		Shared<Rava::Font> font;
		Rava::Font::Layout layout;
		u32 glyphHeight  = 0;     // of the glyphs in the atlas
		float glyphScale = 1.0f;  // from there to the screen
	};

	// Where a canvas is drawn.
	struct PlacedCanvas {
		const Rava::Component::Canvas* canvas = nullptr;
		glm::vec2 size{0.0f};      // in units of the canvas
		glm::vec2 position{0.0f};  // of its top left, in pixels
		float scale = 1.0f;        // from units of the canvas to pixels
	};

	void Begin(FrameInfo& frameInfo, const std::vector<PlacedCanvas>& canvases, const VkExtent2D& image);
	void DrawCanvas(FrameInfo& frameInfo, const PlacedCanvas& placed);
	void PrepareTexts(const std::vector<PlacedCanvas>& canvases);
	bool AddGlyphs();

	// min and max are the rectangle of the element in pixels of the screen
	void DrawImage(FrameInfo& frameInfo, const Rava::UIImage& image, const glm::vec2& min, const glm::vec2& max);
	void DrawText(
		FrameInfo& frameInfo,
		const Rava::UITextContent& text,
		const glm::vec2& min,
		const glm::vec2& max,
		const glm::vec4& color
	);
	// rect is left, top, right, bottom in pixels of the screen, and uvRect the same of the texture
	void DrawRect(
		FrameInfo& frameInfo,
		const Rava::UITexture& texture,
		const glm::vec4& rect,
		const glm::vec4& uvRect,
		const glm::vec4& color
	);

	Unique<Pipeline> m_pipeline;
	VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE;
	Shared<Rava::UITexture> m_whiteTexture;  // for images without a file

	glm::mat4 m_screenToClip{1.0f};
	Rava::GlyphAtlas m_glyphAtlas;
	Shared<Rava::Font> m_defaultFont;
	bool m_isDefaultFontLoaded = false;  // also true when that failed, to try it only once
	std::unordered_map<const Rava::UITextContent*, PreparedText> m_preparedTexts;  // of this frame
};
}  // namespace Vulkan
