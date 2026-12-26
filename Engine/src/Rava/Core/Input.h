#pragma once

#include "Rava/Core/KeyCode.h"
#include "Rava/Core/MouseButton.h"

class Input {
   public:
	static bool IsKeyPressing(KeyCode key);  // true while the key is held
	static bool IsKeyPressed(KeyCode key);   // true once, when the key goes down
	static bool IsKeyRepeat(KeyCode key, u32 frameCount = 2);
	static bool IsKeyUp(KeyCode key);

	static bool IsMouseButtonPressing(MouseButton button = Mouse::Button0);
	static bool IsMouseButtonPressed(MouseButton button = Mouse::Button0);
	static bool IsMouseButtonRepeat(MouseButton button = Mouse::Button0, u32 frameCount = 2);
	static bool IsMouseButtonUp(MouseButton button = Mouse::Button0);
	static glm::vec2 GetMousePosition();

	// While it is used by something else, such as a button of the UI, the functions above say that it is not pressed.
	static void SetMouseButtonUsed(MouseButton button, bool isUsed) { m_mouseUsed[static_cast<int>(button)] = isUsed; }

	static float GetMouseX();
	static float GetMouseY();

   private:
	static int GetMouseButtonState(MouseButton button);

	static std::unordered_map<int, bool> m_mouseUsed;
	static std::unordered_map<int, bool> m_keyProcessed;
	static std::unordered_map<int, u32> m_keyHoldFrames;
	static std::unordered_map<int, bool> m_mouseProcessed;
	static std::unordered_map<int, u32> m_mouseHoldFrames;
};
