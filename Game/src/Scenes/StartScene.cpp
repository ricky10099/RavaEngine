#include "ravapch.h"

#include "StartScene.h"
#include "GameScene/GameScene.h"

Unique<Rava::Scene> CreateStartScene() {
	return std::make_unique<GameScene>();
}
