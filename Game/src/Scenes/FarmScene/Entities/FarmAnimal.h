#pragma once

#include "Rava/Scene/Entity.h"

// An animal that walks on the farm. Its collider is a box of 1 m that never turns, so that turning around next to
// a wall does not put it into the wall. The model is on a child, which turns and hops.
class FarmAnimal : public Rava::Entity {
   public:
	FarmAnimal(entt::entity entity, Rava::Scene* scene, std::string_view name)
		: Rava::Entity(entity, scene, name) {}

	virtual void Init() override;
	virtual void Reset();  // back to where it is placed in the scene
	void SetPlaying(bool isPlaying) { m_isPlaying = isPlaying; }  // otherwise it stands still

   protected:
	bool m_isPlaying = false;

	void Walk(const glm::vec3& direction, float speed);  // in every frame, {0, 0, 0} to stand still
	void SetModelVisible(bool isVisible);

   private:
	static constexpr float TURN_SPEED    = 12.0f;  // higher is faster
	static constexpr float HOP_HEIGHT    = 0.2f;   // meters
	static constexpr float HOP_FREQUENCY = 10.0f;

	Rava::Entity* m_model = nullptr;  // the child with the model
	glm::vec3 m_startPosition{0.0f};
	glm::vec3 m_modelPosition{0.0f};
	float m_yaw     = 0.0f;
	float m_hopTime = 0.0f;
};
