#pragma once

namespace Rava {
class Scene;

struct NavigationGridSettings {
	glm::vec3 center{0.0f};        // of the grid, on the ground
	glm::vec2 size{20.0f, 20.0f};  // along x and z, in meters
	float cellSize    = 0.5f;      // smaller finds narrower ways, but is slower
	float agentRadius = 0.5f;      // half of the width of what walks
	float agentHeight = 1.0f;
};

// The ground in square cells, to know where something that walks has enough space, and its way around obstacles.
// Only for flat ground on one level. The scene has one, see Scene::GetNavigation.
class NavigationGrid {
   public:
	// From the colliders that are not dynamic and not a trigger. Call it again when one of them is changed.
	// Only what can be reached from start is used, or the inside of a closed house would be a place to go to.
	void Build(Scene& scene, const glm::vec3& start, const NavigationGridSettings& settings = {});

	// The point to walk straight to now, on the way to a target, at the height of from.
	// When the target cannot be reached, the way goes to the nearest place that can.
	glm::vec3 GetNextPoint(const glm::vec3& from, const glm::vec3& to);

	std::vector<glm::vec3> GetFreePositions() const;  // on the ground, everywhere that can be reached

	int GetCellCount() const { return static_cast<int>(m_isFree.size()); }  // 0 before Build
	bool IsFree(int cell) const { return m_isFree[cell]; }
	glm::vec3 GetCenter(int cell) const;  // on the ground
	float GetCellSize() const { return m_settings.cellSize; }

   private:
	// The number of steps from every cell to one target. All who go there share it.
	struct Target {
		int cell;
		std::vector<int> steps;
	};

	static constexpr int NONE           = -1;
	static constexpr float GROUND_GAP   = 0.05f;  // meters, so that the ground is not in the way
	static constexpr float LINE_GAP     = 0.2f;   // cells from a straight line to the next blocked cell
	static constexpr int MAX_LOOK_AHEAD = 20;     // cells
	static constexpr size_t MAX_TARGETS = 16;     // the others are counted again when they are needed

	NavigationGridSettings m_settings;
	int m_countX = 0;
	int m_countZ = 0;
	std::vector<bool> m_isFree;
	std::vector<Target> m_targets;  // the last used one is the first

	const std::vector<int>& GetSteps(int targetCell);
	std::vector<int> CountSteps(int targetCell) const;
	bool IsLineFree(const glm::vec3& from, const glm::vec3& to) const;
	std::array<int, 4> GetNeighbors(int cell) const;      // NONE when it is not free
	glm::vec2 ToCells(const glm::vec3& position) const;   // in cells from the corner of the grid
	int GetCell(const glm::vec2& positionInCells) const;  // NONE outside of the grid
	int FindNearestFreeCell(const glm::vec3& position) const;
};
}  // namespace Rava
