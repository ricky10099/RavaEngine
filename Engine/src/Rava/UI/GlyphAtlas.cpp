#include "ravapch.h"

#include "Rava/UI/Font.h"
#include "Rava/UI/GlyphAtlas.h"
#include "Rava/UI/UITexture.h"

namespace Rava {
GlyphAtlas::GlyphAtlas() {
	Clear();
}

void GlyphAtlas::Clear() {
	m_glyphs.clear();
	m_pixels.assign(static_cast<size_t>(m_size) * m_size, 0);
	m_next      = {0, 0};
	m_rowHeight = 0;
	m_isChanged = true;
}

bool GlyphAtlas::Grow() {
	if (m_size >= MAX_SIZE) {
		return false;
	}
	m_size *= 2;
	Clear();
	return true;
}

const GlyphAtlas::Glyph* GlyphAtlas::Find(const Font& font, int glyph, u32 pixelHeight) const {
	auto found = m_glyphs.find({font.GetID(), glyph, pixelHeight});
	return found == m_glyphs.end() ? nullptr : &found->second;
}

bool GlyphAtlas::Add(const Font& font, int glyph, u32 pixelHeight) {
	if (Find(font, glyph, pixelHeight)) {
		return true;
	}

	constexpr int GAP         = 1;  // so that the filter does not reach the next glyph
	const Font::Bitmap bitmap = font.CreateBitmap(glyph, static_cast<float>(pixelHeight));
	const glm::ivec2 size     = bitmap.size;

	glm::ivec2 position = m_next;
	int rowHeight       = m_rowHeight;
	if (position.x + size.x + GAP > m_size) {
		position  = {0, position.y + rowHeight};
		rowHeight = 0;
	}
	if (position.x + size.x + GAP > m_size || position.y + size.y + GAP > m_size) {
		return false;
	}

	for (int y = 0; y < size.y; ++y) {
		const auto row = bitmap.pixels.begin() + y * size.x;
		std::copy(row, row + size.x, m_pixels.begin() + static_cast<size_t>(position.y + y) * m_size + position.x);
	}
	if (size.x > 0) {
		m_next      = {position.x + size.x + GAP, position.y};
		m_rowHeight = std::max(rowHeight, size.y + GAP);
		m_isChanged = true;
	}

	const glm::vec2 uvMin = glm::vec2(position) / static_cast<float>(m_size);
	const glm::vec2 uvMax = glm::vec2(position + size) / static_cast<float>(m_size);
	m_glyphs[{font.GetID(), glyph, pixelHeight}] = {{uvMin, uvMax}, size, bitmap.offset};
	return true;
}

void GlyphAtlas::UpdateTexture() {
	if (!m_isChanged) {
		return;
	}
	m_isChanged = false;

	// white, so that the color of the text can be multiplied
	std::vector<u32> colors(m_pixels.size());
	std::transform(m_pixels.begin(), m_pixels.end(), colors.begin(), [](u8 alpha) { return alpha << 24 | 0xffffffu; });
	m_texture = UITexture::Create(m_size, m_size, colors.data());
}
}  // namespace Rava
