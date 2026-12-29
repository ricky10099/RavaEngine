#include "ravapch.h"

#include <fstream>
#include <ranges>
#include <nlohmann/json.hpp>

#include "Rava/Core/Engine.h"
#include "Rava/Core/FileUtils.h"
#include "Rava/Scene/SceneSerializer.h"
#include "Rava/Scene/TypeRegistry.h"
#include "Rava/Scene/Components.h"

namespace Rava {
namespace {
// Increase it when a change makes older files unreadable.
constexpr int FILE_VERSION = 1;

// Keeps the order of the keys, and writes floats as short as possible: 0.1 instead of 0.10000000149011612.
using Json = nlohmann::basic_json<nlohmann::ordered_map, std::vector, std::string, bool, i64, u64, f32>;

const std::vector<std::pair<PhysicsSystem::ColliderType, std::string>> COLLIDER_NAMES{
	{PhysicsSystem::ColliderType::Box, "Box"},
	{PhysicsSystem::ColliderType::Sphere, "Sphere"},
	{PhysicsSystem::ColliderType::Capsule, "Capsule"},
	{PhysicsSystem::ColliderType::Plane, "Plane"},
	{PhysicsSystem::ColliderType::ConvexMesh, "ConvexMesh"},
	{PhysicsSystem::ColliderType::TriangleMesh, "TriangleMesh"},
};

const std::vector<std::pair<physx::PxCombineMode::Enum, std::string>> COMBINE_NAMES{
	{physx::PxCombineMode::eAVERAGE, "Average"},
	{physx::PxCombineMode::eMIN, "Min"},
	{physx::PxCombineMode::eMULTIPLY, "Multiply"},
	{physx::PxCombineMode::eMAX, "Max"},
};

constexpr std::array<std::pair<Material::TextureIndices, const char*>, 5> PICTURE_NAMES{
	{{Material::DIFFUSE_MAP_INDEX, "diffusePicture"},
	 {Material::NORMAL_MAP_INDEX, "normalPicture"},
	 {Material::ROUGHNESS_MAP_INDEX, "roughnessPicture"},
	 {Material::METALLIC_MAP_INDEX, "metallicPicture"},
	 {Material::EMISSIVE_MAP_INDEX, "emissivePicture"}}
};

constexpr const char* SCREEN_SPACE = "Screen";
constexpr const char* WORLD_SPACE  = "World";

// ---------------------------------------- Save ----------------------------------------
Json ToJson(const glm::vec2& vector) {
	return Json::array({vector.x, vector.y});
}

Json ToJson(const glm::vec4& vector) {
	return Json::array({vector.x, vector.y, vector.z, vector.w});
}

Json ToJson(const glm::vec3& vector) {
	return Json::array({vector.x, vector.y, vector.z});
}

// rotations are in radians
Json ToJson(const Component::Transform& transform) {
	Json json;
	json["position"] = ToJson(transform.position);
	json["rotation"] = ToJson(transform.rotation);
	json["scale"]    = ToJson(transform.scale);
	return json;
}

Json ToJson(const Component::Model& model) {
	Json json;
	json["file"]   = model.filePath;
	json["enable"] = model.enable;
	json["offset"] = ToJson(model.offset);
	return json;
}

// only what is changed, the rest comes from the model file
Json ToJson(const Component::Material& material) {
	Json json;
	json["slots"] = Json::array();
	for (const MaterialSlot& slot : material.slots) {
		Json slotJson;
		slotJson["color"] = ToJson(slot.color);
		if (slot.roughness) {
			slotJson["roughness"] = *slot.roughness;
		}
		if (slot.metallic) {
			slotJson["metallic"] = *slot.metallic;
		}
		for (auto& [index, name] : PICTURE_NAMES) {
			if (const auto& picture = slot.GetPicture(index); !picture.filePath.empty()) {
				slotJson[name] = picture.filePath;
			}
		}
		json["slots"].push_back(std::move(slotJson));
	}
	return json;
}

Json ToJson(const Component::Animation& animation) {
	Json json;
	json["file"]          = animation.filePath;
	json["selectedIndex"] = animation.selectedIndex;
	return json;
}

Json ToJson(const Component::Camera& camera) {
	const Camera& view = camera.view;

	Json json;
	json["mainCamera"]         = camera.mainCamera;
	json["smoothTranslate"]    = view.GetIsSmoothTranslate();
	json["offset"]             = ToJson(camera.offset);
	json["projection"]         = view.GetProjectionType() == Camera::ProjectionType::Perspective ? "Perspective" : "Orthographic";
	json["perspectiveFov"]     = view.GetPerspectiveVerticalFOV();
	json["perspectiveNear"]    = view.GetPerspectiveNearClip();
	json["perspectiveFar"]     = view.GetPerspectiveFarClip();
	json["orthographicSize"]   = view.GetOrthographicSize();
	json["orthographicNear"]   = view.GetOrthographicNearClip();
	json["orthographicFar"]    = view.GetOrthographicFarClip();
	json["fixedAspect"]        = camera.fixedAspect;
	if (camera.fixedAspect) {
		json["aspect"] = view.GetAspectRatio();
	}
	return json;
}

Json ToJson(const Component::PointLight& light) {
	Json json;
	json["color"]     = ToJson(light.color);
	json["intensity"] = light.lightIntensity;
	json["radius"]    = light.radius;
	return json;
}

Json ToJson(const Component::DirectionalLight& light) {
	Json json;
	json["color"]     = ToJson(light.color);
	json["intensity"] = light.lightIntensity;
	json["direction"] = ToJson(light.direction);
	return json;
}

Json ToJson(const Component::RigidBody& rigidBody) {
	Json json;
	for (auto& [type, name] : COLLIDER_NAMES) {
		if (type == rigidBody.colliderType) {
			json["collider"] = name;
		}
	}
	json["trigger"]        = rigidBody.isTrigger;
	json["dynamic"]        = rigidBody.isDynamic;
	json["density"]        = rigidBody.density;
	json["offsetPosition"] = ToJson(rigidBody.offset.position);
	json["offsetRotation"] = ToJson(rigidBody.offset.rotation);
	json["freezeRotation"] = Json::array({rigidBody.freezeRotation.x, rigidBody.freezeRotation.y, rigidBody.freezeRotation.z});
	if (!rigidBody.useDefaultMaterial) {
		json["material"]["staticFriction"]  = rigidBody.material->getStaticFriction();
		json["material"]["dynamicFriction"] = rigidBody.material->getDynamicFriction();
		json["material"]["restitution"]     = rigidBody.material->getRestitution();
		for (auto& [mode, name] : COMBINE_NAMES) {
			if (mode == rigidBody.material->getFrictionCombineMode()) {
				json["material"]["frictionCombine"] = name;
			}
			if (mode == rigidBody.material->getRestitutionCombineMode()) {
				json["material"]["restitutionCombine"] = name;
			}
		}
	}
	return json;
}

Json ToJson(const Component::AudioSource& source) {
	Json json;
	json["file"]        = source.filePath;
	json["volume"]      = source.volume;
	json["loop"]        = source.loop;
	json["playOnStart"] = source.playOnStart;
	json["is3D"]        = source.is3D;
	json["minDistance"] = source.minDistance;
	json["maxDistance"] = source.maxDistance;
	return json;
}

Json ToJson(const UIElement& element) {
	auto* image  = dynamic_cast<const UIImage*>(&element);
	auto* text   = dynamic_cast<const UITextContent*>(&element);
	auto* button = dynamic_cast<const UIButton*>(&element);

	Json json;
	json["type"]     = button ? "Button" : text ? "Text" : "Image";
	json["name"]     = element.name;
	json["enable"]   = element.enable;
	json["anchor"]   = ToJson(element.anchor);
	json["position"] = ToJson(element.position);
	json["size"]     = ToJson(element.size);
	json["color"]    = ToJson(element.color);
	if (image) {
		json["file"]       = image->filePath;
		json["fillAmount"] = image->fillAmount;
	}
	if (image && !button) {
		json["blocksButtons"] = image->blocksButtons;
	}
	if (button) {
		json["interactable"]  = button->isInteractable;
		json["hoverColor"]    = ToJson(button->hoverColor);
		json["pressedColor"]  = ToJson(button->pressedColor);
		json["disabledColor"] = ToJson(button->disabledColor);
		json["textColor"]     = ToJson(button->textColor);
	}
	if (text) {
		json["text"]      = text->text;
		json["font"]      = text->fontPath;
		json["fontSize"]  = text->fontSize;
		json["alignment"] = ToJson(text->alignment);
	}
	return json;
}

Json ToJson(const Component::Canvas& canvas) {
	Json json;
	json["enable"]              = canvas.enable;
	json["space"]               = canvas.space == Component::Canvas::Space::World ? WORLD_SPACE : SCREEN_SPACE;
	json["referenceResolution"] = ToJson(canvas.referenceResolution);
	json["order"]               = canvas.order;
	json["offset"]              = ToJson(canvas.offset);
	json["worldWidth"]          = canvas.worldWidth;
	json["billboard"]           = canvas.isBillboard;
	json["constantSize"]        = canvas.isConstantSize;
	json["hiddenByObjects"]     = canvas.isHiddenByObjects;
	json["elements"]            = Json::array();
	for (auto& element : canvas.elements) {
		json["elements"].push_back(ToJson(*element));
	}
	return json;
}

template <typename T>
void SaveComponent(Json& json, const std::string& name, Entity& entity) {
	if (entity.HasComponent<T>()) {
		json[name] = ToJson(*entity.GetComponent<T>());
	}
}

// Puts lists that only contain numbers or true and false, such as positions, on one line.
std::string JoinNumberLists(const std::string& text) {
	std::string result;
	for (size_t i = 0; i < text.size(); ++i) {
		result += text[i];
		// a line break is always part of the layout, inside a string it is written as \n
		if (text[i] != '[' || i + 1 >= text.size() || text[i + 1] != '\n') {
			continue;
		}

		size_t end = text.find_first_not_of("0123456789+-.eE, \t\ntruefals", i + 1);
		if (end != std::string::npos && text[end] == ']') {
			for (++i; i < end; ++i) {
				if (text[i] == ',') {
					result += ", ";
				} else if (!isspace(static_cast<unsigned char>(text[i]))) {
					result += text[i];
				}
			}
			result += ']';
		}
	}
	return result;
}

// ---------------------------------------- Load ----------------------------------------
// The value stays as it is when the file does not have it.
template <typename T>
void Read(const Json& json, const char* key, T& value) {
	if (json.contains(key)) {
		value = json.at(key).get<T>();
	}
}

void Read(const Json& json, const char* key, glm::vec2& value) {
	if (json.contains(key)) {
		const Json& list = json.at(key);
		value            = {list.at(0).get<f32>(), list.at(1).get<f32>()};
	}
}

void Read(const Json& json, const char* key, glm::vec4& value) {
	if (json.contains(key)) {
		const Json& list = json.at(key);
		value            = {list.at(0).get<f32>(), list.at(1).get<f32>(), list.at(2).get<f32>(), list.at(3).get<f32>()};
	}
}

void Read(const Json& json, const char* key, glm::vec3& value) {
	if (json.contains(key)) {
		const Json& list = json.at(key);
		value            = {list.at(0).get<f32>(), list.at(1).get<f32>(), list.at(2).get<f32>()};
	}
}

void Read(const Json& json, const char* key, Component::Transform& value) {
	if (json.contains(key)) {
		const Json& transform = json.at(key);
		Read(transform, "position", value.position);
		Read(transform, "rotation", value.rotation);
		Read(transform, "scale", value.scale);
	}
}

void LoadModel(const Json& json, Entity& entity) {
	auto* model = entity.AddComponent<Component::Model>(json.at("file").get<std::string>());
	Read(json, "enable", model->enable);
	Read(json, "offset", model->offset);

	// it was here before there was a Material component
	glm::vec4 color{1.0f};
	Read(json, "color", color);
	if (color != glm::vec4(1.0f)) {
		entity.AddMaterial()->SetColor(color);
	}
}

void LoadMaterial(const Json& json, Entity& entity) {
	const bool hasMaterial = entity.HasComponent<Component::Material>();
	auto* material         = hasMaterial ? entity.GetComponent<Component::Material>() : entity.AddMaterial();
	const Json& slots      = json.at("slots");
	material->slots.resize(std::max(material->slots.size(), slots.size()));  // the model can have fewer materials than before
	for (size_t i = 0; i < slots.size(); ++i) {
		const Json& slotJson = slots.at(i);
		MaterialSlot& slot   = material->slots[i];
		Read(slotJson, "color", slot.color);
		if (slotJson.contains("roughness")) {
			slot.roughness = slotJson.at("roughness").get<float>();
		}
		if (slotJson.contains("metallic")) {
			slot.metallic = slotJson.at("metallic").get<float>();
		}
		for (auto& [index, name] : PICTURE_NAMES) {
			if (slotJson.contains(name)) {
				slot.SetPicture(index, slotJson.at(name).get<std::string>());
			}
		}
	}
}

void LoadAnimation(const Json& json, Entity& entity) {
	auto* animation = entity.AddComponent<Component::Animation>(json.at("file").get<std::string>());
	Read(json, "selectedIndex", animation->selectedIndex);
	// the file may have fewer clips than before
	if (animation->animationList && animation->selectedIndex >= animation->animationList->Size()) {
		animation->selectedIndex = 0;
	}
}

void LoadCamera(const Json& json, Entity& entity) {
	auto* camera = entity.AddComponent<Component::Camera>();
	Camera& view = camera->view;
	Read(json, "mainCamera", camera->mainCamera);
	Read(json, "fixedAspect", camera->fixedAspect);
	Read(json, "offset", camera->offset);

	bool smoothTranslate = view.GetIsSmoothTranslate();
	Read(json, "smoothTranslate", smoothTranslate);
	view.SetSmoothTranslate(smoothTranslate);

	float value = view.GetPerspectiveVerticalFOV();
	Read(json, "perspectiveFov", value);
	view.SetPerspectiveVerticalFOV(value);
	value = view.GetPerspectiveNearClip();
	Read(json, "perspectiveNear", value);
	view.SetPerspectiveNearClip(value);
	value = view.GetPerspectiveFarClip();
	Read(json, "perspectiveFar", value);
	view.SetPerspectiveFarClip(value);
	value = view.GetOrthographicSize();
	Read(json, "orthographicSize", value);
	view.SetOrthographicSize(value);
	value = view.GetOrthographicNearClip();
	Read(json, "orthographicNear", value);
	view.SetOrthographicNearClip(value);
	value = view.GetOrthographicFarClip();
	Read(json, "orthographicFar", value);
	view.SetOrthographicFarClip(value);
	value = view.GetAspectRatio();
	Read(json, "aspect", value);
	view.SetAspectRatio(value);

	std::string projection = "Perspective";
	Read(json, "projection", projection);
	if (projection != "Perspective" && projection != "Orthographic") {
		throw std::runtime_error("unknown projection '" + projection + "'");
	}
	view.SetProjectionType(
		projection == "Perspective" ? Camera::ProjectionType::Perspective : Camera::ProjectionType::Orthographic
	);
}

void LoadPointLight(const Json& json, Entity& entity) {
	auto* light = entity.AddComponent<Component::PointLight>();
	Read(json, "color", light->color);
	Read(json, "intensity", light->lightIntensity);
	Read(json, "radius", light->radius);
}

void LoadDirectionalLight(const Json& json, Entity& entity) {
	auto* light = entity.AddComponent<Component::DirectionalLight>();
	Read(json, "color", light->color);
	Read(json, "intensity", light->lightIntensity);
	Read(json, "direction", light->direction);
}

physx::PxCombineMode::Enum ReadCombineMode(const Json& json, const char* key) {
	std::string name = "Average";
	Read(json, key, name);
	for (auto& [mode, modeName] : COMBINE_NAMES) {
		if (modeName == name) {
			return mode;
		}
	}
	throw std::runtime_error("unknown " + std::string(key) + " '" + name + "'");
}

void LoadRigidBody(const Json& json, Entity& entity) {
	std::string colliderName = "Box";
	Read(json, "collider", colliderName);
	auto collider = std::find_if(COLLIDER_NAMES.begin(), COLLIDER_NAMES.end(), [&](auto& pair) {
		return pair.second == colliderName;
	});
	if (collider == COLLIDER_NAMES.end()) {
		throw std::runtime_error("unknown collider '" + colliderName + "'");
	}

	bool isTrigger = false;
	bool isDynamic = false;
	Read(json, "trigger", isTrigger);
	Read(json, "dynamic", isDynamic);

	physx::PxMaterial* material = nullptr;
	if (json.contains("material")) {
		auto& physicsSystem    = Engine::s_Instance->GetPhysicsSystem();
		const Json& values     = json.at("material");
		const auto* defaults   = physicsSystem.GetDefaultPxMaterial();
		float staticFriction   = defaults->getStaticFriction();
		float dynamicFriction  = defaults->getDynamicFriction();
		float restitution      = defaults->getRestitution();
		Read(values, "staticFriction", staticFriction);
		Read(values, "dynamicFriction", dynamicFriction);
		Read(values, "restitution", restitution);
		const auto frictionCombine    = ReadCombineMode(values, "frictionCombine");
		const auto restitutionCombine = ReadCombineMode(values, "restitutionCombine");
		material = physicsSystem.GetPhysics().createMaterial(staticFriction, dynamicFriction, restitution);
		material->setFrictionCombineMode(frictionCombine);
		material->setRestitutionCombineMode(restitutionCombine);
	}

	auto* rigidBody = entity.AddRigidBody(collider->first, isTrigger, isDynamic, material);
	Read(json, "offsetPosition", rigidBody->offset.position);
	Read(json, "offsetRotation", rigidBody->offset.rotation);
	float density = 0.0f;
	Read(json, "density", density);
	rigidBody->UpdateMassAndInertia(density);
	std::array<bool, 3> freezeRotation{};
	Read(json, "freezeRotation", freezeRotation);
	rigidBody->SetFreezeRotation({freezeRotation[0], freezeRotation[1], freezeRotation[2]});
}

void LoadAudioSource(const Json& json, Entity& entity) {
	auto* source = entity.AddComponent<Component::AudioSource>(json.at("file").get<std::string>());
	Read(json, "volume", source->volume);
	Read(json, "loop", source->loop);
	Read(json, "playOnStart", source->playOnStart);
	Read(json, "is3D", source->is3D);
	Read(json, "minDistance", source->minDistance);
	Read(json, "maxDistance", source->maxDistance);
}

void LoadTextContent(const Json& json, UITextContent& text) {
	std::string fontPath;
	Read(json, "text", text.text);
	Read(json, "fontSize", text.fontSize);
	Read(json, "alignment", text.alignment);
	Read(json, "font", fontPath);
	text.SetFont(fontPath);
}

Unique<UIElement> LoadUIElement(const Json& json) {
	std::string type = "Image";
	Read(json, "type", type);

	Unique<UIElement> element;
	std::string filePath;
	if (type == "Image" || type == "Button") {
		Unique<UIImage> image;
		if (type == "Button") {
			auto button = std::make_unique<UIButton>();
			Read(json, "interactable", button->isInteractable);
			Read(json, "hoverColor", button->hoverColor);
			Read(json, "pressedColor", button->pressedColor);
			Read(json, "disabledColor", button->disabledColor);
			Read(json, "textColor", button->textColor);
			button->text.clear();  // older files have no text in the button
			LoadTextContent(json, *button);
			image = std::move(button);
		} else {
			image = std::make_unique<UIImage>();
		}
		Read(json, "fillAmount", image->fillAmount);
		Read(json, "blocksButtons", image->blocksButtons);
		Read(json, "file", filePath);
		image->SetFile(filePath);
		element = std::move(image);
	} else if (type == "Text") {
		auto text = std::make_unique<UIText>();
		LoadTextContent(json, *text);
		element = std::move(text);
	} else {
		throw std::runtime_error("unknown UI element '" + type + "'");
	}

	Read(json, "name", element->name);
	Read(json, "enable", element->enable);
	Read(json, "anchor", element->anchor);
	Read(json, "position", element->position);
	Read(json, "size", element->size);
	Read(json, "color", element->color);
	return element;
}

void LoadCanvas(const Json& json, Entity& entity) {
	auto* canvas = entity.AddComponent<Component::Canvas>();
	Read(json, "enable", canvas->enable);
	Read(json, "referenceResolution", canvas->referenceResolution);
	Read(json, "order", canvas->order);
	Read(json, "offset", canvas->offset);
	Read(json, "worldWidth", canvas->worldWidth);
	Read(json, "billboard", canvas->isBillboard);
	Read(json, "constantSize", canvas->isConstantSize);
	Read(json, "hiddenByObjects", canvas->isHiddenByObjects);

	std::string space = SCREEN_SPACE;  // older files do not have it
	Read(json, "space", space);
	if (space != SCREEN_SPACE && space != WORLD_SPACE) {
		throw std::runtime_error("unknown space of a canvas '" + space + "'");
	}
	canvas->space = space == WORLD_SPACE ? Component::Canvas::Space::World : Component::Canvas::Space::Screen;

	// older files only have images
	const char* key = json.contains("elements") ? "elements" : "images";
	if (!json.contains(key)) {
		return;
	}

	std::vector<std::pair<int, Unique<UIElement>>> orderedElements;  // only used by older files
	for (auto& elementJson : json.at(key)) {
		if (elementJson.contains("order")) {
			orderedElements.emplace_back(elementJson.at("order").get<int>(), LoadUIElement(elementJson));
		} else {
			canvas->elements.push_back(LoadUIElement(elementJson));
		}
	}

	// Older files have a number for the order, with the highest and last one in front. Now the first one is in front.
	std::ranges::stable_sort(orderedElements, {}, [](const auto& pair) { return pair.first; });
	for (auto& [order, element] : orderedElements | std::views::reverse) {
		canvas->elements.push_back(std::move(element));
	}
}

struct ComponentLoader {
	std::string name;
	void (*load)(const Json& json, Entity& entity);
};

const std::vector<ComponentLoader> COMPONENT_LOADERS{
	{"Transform", [](const Json& json, Entity& entity) {
		 auto* transform = entity.GetComponent<Component::Transform>();
		 Read(json, "position", transform->position);
		 Read(json, "rotation", transform->rotation);
		 Read(json, "scale", transform->scale);
	 }},
	{"Model", LoadModel},
	{"Material", LoadMaterial},
	{"Animation", LoadAnimation},
	{"Camera", LoadCamera},
	{"PointLight", LoadPointLight},
	{"DirectionalLight", LoadDirectionalLight},
	{"Canvas", LoadCanvas},
	{"AudioSource", LoadAudioSource},
};

// after the parents, because the size of a collider comes from the model and the scale in the world
const std::vector<ComponentLoader> LATE_COMPONENT_LOADERS{
	{"RigidBody", LoadRigidBody},
};

void LoadComponents(const Json& json, Entity& entity, const std::vector<ComponentLoader>& loaders) {
	for (auto& loader : loaders) {
		if (json.contains(loader.name)) {
			loader.load(json.at(loader.name), entity);
		}
	}
}

void LoadEntity(const Json& json, Scene& scene) {
	std::string name = json.at("name").get<std::string>();
	std::string type = "Entity";
	Read(json, "type", type);
	Shared<Entity> entity = TypeRegistry::CreateEntity(type, scene, name);
	if (!entity) {
		throw std::runtime_error("the class '" + type + "' is not registered");
	}

	const Json& components = json.at("components");
	// do not skip an unknown component, it would be lost when the scene is saved again
	for (auto& [componentName, value] : components.items()) {
		const bool known = std::ranges::contains(COMPONENT_LOADERS, componentName, &ComponentLoader::name)
						|| std::ranges::contains(LATE_COMPONENT_LOADERS, componentName, &ComponentLoader::name);
		if (!known) {
			throw std::runtime_error("unknown component '" + componentName + "'");
		}
	}
	LoadComponents(components, *entity, COMPONENT_LOADERS);
}

void LoadParent(const Json& json, Scene& scene, Entity& entity) {
	if (!json.contains("parent")) {
		return;
	}
	const size_t index = json.at("parent").get<size_t>();
	Entity* parent     = index < scene.GetEntitySize() ? scene.GetEntity(static_cast<u32>(index)).get() : nullptr;
	if (!entity.CanHaveParent(parent)) {
		throw std::runtime_error("the entity " + std::to_string(index) + " of the list cannot be its parent");
	}
	std::string bone;
	Read(json, "bone", bone);
	if (!bone.empty()) {
		const auto* model = scene.GetRegistry().try_get<Component::Model>(parent->GetEntityID());
		if (!model || !model->FindBone(bone)) {
			ENGINE_WARN("{0} has no bone {1}, so {2} follows it without a bone", parent->GetName(), bone, entity.GetName());
		}
	}
	entity.AddComponent<Component::Parent>(parent, bone);  // SetParent would change the Transform
}
}  // namespace

std::string SceneSerializer::ToText(Scene& scene) {
	Json json;
	json["version"] = FILE_VERSION;

	std::string sceneType = TypeRegistry::GetSceneType(scene);
	if (sceneType.empty()) {
		ENGINE_WARN("The class of the scene '{0}' is not registered, it is saved without its code", scene.GetName());
		sceneType = "Scene";
	}
	json["type"] = sceneType;

	json["entities"]     = Json::array();
	const auto& entities = scene.GetAllEntities();
	for (auto& entity : entities) {
		std::string entityType = TypeRegistry::GetEntityType(*entity);
		if (entityType.empty()) {
			ENGINE_WARN("The class of the entity '{0}' is not registered, it is saved without its code", entity->GetName());
			entityType = "Entity";
		}

		Json entityJson;
		entityJson["name"] = entity->GetName();
		entityJson["type"] = entityType;
		if (const Entity* parent = entity->GetParent()) {
			// names can be used more than once, so it is the place in this list, from 0
			entityJson["parent"] = std::ranges::find(entities, parent, &Shared<Entity>::get) - entities.begin();
			const auto& bone     = entity->GetComponent<Component::Parent>()->bone;
			if (!bone.empty()) {
				entityJson["bone"] = bone;
			}
		}

		Json components = Json::object();
		SaveComponent<Component::Transform>(components, "Transform", *entity);
		SaveComponent<Component::Model>(components, "Model", *entity);
		SaveComponent<Component::Material>(components, "Material", *entity);
		SaveComponent<Component::Animation>(components, "Animation", *entity);
		SaveComponent<Component::Camera>(components, "Camera", *entity);
		SaveComponent<Component::PointLight>(components, "PointLight", *entity);
		SaveComponent<Component::DirectionalLight>(components, "DirectionalLight", *entity);
		SaveComponent<Component::RigidBody>(components, "RigidBody", *entity);
		SaveComponent<Component::Canvas>(components, "Canvas", *entity);
		SaveComponent<Component::AudioSource>(components, "AudioSource", *entity);
		entityJson["components"] = std::move(components);

		json["entities"].push_back(std::move(entityJson));
	}

	// a name typed in the editor can end with half a character, which must not stop the save
	return JoinNumberLists(json.dump(1, '\t', false, Json::error_handler_t::replace)) + "\n";
}

Unique<Scene> SceneSerializer::FromText(const std::string& text, const std::string& filePath) {
	try {
		const Json json = Json::parse(text);

		int version = json.at("version").get<int>();
		if (version > FILE_VERSION) {
			throw std::runtime_error("the file was saved by a newer version of the engine");
		}

		std::string type    = json.at("type").get<std::string>();
		Unique<Scene> scene = TypeRegistry::CreateScene(type);
		if (!scene) {
			throw std::runtime_error("the scene class '" + type + "' is not registered");
		}

		scene->SetFilePath(filePath);
		const Json& entities   = json.at("entities");
		const auto forEachJson = [&](const auto& load) {
			for (u32 i = 0; i < entities.size(); ++i) {
				try {
					load(entities[i], i);
				} catch (const std::exception& e) {
					const std::string name = entities[i].value("name", std::string("without name"));
					throw std::runtime_error("entity '" + name + "': " + e.what());
				}
			}
		};
		// a parent can be after its children in the list
		forEachJson([&](const Json& entity, u32) { LoadEntity(entity, *scene); });
		forEachJson([&](const Json& entity, u32 i) { LoadParent(entity, *scene, *scene->GetEntity(i)); });
		forEachJson([&](const Json& entity, u32 i) {
			LoadComponents(entity.at("components"), *scene->GetEntity(i), LATE_COMPONENT_LOADERS);
		});
		return scene;
	} catch (const std::exception& e) {
		ENGINE_ERROR("Failed to load the scene {0}: {1}", filePath, e.what());
		return nullptr;
	}
}

Unique<Scene> SceneSerializer::Load(const std::string& filePath) {
	std::ifstream file(Utf8ToPath(filePath), std::ios::binary);
	if (!file) {
		ENGINE_ERROR("Failed to open the scene {0}", filePath);
		return nullptr;
	}

	std::stringstream text;
	text << file.rdbuf();
	return FromText(text.str(), filePath);
}

bool SceneSerializer::Save(Scene& scene, const std::string& filePath) {
	return SaveText(ToText(scene), filePath);
}

bool SceneSerializer::SaveText(const std::string& text, const std::string& filePath) {
	// write another file first, so that the old scene is not lost when something goes wrong
	std::filesystem::path path          = Utf8ToPath(filePath);
	std::filesystem::path temporaryPath = path;
	temporaryPath += ".tmp";

	std::error_code error;
	if (path.has_parent_path()) {
		std::filesystem::create_directories(path.parent_path(), error);
	}

	std::ofstream file(temporaryPath, std::ios::binary);
	file << text;
	file.close();
	if (!file) {
		ENGINE_ERROR("Failed to save the scene {0}", filePath);
		std::filesystem::remove(temporaryPath, error);
		return false;
	}

	std::filesystem::rename(temporaryPath, path, error);
	if (error) {
		ENGINE_ERROR("Failed to save the scene {0}: {1}", filePath, error.message());
		std::filesystem::remove(temporaryPath, error);
		return false;
	}

	ENGINE_INFO("Saved the scene {0}", filePath);
	return true;
}
}  // namespace Rava
