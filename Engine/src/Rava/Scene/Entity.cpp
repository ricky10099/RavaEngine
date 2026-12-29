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

bool Entity::CanHaveParent(const Entity* parent) const {
	if (!parent || parent->m_scene != m_scene || parent->IsDestroyed()) {
		return false;
	}
	for (const Entity* entity = parent; entity; entity = entity->GetParent()) {
		if (entity == this) {
			return false;
		}
	}
	return true;
}

bool Entity::SetParent(Entity* parent) {
	return SetParent(parent, "");
}

bool Entity::SetParent(Entity* parent, const std::string& bone) {
	if (!CanHaveParent(parent)) {
		ENGINE_ERROR("{0} cannot be the parent of {1}", parent ? parent->GetName() : "nullptr", GetName());
		return false;
	}
	if (!bone.empty()) {
		const auto* model = m_scene->GetRegistry().try_get<Component::Model>(parent->m_entity);
		if (!model || !model->FindBone(bone)) {
			ENGINE_ERROR("{0} has no bone {1} for {2}", parent->GetName(), bone, GetName());
			return false;
		}
	}

	const glm::mat4 matrix = GetWorldMatrix();
	m_scene->GetRegistry().emplace_or_replace<Component::Parent>(m_entity, parent, bone);
	SetWorldMatrix(matrix);
	if (!bone.empty()) {
		SetPosition(glm::vec3(0.0f));
		SetRotation(glm::vec3(0.0f));
	}
	return true;
}

Component::Material* Entity::AddMaterial() {
	return AddComponent<Component::Material>(*this);
}

void Entity::DetachParent() {
	const glm::mat4 matrix = GetWorldMatrix();
	if (m_scene->GetRegistry().remove<Component::Parent>(m_entity) > 0) {
		SetWorldMatrix(matrix);
	}
}

Entity* Entity::GetParent() const {
	const auto* parent = m_scene->GetRegistry().try_get<Component::Parent>(m_entity);
	return parent ? parent->entity : nullptr;
}

void Entity::SetWorldPosition(const glm::vec3& position) {
	glm::mat4 matrix = GetWorldMatrix();
	matrix[3]        = glm::vec4(position, 1.0f);
	SetWorldMatrix(matrix);
}

void Entity::SetWorldMatrix(const glm::mat4& matrix) {
	const glm::mat4 parentMatrix = Component::GetParentMatrix(m_scene->GetRegistry(), m_entity);
	if (glm::determinant(glm::mat3(parentMatrix)) == 0.0f) {
		return;  // everything is at the same place in a parent with a scale of 0
	}
	*GetComponent<Component::Transform>() = Component::Transform::FromMatrix(glm::inverse(parentMatrix) * matrix);
}

glm::vec3 Entity::GetWorldPosition() const {
	return glm::vec3(GetWorldMatrix()[3]);
}

glm::vec3 Entity::GetWorldRotation() const {
	return Component::GetWorldTransform(m_scene->GetRegistry(), m_entity).rotation;
}

glm::vec3 Entity::GetWorldScale() const {
	return Component::GetWorldTransform(m_scene->GetRegistry(), m_entity).scale;
}

glm::mat4 Entity::GetWorldMatrix() const {
	return Component::GetWorldMatrix(m_scene->GetRegistry(), m_entity);
}

std::string Entity::GetName() const {
	return m_scene->GetRegistry().get<Component::Name>(m_entity).data;
}
}  // namespace Rava