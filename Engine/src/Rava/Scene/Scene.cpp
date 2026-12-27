#include "ravapch.h"

#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Entity.h"
#include "Rava/Scene/Components.h"

namespace Rava {
void Scene::DestroyEntity(u32 index) {
	DestroyEntity(*m_entities[index]);
}

void Scene::DestroyEntity(Entity& entity) {
	MarkDestroyed(entity);
	if (!m_isUpdating) {
		RemoveDestroyedEntities();
	}
}

void Scene::MarkDestroyed(Entity& entity) {
	entity.m_isDestroyed = true;
	for (const auto& child : m_entities) {
		if (!child->m_isDestroyed && child->GetParent() == &entity) {
			MarkDestroyed(*child);
		}
	}
}

void Scene::RemoveDestroyedEntities() {
	std::erase_if(m_entities, [this](const Shared<Entity>& entity) {
		if (entity->m_isDestroyed) {
			m_registry.destroy(entity->GetEntityID());
		}
		return entity->m_isDestroyed;
	});
}

void Scene::InitNewEntities() {
	// by index, because Init can create more entities
	for (size_t i = 0; i < m_entities.size(); ++i) {
		Shared<Entity> entity = m_entities[i];
		if (!entity->m_isInitialized && !entity->m_isDestroyed) {
			entity->m_isInitialized = true;
			entity->Init();
		}
	}
}

void Scene::UpdateEntities() {
	// by index, because Update can create more entities
	for (size_t i = 0; i < m_entities.size(); ++i) {
		Shared<Entity> entity = m_entities[i];
		if (entity->m_isInitialized && !entity->m_isDestroyed) {
			entity->Update();
		}
	}
}

Shared<Entity> Scene::FindEntityByName(std::string_view name) {
	for (auto& entity : m_entities) {
		if (entity->GetName() == name) {
			return entity;
		}
	}
	return nullptr;
}

void Scene::CreatePhysXScene() {
	m_pxScene = Engine::s_Instance->GetPhysicsSystem().CreatePhysXScene();
}
}  // namespace Rava