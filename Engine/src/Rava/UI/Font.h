#pragma once

struct stbtt_fontinfo;

namespace Rava {
// A TrueType or OpenType font file. A glyph is the shape of a character, and glyph 0 is shown for missing ones.
class Font {
   public:
	static constexpr const char* DEFAULT_FILE = "Assets/System/Fonts/GenJyuuGothic/GenJyuuGothicX-Monospace-Bold.ttf";

	struct PlacedGlyph {
		int glyph;
		float x;  // from the start of the line
	};

	struct Line {
		std::vector<PlacedGlyph> glyphs;
		float width = 0.0f;
	};

	// In pixels. The baseline of the first line is ascent below the top.
	struct Layout {
		std::vector<Line> lines;
		float ascent     = 0.0f;
		float lineHeight = 0.0f;
	};

	// one byte for each pixel, 255 is completely inside the glyph
	struct Bitmap {
		std::vector<u8> pixels;  // empty for glyphs such as a space
		glm::ivec2 size{0};
		glm::ivec2 offset{0};  // from the point on the baseline to the top left
	};

   public:
	// nullptr when the file could not be loaded. Texts with the same file share the font.
	static Shared<Font> Load(const std::string& filePath);

	Font();
	~Font();

	NO_COPY(Font)

	u32 GetID() const { return m_id; }
	int GetGlyph(u32 character) const;
	Layout CreateLayout(const std::string& text, float pixelHeight) const;
	Bitmap CreateBitmap(int glyph, float pixelHeight) const;

   private:
	bool Init(const std::string& filePath);

	u32 m_id;  // never used again for another font
	std::vector<u8> m_file;
	Unique<stbtt_fontinfo> m_info;
};
}  // namespace Rava
