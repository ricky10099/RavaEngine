#include "ravapch.h"

#include "Rava/Scene/SceneSerializer.h"
#include "Rava/Scene/TypeRegistry.h"
#include "StartScene.h"
#include "FarmScene/FarmScene.h"
#include "FarmScene/Entities/Rabbit.h"
#include "FarmScene/Entities/Wolf.h"
#include "GameScene/GameScene.h"
#include "GameScene/Entities/Player.h"

Unique<Rava::Scene> CreateStartScene() {
	return Rava::SceneSerializer::Load("Assets/Scenes/FarmScene.json");
}

void RegisterTypes() {
	Rava::TypeRegistry::RegisterScene<GameScene>("GameScene");
	Rava::TypeRegistry::RegisterEntity<Player>("Player");

	Rava::TypeRegistry::RegisterScene<FarmScene>("FarmScene");
	Rava::TypeRegistry::RegisterEntity<Rabbit>("Rabbit");
	Rava::TypeRegistry::RegisterEntity<Wolf>("Wolf");
}
