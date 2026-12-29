#pragma once

#include <random>

#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Entity.h"
#include "WalkMap.h"

class Rabbit;
class Wolf;
class Carrot;

// A rabbit collects carrots until the time is up, or until the wolf has bitten it too often.
class FarmScene : public Rava::Scene {
   public:
	FarmScene()
		: Rava::Scene("Farm Scene") {}
	~FarmScene() = default;

	virtual void Init() override;
	virtual void Update() override;

   private:
	enum class State {
		Title,
		Playing,
		Result
	};

	State m_state = State::Title;
	float m_time  = 0.0f;  // seconds until the end
	int m_score   = 0;

	Shared<Rabbit> m_rabbit;
	Shared<Wolf> m_wolf;
	std::vector<Shared<Carrot>> m_carrots;
	Shared<Rava::Entity> m_camera;
	glm::vec3 m_cameraOffset{0.0f};  // from the rabbit, as placed in the editor

	Shared<Rava::Entity> m_titleCanvas;
	Shared<Rava::Entity> m_playCanvas;
	Shared<Rava::Entity> m_resultCanvas;

	WalkMap m_walkMap;
	std::mt19937 m_random{std::random_device{}()};

	void StartGame();
	void FinishGame();
	void SetState(State state);
	void CreateCarrot();
	void CollectCarrot(Carrot& carrot);
	void UpdatePlayCanvas();
};
