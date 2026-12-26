#pragma once

namespace Rava {
class Font;
class UITexture;

// One texture with all glyphs that are on the screen, each in the size that it is shown.
class GlyphAtlas {
   public:
	struct Glyph {
		glm::vec4 uvRect{0.0f};  // left, top, right, bottom in the texture
		glm::vec2 size{0.0f};    // in pixels, zero for glyphs such as a space
		glm::vec2 offset{0.0f};  // from the point on the baseline to the top left
	};

	GlyphAtlas();

	NO_COPY(GlyphAtlas)

	// Returns false when there is no space left.
	bool Add(const Font& font, int glyph, u32 pixelHeight);
	// nullptr when it was not added
	const Glyph* Find(const Font& font, int glyph, u32 pixelHeight) const;

	void Clear();
	bool Grow();  // also clears it, returns false when it already has the largest size

	void UpdateTexture();  // call it after adding glyphs, before drawing
	const UITexture& GetTexture() const { return *m_texture; }

   private:
	static constexpr int START_SIZE = 512;
	static constexpr int MAX_SIZE   = 4096;

	using Key = std::tuple<u32, int, u32>;  // font, glyph, height

	std::map<Key, Glyph> m_glyphs;
	std::vector<u8> m_pixels;
	int m_size = START_SIZE;
	glm::ivec2 m_next{0};  // where the next glyph goes, from left to right in rows
	int m_rowHeight = 0;
	bool m_isChanged = true;
	Shared<UITexture> m_texture;
};
}  // namespace Rava
