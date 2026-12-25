#include "ravapch.h"

#include "Rava/Scene/SceneSerializer.h"
#include "Rava/Scene/TypeRegistry.h"
#include "StartScene.h"
#include "GameScene/GameScene.h"
#include "GameScene/Entities/Player.h"

Unique<Rava::Scene> CreateStartScene() {
	return Rava::SceneSerializer::Load("Assets/Scenes/GameScene.json");
}

void RegisterTypes() {
	Rava::TypeRegistry::RegisterScene<GameScene>("GameScene");
	Rava::TypeRegistry::RegisterEntity<Player>("Player");
}
