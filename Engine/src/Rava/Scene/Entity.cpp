#include "ravapch.h"

#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Entity.h"
#include "Rava/Scene/Components.h"

namespace Rava {
Entity::Entity(entt::entity entity, Scene* scene, std::string_view name)
	: m_entity(entity)
	, m_scene(scene) {
	AddComponent<Component::Name>(name);
	AddComponent<Component::Transform>();
}

//template <typename T, typename... Args>
//T* Entity::AddComponent(Args&&... args) {
//	ENGINE_ASSERT(!HasComponent<T>(), "Entity already has component!");
//
//	//// Check if the component's constructor accepts an Entity
//	//if constexpr (std::is_constructible_v<T, Entity&, Args...>) {
//	//	// Pass the current Entity instance to the component
//	//	return &m_scene->GetRegistry().emplace<T>(m_entity, *this, std::forward<Args>(args)...);
//	//} else {
//	//	// Construct without passing the Entity
//	//	return &m_scene->GetRegistry().emplace<T>(m_entity, std::forward<Args>(args)...);
//	//}
//
//	 return &m_scene->GetRegistry().emplace<T>(m_entity, std::forward<Args>(args)...);
//}
void Entity::OnContactEnter(Entity* other) {
	ENGINE_TRACE("OnContactEnter({0})", other->GetComponent<Component::Name>()->data);
}

void Entity::Destroy() {
	m_scene->DestroyEntity(*this);
}

void Entity::SetName(std::string_view name) {
	GetComponent<Component::Name>()->SetName(name);
}
void Entity::Translate(const glm::vec3& translation) {
	GetComponent<Component::Transform>()->Translate(translation);
}

void Entity::SetPosition(const glm::vec3& position) {
	GetComponent<Component::Transform>()->SetPosition(position);
}

void Entity::SetRotation(const glm::vec3& rotation) {
	GetComponent<Component::Transform>()->SetRotation(rotation);
}

void Entity::SetScale(const glm::vec3& scale) {
	GetComponent<Component::Transform>()->SetScale(scale);
}

glm::vec3 Entity::GetPosition() {
	return GetComponent<Component::Transform>()->position;
}

glm::vec3 Entity::GetRotation() {
	return GetComponent<Component::Transform>()->rotation;
}

glm::vec3 Entity::GetScale() {
	return GetComponent<Component::Transform>()->scale;
}

std::string Entity::GetName() const {
	return m_scene->GetRegistry().get<Component::Name>(m_entity).data;
}
}  // namespace Rava