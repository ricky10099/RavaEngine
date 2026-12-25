#pragma once

#include <typeindex>

#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Entity.h"

namespace Rava {
// Names the scene and entity classes of the game, so that a scene file can say which class to create.
// The engine registers "Scene" and "Entity" itself.
class TypeRegistry {
   public:
	template <typename T>
	static void RegisterScene(const std::string& name) {
		static_assert(std::is_base_of_v<Scene, T>, "T must be derived from Scene");
		s_sceneNames[typeid(T)] = name;
		s_scenes[name]          = []() -> Unique<Scene> { return std::make_unique<T>(); };
	}

	template <typename T>
	static void RegisterEntity(const std::string& name) {
		static_assert(std::is_base_of_v<Entity, T>, "T must be derived from Entity");
		s_entityNames[typeid(T)] = name;
		s_entities[name]         = [](Scene& scene, std::string_view entityName) -> Shared<Entity> {
			return scene.CreateEntity<T>(entityName);
		};
	}

	// nullptr when the name is not registered
	static Unique<Scene> CreateScene(const std::string& name);
	static Shared<Entity> CreateEntity(const std::string& name, Scene& scene, std::string_view entityName);

	// empty when the class is not registered
	static std::string GetSceneType(const Scene& scene);
	static std::string GetEntityType(const Entity& entity);

	static std::vector<std::string> GetEntityTypes();

   private:
	using SceneFunction  = std::function<Unique<Scene>()>;
	using EntityFunction = std::function<Shared<Entity>(Scene&, std::string_view)>;

	static std::map<std::string, SceneFunction> s_scenes;
	static std::map<std::string, EntityFunction> s_entities;
	static std::unordered_map<std::type_index, std::string> s_sceneNames;
	static std::unordered_map<std::type_index, std::string> s_entityNames;
};
}  // namespace Rava
