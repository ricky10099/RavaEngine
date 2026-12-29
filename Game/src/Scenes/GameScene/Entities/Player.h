#pragma once

#include "Rava/Scene/Entity.h"

class Player : public Rava::Entity {
   public:
	Player(entt::entity entity, Rava::Scene* scene, std::string_view name)
		: Rava::Entity(entity, scene, name) {}

	virtual void Update() override;

   private:
	static constexpr float SPEED = 5.0f;  // m/s
};