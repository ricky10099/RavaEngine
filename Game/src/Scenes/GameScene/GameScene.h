#pragma once

#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Entity.h"

class Player;

class GameScene : public Rava::Scene {
   public:
	GameScene()
		: Rava::Scene("Game Scene") {}
	~GameScene() = default;

	virtual void Init() override;
	virtual void Update() override;

   private:
	Shared<Player> m_player;
	Shared<Rava::Entity> m_camera;
	glm::vec3 m_cameraOffset{0.0f};  // from the player, as placed in the editor
};
