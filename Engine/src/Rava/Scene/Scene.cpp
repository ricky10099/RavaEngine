#include "ravapch.h"

#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Entity.h"
#include "Rava/Scene/Components.h"

namespace Rava {
void Scene::DestroyEntity(u32 index) {
	m_registry.destroy(m_entities[index]->GetEntityID());
	m_entities.erase(m_entities.begin() + index);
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