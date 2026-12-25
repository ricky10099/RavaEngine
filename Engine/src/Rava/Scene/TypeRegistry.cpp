#include "ravapch.h"

#include "Rava/Scene/TypeRegistry.h"

namespace Rava {
std::map<std::string, TypeRegistry::SceneFunction> TypeRegistry::s_scenes{
	{"Scene", []() -> Unique<Scene> { return std::make_unique<Scene>("Scene"); }},
};
std::map<std::string, TypeRegistry::EntityFunction> TypeRegistry::s_entities{
	{"Entity",
	 [](Scene& scene, std::string_view entityName) -> Shared<Entity> { return scene.CreateEntity<Entity>(entityName); }},
};
std::unordered_map<std::type_index, std::string> TypeRegistry::s_sceneNames{{typeid(Scene), "Scene"}};
std::unordered_map<std::type_index, std::string> TypeRegistry::s_entityNames{{typeid(Entity), "Entity"}};

Unique<Scene> TypeRegistry::CreateScene(const std::string& name) {
	auto it = s_scenes.find(name);
	return it == s_scenes.end() ? nullptr : it->second();
}

Shared<Entity> TypeRegistry::CreateEntity(const std::string& name, Scene& scene, std::string_view entityName) {
	auto it = s_entities.find(name);
	return it == s_entities.end() ? nullptr : it->second(scene, entityName);
}

std::string TypeRegistry::GetSceneType(const Scene& scene) {
	auto it = s_sceneNames.find(typeid(scene));
	return it == s_sceneNames.end() ? "" : it->second;
}

std::string TypeRegistry::GetEntityType(const Entity& entity) {
	auto it = s_entityNames.find(typeid(entity));
	return it == s_entityNames.end() ? "" : it->second;
}

std::vector<std::string> TypeRegistry::GetEntityTypes() {
	std::vector<std::string> names;
	for (auto& [name, function] : s_entities) {
		names.push_back(name);
	}
	return names;
}
}  // namespace Rava
