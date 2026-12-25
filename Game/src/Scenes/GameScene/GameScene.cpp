#include "ravapch.h"

#include "GameScene.h"
#include "Entities/Player.h"

// The entities are in Assets/Scenes/GameScene.json
void GameScene::Init() {
	m_player = FindEntity<Player>("Player");
	m_camera = FindEntity<Rava::Entity>("Camera");
	if (m_player && m_camera) {
		m_cameraOffset = m_camera->GetPosition() - m_player->GetPosition();
	}
}

void GameScene::Update() {
	if (m_player && m_camera) {
		m_camera->SetPosition(m_player->GetPosition() + m_cameraOffset);
	}
}
