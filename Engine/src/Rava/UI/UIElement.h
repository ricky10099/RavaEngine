#pragma once

namespace Rava {
class Font;
class UITexture;

// A rectangle on a Component::Canvas. The units are pixels of the reference resolution of the canvas,
// x to the right and y down.
struct UIElement {
	struct Rect {
		glm::vec2 min;  // top left
		glm::vec2 max;  // bottom right
	};

	std::string name = "Element";
	bool enable      = true;

	// {0, 0} is the top left of the canvas and {1, 1} the bottom right. The same point of the element is put there,
	// so an element at the bottom right stays completely on the canvas when position is zero.
	glm::vec2 anchor{0.0f, 0.0f};
	glm::vec2 position{0.0f, 0.0f};  // moves it away from the anchor
	glm::vec2 size{100.0f, 100.0f};
	glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};

	virtual ~UIElement() = default;

	Rect GetRect(const glm::vec2& canvasSize) const {
		const glm::vec2 min = anchor * (canvasSize - size) + position;
		return {min, min + size};
	}
};

struct UIImage : UIElement {
	std::string filePath;       // empty for a rectangle in one color
	Shared<UITexture> texture;  // nullptr without a file, or when it could not be loaded
	float fillAmount = 1.0f;    // from 0 to 1, how much is shown from the left, such as for an HP bar

	UIImage() { name = "Image"; }

	void SetFile(const std::string& path);
};

struct UIText : UIElement {
	std::string text = "Text";  // UTF-8, with \n for a new line
	std::string fontPath;       // empty for Font::DEFAULT_FILE
	Shared<Font> font;          // nullptr without a file, or when it could not be loaded
	float fontSize = 40.0f;     // the height of the tallest characters, from top to bottom

	// Where the text is in the rectangle, {0, 0} is the top left and {1, 1} the bottom right.
	// The text is not cut off or wrapped when it is larger than that.
	glm::vec2 alignment{0.0f, 0.5f};

	UIText() {
		name = "Text";
		size = {400.0f, 60.0f};
	}

	void SetFont(const std::string& path);
};
}  // namespace Rava
