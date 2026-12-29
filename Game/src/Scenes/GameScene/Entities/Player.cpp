#include "ravapch.h"

#include "Player.h"
#include "Rava/Scene/Components.h"
#include "Rava/Core/Input.h"

void Player::Update() {
	glm::vec3 direction{0.0f};
	if (Input::IsKeyPressing(Key::W)) {
		direction.z -= 1.0f;
	}
	if (Input::IsKeyPressing(Key::S)) {
		direction.z += 1.0f;
	}
	if (Input::IsKeyPressing(Key::A)) {
		direction.x -= 1.0f;
	}
	if (Input::IsKeyPressing(Key::D)) {
		direction.x += 1.0f;
	}

	// Physics moves it, so that walls stop it. Gravity changes the y of the velocity.
	if (HasComponent<Rava::Component::RigidBody>()) {
		auto* rigidBody = GetComponent<Rava::Component::RigidBody>();
		rigidBody->SetVelocity({direction.x * SPEED, rigidBody->GetVelocity().y, direction.z * SPEED});
	}

	if (Input::IsMouseButtonPressed()) {
		
	}
}

