#include "ravapch.h"

#include "Carrot.h"
#include "Rabbit.h"
#include "../FarmConfig.h"
#include "Rava/Core/Timestep.h"
#include "Rava/Scene/Components.h"

void Carrot::Init() {
	AddComponent<Rava::Component::Model>("Assets/Models/Carrot/Carrot.obj");
	AddRigidBody(Rava::PhysicsSystem::ColliderType::Box, true);

	// The light is a child, so it is destroyed together with the carrot. Without a radius, only its light can be seen.
	auto light = m_scene->CreateEntity<Rava::Entity>("Carrot Light");
	light->AddComponent<Rava::Component::PointLight>(
		glm::make_vec3(FarmConfig::CARROT_LIGHT_COLOR), FarmConfig::CARROT_LIGHT_POWER, 0.0f
	);
	light->SetParent(this);
	light->SetPosition({0.0f, LIGHT_HEIGHT, 0.0f});
}

void Carrot::Update() {
	// only the model turns, the trigger stays as it is
	m_yaw += FarmConfig::CARROT_TURN_SPEED * Rava::Timestep::DeltaTime();
	GetComponent<Rava::Component::Model>()->SetOffsetRotation({0.0f, m_yaw, 0.0f});
}

void Carrot::OnTriggerEnter(Rava::Entity* other) {
	if (dynamic_cast<Rabbit*>(other) && onCollect) {
		onCollect(*this);
	}
}
