#pragma once

#include "FarmAnimal.h"

class Rabbit;

// Chases the rabbit, and rests a moment after each bite.
class Wolf : public FarmAnimal {
   public:
	std::function<void()> onBite;

	Wolf(entt::entity entity, Rava::Scene* scene, std::string_view name)
		: FarmAnimal(entity, scene, name) {}

	virtual void Update() override;
	virtual void Reset() override;

	void SetTarget(const Shared<Rabbit>& rabbit) { m_rabbit = rabbit; }

   private:
	Shared<Rabbit> m_rabbit;
	float m_restTime = 0.0f;  // seconds until it chases again
};
