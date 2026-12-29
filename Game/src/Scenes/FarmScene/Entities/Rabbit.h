#pragma once

#include "FarmAnimal.h"

// The player.
class Rabbit : public FarmAnimal {
   public:
	Rabbit(entt::entity entity, Rava::Scene* scene, std::string_view name)
		: FarmAnimal(entity, scene, name) {}

	virtual void Update() override;
	virtual void Reset() override;

	bool Hurt();  // false when it cannot be bitten yet, after the last time
	int GetHP() const { return m_hp; }

   private:
	static constexpr float BLINK_TIME = 0.1f;  // seconds

	int m_hp         = 0;
	float m_hurtTime = 0.0f;  // seconds until it can be bitten again
};
