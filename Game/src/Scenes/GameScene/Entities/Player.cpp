#include "ravapch.h"

#include "Player.h"
#include "Rava/Scene/Components.h"
#include "Rava/Core/Input.h"

void Player::Init() {
	AddComponent<Rava::Component::Model>("Assets/Models/Tokage/tokage.obj");
	AddRigidBody(Rava::PhysicsSystem::ColliderType::Box, false, true)->UpdateMassAndInertia(1.0f);
}

void Player::Update() {
	if (Input::IsKeyPressing(Key::W)) {
		Translate(glm::vec3{0.0f, 0.0f, -5.0f} * Rava::Timestep::DeltaTime());
	}
	if (Input::IsKeyPressing(Key::S)) {
		Translate(glm::vec3{0.0f, 0.0f, 5.0f} * Rava::Timestep::DeltaTime());
	}
	if (Input::IsKeyPressing(Key::A)) {
		Translate(glm::vec3{-5.0f, 0.0f, 0.0f} * Rava::Timestep::DeltaTime());
	}
	if (Input::IsKeyPressing(Key::D)) {
		Translate(glm::vec3{5.0f, 0.0f, 0.0f} * Rava::Timestep::DeltaTime());
	}

	if (Input::IsMouseButtonPressed()) {
		
	}
}

