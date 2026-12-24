#include "ravapch.h"

#include "GameScene.h"
#include "Rava/Scene/Components.h"
#include "Rava/Core/Input.h"
#include "Rava/Core/Timestep.h"
#include "Rava/Physics/PhysicsSystem.h"
#include "Entities/Player.h"

void GameScene::Init() {
	m_player = CreateEntity<Player>("Player");
	m_player->SetPosition({0.0f, 2.5f, 3.0f});  // above the ground, beside the tree

	m_field = CreateEntity<Rava::Entity>("Field");
	m_field->AddComponent<Rava::Component::Model>("Assets/Models/Field/Field.obj");
	m_field->AddRigidBody(Rava::PhysicsSystem::ColliderType::TriangleMesh, false, false);
	m_tree = CreateEntity<Rava::Entity>("Tree");
	m_tree->AddComponent<Rava::Component::Model>("Assets/Models/Tree/Tree.obj");
	m_tree->AddRigidBody(Rava::PhysicsSystem::ColliderType::Box, false, false);
	m_directionalLight = CreateEntity<Rava::Entity>("Directional Light");
	m_directionalLight->AddComponent<Rava::Component::DirectionalLight>();

	m_camera = CreateEntity<Rava::Entity>("Camera");
	m_camera->AddComponent<Rava::Component::Camera>(true);
	m_camera->SetPosition(m_player->GetPosition() + CAMERA_OFFSET);
	m_camera->SetRotation({glm::radians(-40.0f), 0.0f, 0.0f});
}

void GameScene::Update() {
	m_camera->SetPosition(m_player->GetPosition() + CAMERA_OFFSET);
}
