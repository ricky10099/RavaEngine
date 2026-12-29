#include "ravapch.h"

#include "WalkMap.h"
#include "Rava/Scene/Components.h"

void WalkMap::Build(Rava::Scene& scene, const glm::vec3& start) {
	m_height     = start.y;
	m_targetCell = NOT_REACHED;
	for (int cell = 0; cell < CELL_COUNT; ++cell) {
		m_isFree[cell] = !IsBlocked(scene, GetCenter(cell));
	}

	// the inside of a house or the other side of the fence is free as well, but nobody can go there
	CountSteps(FindNearestFreeCell(start));
	m_freePositions.clear();
	for (int cell = 0; cell < CELL_COUNT; ++cell) {
		m_isFree[cell] = m_steps[cell] != NOT_REACHED;
		if (m_isFree[cell]) {
			m_freePositions.push_back(GetCenter(cell));
		}
	}
}

void WalkMap::SetTarget(const glm::vec3& target) {
	m_target       = target;
	const int cell = FindNearestFreeCell(target);
	if (cell != m_targetCell) {
		m_targetCell = cell;
		CountSteps(cell);
	}
}

glm::vec3 WalkMap::GetNextPoint(const glm::vec3& position) const {
	if (IsLineFree(position, m_target)) {
		return m_target;
	}

	// the furthest cell of the way that can be reached in a straight line, so that it does not walk in steps
	int cell        = FindNearestFreeCell(position);
	glm::vec3 point = GetCenter(cell);
	for (int i = 0; i < MAX_LOOK_AHEAD && cell != m_targetCell; ++i) {
		for (int neighbor : GetFreeNeighbors(cell)) {
			if (m_steps[neighbor] < m_steps[cell]) {
				cell = neighbor;
				break;
			}
		}
		if (!IsLineFree(position, GetCenter(cell))) {
			break;
		}
		point = GetCenter(cell);
	}
	return point;
}

bool WalkMap::IsBlocked(Rava::Scene& scene, const glm::vec3& position) const {
	// With half a cell more on each side, an animal has enough space everywhere in the cell and not only in the middle.
	constexpr float HALF_WIDTH = (ANIMAL_SIZE + CELL_SIZE) / 2.0f;
	const physx::PxBoxGeometry box(HALF_WIDTH, ANIMAL_SIZE / 2.0f, HALF_WIDTH);
	const physx::PxTransform pose(position.x, position.y + GROUND_GAP, position.z);

	for (auto [entity, rigidBody] : scene.GetRegistry().view<Rava::Component::RigidBody>().each()) {
		physx::PxShape* shape = nullptr;
		if (rigidBody.isDynamic || rigidBody.isTrigger || rigidBody.actor->getShapes(&shape, 1) == 0) {
			continue;
		}
		const physx::PxTransform shapePose = physx::PxShapeExt::getGlobalPose(*shape, *rigidBody.actor);
		if (physx::PxGeometryQuery::overlap(box, pose, shape->getGeometry(), shapePose)) {
			return true;
		}
	}
	return false;
}

bool WalkMap::IsLineFree(const glm::vec3& from, const glm::vec3& to) const {
	// Along the line, the corners of a square have to be free, not only its middle. Otherwise the line could touch
	// the corner of a blocked cell, and an animal that comes into it by accident would turn back again and again.
	const int steps = static_cast<int>(glm::distance(from, to) / LINE_GAP) + 1;
	for (int i = 0; i <= steps; ++i) {
		const glm::vec3 position = glm::mix(from, to, static_cast<float>(i) / steps);
		for (const glm::vec2& corner : {glm::vec2{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}}) {
			const int cell = GetCell(position + glm::vec3{corner.x, 0.0f, corner.y} * LINE_GAP);
			if (cell == NOT_REACHED || !m_isFree[cell]) {
				return false;
			}
		}
	}
	return true;
}

void WalkMap::CountSteps(int startCell) {
	m_steps.fill(NOT_REACHED);
	m_steps[startCell] = 0;
	std::deque<int> cells{startCell};
	while (!cells.empty()) {
		const int cell = cells.front();
		cells.pop_front();
		for (int neighbor : GetFreeNeighbors(cell)) {
			if (m_steps[neighbor] == NOT_REACHED) {
				m_steps[neighbor] = m_steps[cell] + 1;
				cells.push_back(neighbor);
			}
		}
	}
}

std::vector<int> WalkMap::GetFreeNeighbors(int cell) const {
	const int x = cell % SIZE;
	const int z = cell / SIZE;
	std::vector<int> neighbors;
	const auto addWhenFree = [&](int neighbor) {
		if (m_isFree[neighbor]) {
			neighbors.push_back(neighbor);
		}
	};
	if (x > 0) {
		addWhenFree(cell - 1);
	}
	if (x < SIZE - 1) {
		addWhenFree(cell + 1);
	}
	if (z > 0) {
		addWhenFree(cell - SIZE);
	}
	if (z < SIZE - 1) {
		addWhenFree(cell + SIZE);
	}
	return neighbors;
}

int WalkMap::GetCell(const glm::vec3& position) const {
	const int x = static_cast<int>(glm::floor(position.x / CELL_SIZE)) + SIZE / 2;
	const int z = static_cast<int>(glm::floor(position.z / CELL_SIZE)) + SIZE / 2;
	return x >= 0 && x < SIZE && z >= 0 && z < SIZE ? z * SIZE + x : NOT_REACHED;
}

int WalkMap::FindNearestFreeCell(const glm::vec3& position) const {
	int nearest           = GetCell(position);
	float nearestDistance = std::numeric_limits<float>::max();
	if (nearest != NOT_REACHED && m_isFree[nearest]) {
		return nearest;
	}

	nearest = 0;
	for (int cell = 0; cell < CELL_COUNT; ++cell) {
		const float distance = glm::distance(position, GetCenter(cell));
		if (m_isFree[cell] && distance < nearestDistance) {
			nearest         = cell;
			nearestDistance = distance;
		}
	}
	return nearest;
}

glm::vec3 WalkMap::GetCenter(int cell) const {
	return {
		(cell % SIZE - SIZE / 2 + 0.5f) * CELL_SIZE,
		m_height,
		(cell / SIZE - SIZE / 2 + 0.5f) * CELL_SIZE,
	};
}
