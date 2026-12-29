#include "ravapch.h"

#include "Wolf.h"
#include "Rabbit.h"
#include "../FarmConfig.h"
#include "../WalkMap.h"
#include "Rava/Core/Timestep.h"

void Wolf::Update() {
	m_restTime = glm::max(m_restTime - Rava::Timestep::DeltaTime(), 0.0f);
	if (!m_isPlaying || !m_rabbit || !m_walkMap || m_restTime > 0.0f) {
		Walk(glm::vec3{0.0f}, 0.0f);
		return;
	}

	const glm::vec3 position       = GetPosition();
	const glm::vec3 rabbitPosition = m_rabbit->GetPosition();
	if (glm::distance(position, rabbitPosition) < FarmConfig::WOLF_BITE_DISTANCE && m_rabbit->Hurt()) {
		m_restTime = FarmConfig::WOLF_REST_TIME;
		if (onBite) {
			onBite();
		}
	}

	m_walkMap->SetTarget(rabbitPosition);
	glm::vec3 direction = m_walkMap->GetNextPoint(position) - position;
	direction.y         = 0.0f;
	const bool isThere  = glm::length(direction) < 0.05f;
	Walk(isThere ? glm::vec3{0.0f} : glm::normalize(direction), FarmConfig::WOLF_SPEED);
}

void Wolf::Reset() {
	FarmAnimal::Reset();
	m_restTime = 0.0f;
}

void Wolf::SetTarget(const Shared<Rabbit>& rabbit, WalkMap* walkMap) {
	m_rabbit  = rabbit;
	m_walkMap = walkMap;
}
