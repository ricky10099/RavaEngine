#include "ravapch.h"

#include "Rabbit.h"
#include "../FarmConfig.h"
#include "Rava/Core/Input.h"
#include "Rava/Core/Timestep.h"

void Rabbit::Update() {
	glm::vec3 direction{0.0f};
	if (m_isPlaying) {
		if (Input::IsKeyPressing(Key::W) || Input::IsKeyPressing(Key::Up)) {
			direction.z -= 1.0f;
		}
		if (Input::IsKeyPressing(Key::S) || Input::IsKeyPressing(Key::Down)) {
			direction.z += 1.0f;
		}
		if (Input::IsKeyPressing(Key::A) || Input::IsKeyPressing(Key::Left)) {
			direction.x -= 1.0f;
		}
		if (Input::IsKeyPressing(Key::D) || Input::IsKeyPressing(Key::Right)) {
			direction.x += 1.0f;
		}
	}
	if (direction != glm::vec3{0.0f}) {
		direction = glm::normalize(direction);  // not faster when two keys are held
	}
	Walk(direction, FarmConfig::RABBIT_SPEED);

	m_hurtTime = m_isPlaying ? glm::max(m_hurtTime - Rava::Timestep::DeltaTime(), 0.0f) : 0.0f;
	SetModelVisible(static_cast<int>(m_hurtTime / BLINK_TIME) % 2 == 0);
}

void Rabbit::Reset() {
	FarmAnimal::Reset();
	m_hp       = FarmConfig::RABBIT_HP;
	m_hurtTime = 0.0f;
}

bool Rabbit::Hurt() {
	if (!m_isPlaying || m_hurtTime > 0.0f) {
		return false;
	}
	--m_hp;
	m_hurtTime = FarmConfig::HURT_TIME;
	return true;
}
