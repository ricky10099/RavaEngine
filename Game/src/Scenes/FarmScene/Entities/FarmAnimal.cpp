#include "ravapch.h"

#include "FarmAnimal.h"
#include "Rava/Core/Timestep.h"
#include "Rava/Scene/Components.h"

void FarmAnimal::Init() {
	m_startPosition = GetPosition();
	for (auto& entity : m_scene->GetAllEntities()) {
		if (entity->GetParent() == this && entity->HasComponent<Rava::Component::Model>()) {
			m_model         = entity.get();
			m_modelPosition = m_model->GetPosition();
			m_yaw           = m_model->GetRotation().y;
		}
	}
}

void FarmAnimal::Reset() {
	SetPosition(m_startPosition);
	Walk(glm::vec3{0.0f}, 0.0f);
	SetModelVisible(true);
}

void FarmAnimal::Walk(const glm::vec3& direction, float speed) {
	// Physics moves it, so that walls stop it. Gravity changes the y of the velocity.
	if (HasComponent<Rava::Component::RigidBody>()) {
		auto* rigidBody = GetComponent<Rava::Component::RigidBody>();
		rigidBody->SetVelocity({direction.x * speed, rigidBody->GetVelocity().y, direction.z * speed});
	}
	if (!m_model) {
		return;
	}

	const float deltaTime = Rava::Timestep::DeltaTime();
	if (direction.x != 0.0f || direction.z != 0.0f) {
		// the models look to +Z, and it turns the short way
		const float difference = std::remainder(glm::atan(direction.x, direction.z) - m_yaw, glm::two_pi<float>());
		m_yaw += difference * glm::min(TURN_SPEED * deltaTime, 1.0f);
		m_hopTime += deltaTime;
	} else {
		m_hopTime = 0.0f;
	}
	const float hop = glm::abs(glm::sin(m_hopTime * HOP_FREQUENCY)) * HOP_HEIGHT;
	m_model->SetRotation({0.0f, m_yaw, 0.0f});
	m_model->SetPosition(m_modelPosition + glm::vec3{0.0f, hop, 0.0f});
}

void FarmAnimal::SetModelVisible(bool isVisible) {
	if (m_model) {
		m_model->GetComponent<Rava::Component::Model>()->enable = isVisible;
	}
}
