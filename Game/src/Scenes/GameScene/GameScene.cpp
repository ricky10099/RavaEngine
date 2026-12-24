#include "ravapch.h"

#include "GameScene.h"
#include "Rava/Scene/Components.h"
#include "Rava/Core/Input.h"
#include "Rava/Core/Timestep.h"
#include "Rava/Physics/PhysicsSystem.h"
#include "Entities/Player.h"

void GameScene::Init() {
	m_player = CreateEntity<Player>("Player");

	m_field = CreateEntity<Rava::Entity>("Field");
	m_field->AddComponent<Rava::Component::Model>("Assets/Models/Field/Field.obj");
	m_field->AddRigidBody(Rava::PhysicsSystem::ColliderType::TriangleMesh, false, false);
	m_tree = CreateEntity<Rava::Entity>("Tree");
	m_tree->AddComponent<Rava::Component::Model>("Assets/Models/Tree/Tree.obj");
	m_tree->AddRigidBody(Rava::PhysicsSystem::ColliderType::Box, false, false);
	m_directionalLight = CreateEntity<Rava::Entity>("Directional Light");
	m_directionalLight->AddComponent<Rava::Component::DirectionalLight>();
}

void GameScene::Update() {}
