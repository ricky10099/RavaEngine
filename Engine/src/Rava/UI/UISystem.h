#pragma once

namespace Rava::Component {
struct Canvas;
}

namespace Rava {
// Finds the button under the mouse, and calls its onClick.
class UISystem {
   public:
	// the enabled ones in the space of the screen, from back to front
	static std::vector<Component::Canvas*> GetScreenCanvases(entt::registry& registry);

	// mouse is in pixels of the screen. isMouseOver is false when something else is in front of the screen.
	void Update(entt::registry& registry, const glm::vec2& screenSize, const glm::vec2& mouse, bool isMouseOver);
	void Stop();

	// since the left mouse button went down on a button of the UI, until it is released
	bool IsMouseUsed() const { return m_isMouseUsed; }

   private:
	bool m_wasMouseDown = true;  // so that holding it since before the start is not a click
	bool m_isMouseUsed  = false;
};
}  // namespace Rava
