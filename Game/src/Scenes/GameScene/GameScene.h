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
	static constexpr glm::vec3 CAMERA_OFFSET = {0.0f, 6.0f, 7.0f};  // from the player

	Shared<Player> m_player;
	Shared<Rava::Entity> m_field;
	Shared<Rava::Entity> m_tree;
	Shared<Rava::Entity> m_directionalLight;
	Shared<Rava::Entity> m_camera;
};