#pragma once

#include "Rava/Scene/Entity.h"

class Player : public Rava::Entity {
   public:
	Player(entt::entity entity, Rava::Scene* scene, std::string_view name)
		: Rava::Entity(entity, scene, name) {}

	virtual void Init() override;
	virtual void Update() override;
};