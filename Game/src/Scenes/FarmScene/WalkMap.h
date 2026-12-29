#pragma once

#include "Rava/Scene/Scene.h"

// The farm in cells of 0.5 m, to know where an animal has enough space to stand.
// The wolf finds its way around trees and houses with it, and the carrots a place that can be reached.
class WalkMap {
   public:
	// From the colliders of the scene that do not move. start is a place in the middle of an animal, and only
	// what can be reached from there is used.
	void Build(Rava::Scene& scene, const glm::vec3& start);

	void SetTarget(const glm::vec3& target);
	glm::vec3 GetNextPoint(const glm::vec3& position) const;  // to walk straight to, on the way to the target
	const std::vector<glm::vec3>& GetFreePositions() const { return m_freePositions; }

   private:
	static constexpr int SIZE            = 40;          // cells on each side, with the middle of the farm in the middle
	static constexpr int CELL_COUNT      = SIZE * SIZE;
	static constexpr float CELL_SIZE     = 0.5f;        // meters
	static constexpr float ANIMAL_SIZE   = 1.0f;        // of the colliders of the rabbit and the wolf
	static constexpr float GROUND_GAP    = 0.05f;       // so that the ground is not in the way
	static constexpr float LINE_GAP      = 0.1f;        // meters from a straight line to the next blocked cell
	static constexpr int MAX_LOOK_AHEAD  = 20;          // cells
	static constexpr int NOT_REACHED     = -1;

	std::array<bool, CELL_COUNT> m_isFree{};
	std::array<int, CELL_COUNT> m_steps{};  // to the target, or NOT_REACHED
	std::vector<glm::vec3> m_freePositions;
	glm::vec3 m_target{0.0f};
	int m_targetCell = NOT_REACHED;
	float m_height   = 0.0f;

	bool IsBlocked(Rava::Scene& scene, const glm::vec3& position) const;
	bool IsLineFree(const glm::vec3& from, const glm::vec3& to) const;
	void CountSteps(int startCell);
	std::vector<int> GetFreeNeighbors(int cell) const;
	int GetCell(const glm::vec3& position) const;
	int FindNearestFreeCell(const glm::vec3& position) const;
	glm::vec3 GetCenter(int cell) const;
};
