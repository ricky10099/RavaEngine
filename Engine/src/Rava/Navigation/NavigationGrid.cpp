#include "ravapch.h"

#include "Rava/Navigation/NavigationGrid.h"
#include "Rava/Scene/Components.h"
#include "Rava/Scene/Scene.h"

namespace Rava {
namespace {
struct Obstacle {
	const physx::PxGeometry* geometry;
	physx::PxTransform pose;
};

std::vector<Obstacle> FindObstacles(Scene& scene) {
	std::vector<Obstacle> obstacles;
	const auto& registry = scene.GetRegistry();
	for (auto [entity, rigidBody] : scene.GetRegistry().view<Component::RigidBody>().each()) {
		if (rigidBody.isDynamic || rigidBody.isTrigger) {
			continue;
		}
		// the pose of the actor is still the old one when the entity was moved in this frame
		const physx::PxTransform pose = rigidBody.GetPose(registry, entity);
		std::vector<physx::PxShape*> shapes(rigidBody.actor->getNbShapes());
		rigidBody.actor->getShapes(shapes.data(), static_cast<physx::PxU32>(shapes.size()));
		for (const physx::PxShape* shape : shapes) {
			obstacles.push_back({&shape->getGeometry(), pose * shape->getLocalPose()});
		}
	}
	return obstacles;
}
}  // namespace

void NavigationGrid::Build(Scene& scene, const glm::vec3& start, const NavigationGridSettings& settings) {
	m_countX = 0;
	m_countZ = 0;
	m_isFree.clear();
	m_targets.clear();
	if (settings.cellSize <= 0.0f || settings.size.x <= 0.0f || settings.size.y <= 0.0f) {
		ENGINE_ERROR("{0}: the size of the navigation grid and of its cells has to be more than 0", scene.GetName());
		return;
	}
	m_settings = settings;
	m_countX   = static_cast<int>(glm::ceil(settings.size.x / settings.cellSize));
	m_countZ   = static_cast<int>(glm::ceil(settings.size.y / settings.cellSize));
	m_isFree.resize(static_cast<size_t>(m_countX) * m_countZ);

	// With half a cell more on each side, there is enough space everywhere in the cell and not only in the middle.
	const float halfWidth  = settings.agentRadius + settings.cellSize / 2.0f;
	const float halfHeight = settings.agentHeight / 2.0f;
	const physx::PxBoxGeometry box(halfWidth, halfHeight, halfWidth);
	const std::vector<Obstacle> obstacles = FindObstacles(scene);
	for (int cell = 0; cell < GetCellCount(); ++cell) {
		const glm::vec3 position = GetCenter(cell) + glm::vec3{0.0f, halfHeight + GROUND_GAP, 0.0f};
		const physx::PxTransform pose(ToVec3(position));
		m_isFree[cell] = std::ranges::none_of(obstacles, [&](const Obstacle& obstacle) {
			return physx::PxGeometryQuery::overlap(box, pose, *obstacle.geometry, obstacle.pose);
		});
	}

	const int startCell = FindNearestFreeCell(start);
	if (startCell == NONE) {
		ENGINE_WARN("{0}: the navigation grid has no free place", scene.GetName());
		return;
	}
	const std::vector<int> steps = CountSteps(startCell);
	for (int cell = 0; cell < GetCellCount(); ++cell) {
		m_isFree[cell] = steps[cell] != NONE;
	}
}

glm::vec3 NavigationGrid::GetNextPoint(const glm::vec3& from, const glm::vec3& to) {
	const auto atHeightOfFrom = [&](const glm::vec3& point) { return glm::vec3{point.x, from.y, point.z}; };
	if (IsLineFree(from, to)) {
		return atHeightOfFrom(to);
	}
	int cell             = FindNearestFreeCell(from);
	const int targetCell = FindNearestFreeCell(to);
	if (cell == NONE) {
		return from;
	}

	// the furthest cell of the way that can be reached in a straight line, so that it does not walk in steps
	const std::vector<int>& steps = GetSteps(targetCell);
	glm::vec3 point               = GetCenter(cell);
	for (int i = 0; i < MAX_LOOK_AHEAD && cell != targetCell; ++i) {
		for (int neighbor : GetNeighbors(cell)) {
			if (neighbor != NONE && steps[neighbor] < steps[cell]) {
				cell = neighbor;
				break;
			}
		}
		if (!IsLineFree(from, GetCenter(cell))) {
			break;
		}
		point = GetCenter(cell);
	}
	return atHeightOfFrom(point);
}

std::vector<glm::vec3> NavigationGrid::GetFreePositions() const {
	std::vector<glm::vec3> positions;
	for (int cell = 0; cell < GetCellCount(); ++cell) {
		if (m_isFree[cell]) {
			positions.push_back(GetCenter(cell));
		}
	}
	return positions;
}

const std::vector<int>& NavigationGrid::GetSteps(int targetCell) {
	auto target = std::ranges::find(m_targets, targetCell, &Target::cell);
	if (target == m_targets.end()) {
		if (m_targets.size() == MAX_TARGETS) {
			m_targets.pop_back();
		}
		m_targets.push_back({targetCell, CountSteps(targetCell)});
		target = m_targets.end() - 1;
	}
	std::rotate(m_targets.begin(), target, target + 1);
	return m_targets.front().steps;
}

std::vector<int> NavigationGrid::CountSteps(int targetCell) const {
	std::vector<int> steps(m_isFree.size(), NONE);
	steps[targetCell] = 0;
	std::vector<int> cells{targetCell};
	for (size_t i = 0; i < cells.size(); ++i) {
		const int cell = cells[i];
		for (int neighbor : GetNeighbors(cell)) {
			if (neighbor != NONE && steps[neighbor] == NONE) {
				steps[neighbor] = steps[cell] + 1;
				cells.push_back(neighbor);
			}
		}
	}
	return steps;
}

bool NavigationGrid::IsLineFree(const glm::vec3& from, const glm::vec3& to) const {
	// Along the line, the corners of a square have to be free, not only its middle. Otherwise the line could touch
	// the corner of a blocked cell, and who comes into it by accident would turn back again and again.
	const glm::vec2 start = ToCells(from);
	const glm::vec2 end   = ToCells(to);
	const int count       = static_cast<int>(glm::distance(start, end) / LINE_GAP) + 1;
	for (int i = 0; i <= count; ++i) {
		const glm::vec2 position = glm::mix(start, end, static_cast<float>(i) / count);
		for (const glm::vec2& corner : {glm::vec2{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}}) {
			const int cell = GetCell(position + corner * LINE_GAP);
			if (cell == NONE || !m_isFree[cell]) {
				return false;
			}
		}
	}
	return true;
}

std::array<int, 4> NavigationGrid::GetNeighbors(int cell) const {
	const int x         = cell % m_countX;
	const int z         = cell / m_countX;
	const auto whenFree = [this](bool isInside, int neighbor) { return isInside && m_isFree[neighbor] ? neighbor : NONE; };
	return {
		whenFree(x > 0, cell - 1),
		whenFree(x < m_countX - 1, cell + 1),
		whenFree(z > 0, cell - m_countX),
		whenFree(z < m_countZ - 1, cell + m_countX),
	};
}

glm::vec2 NavigationGrid::ToCells(const glm::vec3& position) const {
	const glm::vec3 fromCenter = (position - m_settings.center) / m_settings.cellSize;
	return {fromCenter.x + m_countX / 2.0f, fromCenter.z + m_countZ / 2.0f};
}

int NavigationGrid::GetCell(const glm::vec2& positionInCells) const {
	const float x = glm::floor(positionInCells.x);
	const float z = glm::floor(positionInCells.y);
	if (x < 0.0f || x >= m_countX || z < 0.0f || z >= m_countZ) {
		return NONE;
	}
	return static_cast<int>(z) * m_countX + static_cast<int>(x);
}

int NavigationGrid::FindNearestFreeCell(const glm::vec3& position) const {
	const glm::vec2 positionInCells = ToCells(position);
	int nearest                     = GetCell(positionInCells);
	if (nearest != NONE && m_isFree[nearest]) {
		return nearest;
	}

	nearest               = NONE;
	float nearestDistance = std::numeric_limits<float>::max();
	for (int cell = 0; cell < GetCellCount(); ++cell) {
		if (!m_isFree[cell]) {
			continue;
		}
		const glm::vec2 center{cell % m_countX + 0.5f, cell / m_countX + 0.5f};
		const float distance = glm::distance(positionInCells, center);
		if (distance < nearestDistance) {
			nearest         = cell;
			nearestDistance = distance;
		}
	}
	return nearest;
}

glm::vec3 NavigationGrid::GetCenter(int cell) const {
	const float x = (cell % m_countX - m_countX / 2.0f + 0.5f) * m_settings.cellSize;
	const float z = (cell / m_countX - m_countZ / 2.0f + 0.5f) * m_settings.cellSize;
	return m_settings.center + glm::vec3{x, 0.0f, z};
}
}  // namespace Rava
