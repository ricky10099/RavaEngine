#pragma once

#include "Rava/Navigation/NavigationGrid.h"

namespace physx {
class PxScene;
}

namespace Rava {
class Entity;
class Scene {
	friend class Engine;

   public:
	Scene() = delete;
	Scene(std::string_view name)
		: m_name(name) {}
	virtual ~Scene() = default;

	virtual void Init(){};
	virtual void Update(){};
	virtual void Exit(){};

	// Can be used at any time. While the game runs, the first Update of the entity is in the next frame.
	template <typename T>
	Shared<T> CreateEntity(std::string_view name) {
		static_assert(std::is_base_of_v<Entity, T>, "T must be derived from Entity");

		Shared<T> entity = std::make_shared<T>(m_registry.create(), this, name);
		m_entities.push_back(entity);
		return entity;
	}

	void DestroyEntity(u32 index);
	void DestroyEntity(Entity& entity);  // and its children

	// For Init, which runs after the entities of the scene file are created.
	// nullptr, with an error in the log, when there is no entity of that name and class.
	template <typename T>
	Shared<T> FindEntity(std::string_view name) {
		Shared<T> entity = std::dynamic_pointer_cast<T>(FindEntityByName(name));
		if (!entity) {
			ENGINE_ERROR("{0}: there is no entity '{1}' of the class {2}", m_name, name, typeid(T).name());
		}
		return entity;
	}

	std::string_view GetName() const { return m_name; }
	const std::string& GetFilePath() const { return m_filePath; }  // empty when the scene has no file
	void SetFilePath(const std::string& filePath) { m_filePath = filePath; }
	entt::registry& GetRegistry() { return m_registry; };
	std::vector<Shared<Entity>>& GetAllEntities() { return m_entities; }
	const Shared<Entity>& GetEntity(u32 index) { return m_entities[index]; }
	size_t GetEntitySize() { return m_entities.size(); }
	physx::PxScene* GetPxScene() { return m_pxScene; }
	NavigationGrid& GetNavigation() { return m_navigation; }

   protected:
	std::string m_name;
	std::string m_filePath;
	entt::registry m_registry;
	physx::PxScene* m_pxScene = nullptr;
	std::vector<Shared<Entity>> m_entities;
	NavigationGrid m_navigation;  // empty until the scene calls Build, such as in Init

   private:
	bool m_isUpdating = false;  // the code of the game is running, so the list of entities must not get shorter

	void CreatePhysXScene();
	void InitNewEntities();
	void UpdateEntities();
	void MarkDestroyed(Entity& entity);
	void RemoveDestroyedEntities();
	Shared<Entity> FindEntityByName(std::string_view name);

	void ClearScene() {
		m_registry.clear();
		m_pxScene->release();
		m_entities.clear();
	}

	// bool m_isRunning;

	// u32 m_sceneLightsGroupNode = 0;
	// u32 m_lightCounter         = 0;
};
}  // namespace Rava