#include "ravapch.h"

#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Entity.h"
#include "Rava/Scene/Components.h"

namespace Rava {
void Scene::DestroyEntity(u32 index) {
	m_registry.destroy(m_entities[index]->GetEntityID());
	m_entities.erase(m_entities.begin() + index);
}

void Scene::CreatePhysXScene() {
	m_pxScene = Engine::s_Instance->GetPhysicsSystem().CreatePhysXScene();
}
}  // namespace Rava