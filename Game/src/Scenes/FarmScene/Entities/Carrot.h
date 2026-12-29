#pragma once

#include "Rava/Scene/Entity.h"

// Created by FarmScene while the game runs. It gives off a little orange light.
class Carrot : public Rava::Entity {
   public:
	std::function<void(Carrot& carrot)> onCollect;

	Carrot(entt::entity entity, Rava::Scene* scene, std::string_view name)
		: Rava::Entity(entity, scene, name) {}

	virtual void Init() override;
	virtual void Update() override;
	virtual void OnTriggerEnter(Rava::Entity* other) override;

   private:
	static constexpr float LIGHT_HEIGHT = 1.0f;  // meters, at the height of the ground it would not light the ground

	float m_yaw = 0.0f;
};
