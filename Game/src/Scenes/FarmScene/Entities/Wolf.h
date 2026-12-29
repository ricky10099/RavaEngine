#pragma once

#include "FarmAnimal.h"

class Rabbit;
class WalkMap;

// Chases the rabbit, and rests a moment after each bite.
class Wolf : public FarmAnimal {
   public:
	std::function<void()> onBite;

	Wolf(entt::entity entity, Rava::Scene* scene, std::string_view name)
		: FarmAnimal(entity, scene, name) {}

	virtual void Update() override;
	virtual void Reset() override;

	void SetTarget(const Shared<Rabbit>& rabbit, WalkMap* walkMap);

   private:
	Shared<Rabbit> m_rabbit;
	WalkMap* m_walkMap = nullptr;
	float m_restTime   = 0.0f;  // seconds until it chases again
};
