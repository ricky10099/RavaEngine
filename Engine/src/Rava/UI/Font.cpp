#include "ravapch.h"

#include <fstream>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <stb/stb_truetype.h>

#include "Rava/Core/FileUtils.h"
#include "Rava/UI/Font.h"

namespace Rava {
namespace {
constexpr u32 INVALID_CHARACTER = 0xfffd;

// Reads one character of UTF-8 text and moves index behind it.
u32 ReadCharacter(const std::string& text, size_t& index) {
	const u8 first = static_cast<u8>(text[index++]);
	if (first < 0x80) {
		return first;
	}

	const int length = first >= 0xf0 && first < 0xf8 ? 4 : first >= 0xe0 && first < 0xf0 ? 3 : first >= 0xc0 && first < 0xe0 ? 2 : 0;
	if (length == 0) {
		return INVALID_CHARACTER;
	}

	u32 character = first & (0x7f >> length);
	for (int i = 1; i < length; ++i) {
		if (index >= text.size() || (static_cast<u8>(text[index]) & 0xc0) != 0x80) {
			return INVALID_CHARACTER;
		}
		character = character << 6 | (static_cast<u8>(text[index++]) & 0x3f);
	}
	return character;
}
}  // namespace

Font::Font()
	: m_info(std::make_unique<stbtt_fontinfo>()) {
	static u32 s_nextID = 0;
	m_id                = s_nextID++;
}

Font::~Font() {}

Shared<Font> Font::Load(const std::string& filePath) {
	static std::unordered_map<std::string, Weak<Font>> s_loadedFonts;

	if (Shared<Font> font = s_loadedFonts[filePath].lock()) {
		return font;
	}

	Shared<Font> font = std::make_shared<Font>();
	if (!font->Init(filePath)) {
		ENGINE_ERROR("Font: Couldn't load file {0}", filePath);
		return nullptr;
	}
	s_loadedFonts[filePath] = font;
	return font;
}

bool Font::Init(const std::string& filePath) {
	std::error_code error;
	const auto size = std::filesystem::file_size(Utf8ToPath(filePath), error);
	if (error || size < 12) {  // the size of the header
		return false;
	}
	m_file.resize(static_cast<size_t>(size));
	std::ifstream file(Utf8ToPath(filePath), std::ios::binary);
	if (!file.read(reinterpret_cast<char*>(m_file.data()), m_file.size())) {
		return false;
	}

	const int offset = stbtt_GetFontOffsetForIndex(m_file.data(), 0);
	return offset >= 0 && stbtt_InitFont(m_info.get(), m_file.data(), offset);
}

int Font::GetGlyph(u32 character) const {
	return stbtt_FindGlyphIndex(m_info.get(), static_cast<int>(character));
}

Font::Layout Font::CreateLayout(const std::string& text, float pixelHeight) const {
	const float scale = stbtt_ScaleForPixelHeight(m_info.get(), pixelHeight);

	int ascent  = 0;
	int descent = 0;
	int lineGap = 0;
	stbtt_GetFontVMetrics(m_info.get(), &ascent, &descent, &lineGap);

	Layout layout;
	layout.ascent     = ascent * scale;
	layout.lineHeight = (ascent - descent + lineGap) * scale;
	layout.lines.emplace_back();

	int previous = 0;
	for (size_t i = 0; i < text.size();) {
		const u32 character = ReadCharacter(text, i);
		if (character == '\n') {
			layout.lines.emplace_back();
			previous = 0;
			continue;
		}
		if (character < ' ') {
			continue;
		}

		Line& line      = layout.lines.back();
		const int glyph = GetGlyph(character);
		int advance     = 0;
		stbtt_GetGlyphHMetrics(m_info.get(), glyph, &advance, nullptr);
		if (previous != 0) {
			line.width += stbtt_GetGlyphKernAdvance(m_info.get(), previous, glyph) * scale;
		}
		line.glyphs.push_back({glyph, line.width});
		line.width += advance * scale;
		previous = glyph;
	}
	return layout;
}

Font::Bitmap Font::CreateBitmap(int glyph, float pixelHeight) const {
	const float scale = stbtt_ScaleForPixelHeight(m_info.get(), pixelHeight);

	glm::ivec2 min{0};
	glm::ivec2 max{0};
	stbtt_GetGlyphBitmapBox(m_info.get(), glyph, scale, scale, &min.x, &min.y, &max.x, &max.y);

	Bitmap bitmap;
	if (max.x <= min.x || max.y <= min.y) {
		return bitmap;
	}
	bitmap.size   = max - min;
	bitmap.offset = min;
	bitmap.pixels.resize(static_cast<size_t>(bitmap.size.x) * bitmap.size.y);
	stbtt_MakeGlyphBitmap(
		m_info.get(), bitmap.pixels.data(), bitmap.size.x, bitmap.size.y, bitmap.size.x, scale, scale, glyph
	);
	return bitmap;
}
}  // namespace Rava
