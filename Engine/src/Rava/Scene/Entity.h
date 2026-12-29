#pragma once

#include <type_traits>

#include "Rava/Scene/Scene.h"

namespace Rava {
namespace Component {
struct Name;
struct Transform;
struct RigidBody;
struct Material;
}  // namespace Component

//class Scene;
class Entity {
	friend class Scene;

   public:
	Entity() = delete;
	Entity(entt::entity entity, Scene* scene, std::string_view name = "Empty Entity");
	Entity(const Entity& other) = default;
	~Entity()                   = default;

	virtual void Init(){};  // when the scene is loaded, or at the end of the update that created the entity
	virtual void Update(){};

	virtual void OnTriggerEnter(Entity* other) {}
	virtual void OnTriggerExit(Entity* other) {}
	virtual void OnContactEnter(Entity* other);
	virtual void OnContactStay(Entity* other) {}
	virtual void OnContactExit(Entity* other) {}

	// Removes the entity from the scene. It stays until the running Update or event of the game is finished.
	// After that, only IsDestroyed can be used by whoever still has a pointer to it.
	void Destroy();
	bool IsDestroyed() const { return m_isDestroyed; }

	void SetName(std::string_view name);

	void Translate(const glm::vec3& translation);
	void SetPosition(const glm::vec3& position);
	void SetRotation(const glm::vec3& rotation);
	void SetScale(const glm::vec3& scale);

	glm::vec3 GetPosition();
	glm::vec3 GetRotation();
	glm::vec3 GetScale();

	// Moves this entity with another one of the scene, and destroys it with that one. It stays where it is in the world,
	// but its position, rotation and scale are relative to the parent from now on.
	// false, with an error in the log, when that is not possible, such as when the parent is a child of this entity.
	bool SetParent(Entity* parent);
	bool SetParent(const Shared<Entity>& parent) { return SetParent(parent.get()); }
	// Follows a bone of the model of the parent, such as a sword in a hand. It is put at the bone, in the same direction,
	// so SetPosition and SetRotation are from there. An empty name follows the parent itself, as above.
	bool SetParent(Entity* parent, const std::string& bone);
	bool SetParent(const Shared<Entity>& parent, const std::string& bone) { return SetParent(parent.get(), bone); }
	void DetachParent();  // it also stays where it is
	bool CanHaveParent(const Entity* parent) const;
	Entity* GetParent() const;  // nullptr when it has none

	// These are the same as without World when the entity has no parent.
	void SetWorldPosition(const glm::vec3& position);
	void SetWorldMatrix(const glm::mat4& matrix);
	glm::vec3 GetWorldPosition() const;
	glm::vec3 GetWorldRotation() const;
	glm::vec3 GetWorldScale() const;
	glm::mat4 GetWorldMatrix() const;

	entt::entity GetEntityID() const { return m_entity; }
	Scene* GetScene() const { return m_scene; }
	std::string GetName() const;


	template <typename T, typename... Args>
	T* AddComponent(Args&&... args) {
		ENGINE_ASSERT(!HasComponent<T>(), "Entity already has component!");
		return &m_scene->GetRegistry().emplace<T>(m_entity, std::forward<Args>(args)...);
	}

	template <typename... Args>
	Component::RigidBody* AddRigidBody(Args&&... args) {
		return AddComponent<Component::RigidBody>(*this, std::forward<Args>(args)...);
	}

	// Add the Model first, because it gets a slot for each material of it.
	Component::Material* AddMaterial();

	template <typename T>
	T* GetComponent() {
		ENGINE_ASSERT(HasComponent<T>(), "Entity does not have component!");
		return &m_scene->GetRegistry().get<T>(m_entity);
	}

	template <typename T>
	void RemoveComponent() {
		ENGINE_ASSERT(HasComponent<T>(), "Entity does not have component!");
		m_scene->GetRegistry().remove<T>(m_entity);
	}

	template <typename T>
	bool HasComponent() {
		return m_scene->GetRegistry().all_of<T>(m_entity);
	}

   protected:
	// EnTT moves components when another entity is destroyed, so do not store pointers to them.
	entt::entity m_entity{entt::null};
	Scene* m_scene = nullptr;

	bool m_isVisible = true;

   private:
	bool m_isInitialized = false;
	bool m_isDestroyed   = false;
};
}  // namespace Rava