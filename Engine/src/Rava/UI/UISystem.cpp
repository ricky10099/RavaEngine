#include "ravapch.h"

#include "Rava/Core/Input.h"
#include "Rava/Scene/Components.h"
#include "Rava/UI/UISystem.h"

namespace Rava {
namespace {
// The element that gets the click, nullptr when there is none.
const UIElement* FindElementAt(
	const std::vector<Component::Canvas*>& canvases, const glm::vec2& screenSize, const glm::vec2& mouse
) {
	for (auto canvas = canvases.rbegin(); canvas != canvases.rend(); ++canvas) {
		const float scale          = (*canvas)->GetScale(screenSize);
		const glm::vec2 canvasSize = screenSize / scale;
		const glm::vec2 position   = mouse / scale;

		for (const auto& element : (*canvas)->elements) {
			// a text does not stop the click, so that it can be put on a button
			auto* image         = dynamic_cast<const UIImage*>(element.get());
			const bool isButton = dynamic_cast<const UIButton*>(image) != nullptr;
			if (!image || !image->enable || !isButton && !image->blocksButtons) {
				continue;
			}
			const auto rect = image->GetRect(canvasSize);
			if (glm::all(glm::greaterThanEqual(position, rect.min)) && glm::all(glm::lessThan(position, rect.max))) {
				return image;
			}
		}
	}
	return nullptr;
}
}  // namespace

std::vector<Component::Canvas*> UISystem::GetScreenCanvases(entt::registry& registry) {
	std::vector<Component::Canvas*> canvases;
	for (auto [entity, canvas] : registry.view<Component::Canvas>().each()) {
		if (canvas.enable && canvas.space == Component::Canvas::Space::Screen && !canvas.elements.empty()) {
			canvases.push_back(&canvas);
		}
	}
	std::ranges::stable_sort(canvases, {}, [](const auto* canvas) { return canvas->order; });
	return canvases;
}

void UISystem::Update(
	entt::registry& registry, const glm::vec2& screenSize, const glm::vec2& mouse, bool isMouseOver
) {
	Input::SetMouseButtonUsed(Mouse::Button0, false);  // to get the real state
	const bool isMouseDown = Input::IsMouseButtonPressing(Mouse::Button0);
	const bool isPress     = isMouseDown && !m_wasMouseDown;
	m_wasMouseDown         = isMouseDown;

	const UIElement* target = isMouseOver ? FindElementAt(GetScreenCanvases(registry), screenSize, mouse) : nullptr;
	if (isPress) {
		m_isMouseUsed = dynamic_cast<const UIButton*>(target) != nullptr;
	} else if (!isMouseDown) {
		m_isMouseUsed = false;
	}
	Input::SetMouseButtonUsed(Mouse::Button0, m_isMouseUsed);  // the game should not react to the same click

	std::function<void()> onClick;
	for (auto [entity, canvas] : registry.view<Component::Canvas>().each()) {
		for (auto& element : canvas.elements) {
			auto* button = dynamic_cast<UIButton*>(element.get());
			if (!button) {
				continue;
			}

			const bool isOver = button == target && button->isInteractable;
			const bool canStayPressed = canvas.enable && button->enable && button->isInteractable;
			button->isPressed         = isOver && isPress || button->isPressed && canStayPressed;
			button->isClicked         = button->isPressed && !isMouseDown && isOver;
			if (button->isClicked) {
				onClick = button->onClick;
			}
			button->isPressed &= isMouseDown;
			// other buttons do not react while the mouse is held
			button->isHovered = isOver && (button->isPressed || !isMouseDown);
		}
	}

	// At the end and from a copy, because it can remove the button or load another scene.
	if (onClick) {
		onClick();
	}
}

void UISystem::Stop() {
	m_wasMouseDown = true;
	m_isMouseUsed  = false;
	Input::SetMouseButtonUsed(Mouse::Button0, false);
}
}  // namespace Rava
