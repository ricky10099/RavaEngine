#pragma once

#include "ravapch.h"
#include "Rava/Core/Engine.h"
#include "Rava/Resources/MeshModel.h"
#include "Rava/Resources/ModelPose.h"
#include "Rava/Resources/AnimationList.h"
#include "Rava/Scene/Camera.h"
#include "Rava/Physics/PhysicsSystem.h"
#include "Rava/Scene/Entity.h"
#include "Rava/UI/UIElement.h"
#include "Rava/Audio/AudioSystem.h"

namespace Rava::Component {
struct Name {
	std::string data = "Empty Entity";

	Name()            = default;
	Name(const Name&) = default;
	Name(std::string_view name)
		: data(name) {}

	void SetName(std::string_view name) { data = name; }
};

// Relative to the parent of the entity, or to the world without one.
struct Transform {
	glm::vec3 position = {0.0f, 0.0f, 0.0f};
	glm::vec3 rotation = {0.0f, 0.0f, 0.0f};
	glm::vec3 scale    = {1.0f, 1.0f, 1.0f};

	Transform()                 = default;
	Transform(const Transform&) = default;
	Transform(const glm::vec3& pos)
		: position(pos) {}
	Transform(const glm::vec3& pos, const glm::vec3& rot, const glm::vec3& sca)
		: position(pos)
		, rotation(rot)
		, scale(sca) {}

	glm::mat4 GetTransform() const {
		return glm::translate(glm::mat4(1.0f), position) * glm::toMat4(glm::quat(rotation)) * glm::scale(glm::mat4(1.0f), scale);
	}

	static Transform FromMatrix(const glm::mat4& matrix);

	Transform* SetPosition(const glm::vec3& dstPosition) {
		position = dstPosition;
		return this;
	}
	Transform* SetRotation(const glm::vec3& dstRotation) {
		rotation = dstRotation;
		return this;
	}
	Transform* SetScale(const glm::vec3& dstScale) {
		scale = dstScale;
		return this;
	}

	glm::quat GetQuaternion() const { return glm::quat(rotation); }

	void Translate(const glm::vec3& translation) { position += translation; }
};

// The entity moves with another one. It is added by Entity::SetParent.
struct Parent {
	Entity* entity = nullptr;  // destroying it also destroys the entity with this component
	std::string bone;          // of the model of the parent, such as a hand. Empty follows the parent itself
};

// Where the entity is in the world, together with its parents. Without a parent it is the same as its Transform.
glm::mat4 GetWorldMatrix(const entt::registry& registry, entt::entity entity);
Transform GetWorldTransform(const entt::registry& registry, entt::entity entity);
glm::mat4 GetParentMatrix(const entt::registry& registry, entt::entity entity);  // what the Transform is relative to

struct Model {
	Shared<MeshModel> model;  // the same for every entity with this file. nullptr when it could not be loaded
	Unique<ModelPose> pose;   // the bones of this entity, nullptr when the model has none
	std::string filePath;
	Transform offset{glm::vec3(0.0f)};
	bool enable = true;

	Model() = delete;
	Model(std::string_view path)
		: model(MeshModel::Load(std::string(path)))
		, pose(model && model->HasSkeleton() ? std::make_unique<ModelPose>(*model->GetSkeleton()) : nullptr)
		, filePath(path) {}
	bool HasSkeleton() const { return pose != nullptr; }
	const Bone* FindBone(const std::string& name) const;  // nullptr when there is none
	void SetOffsetPosition(const glm::vec3& pos) { offset.position = pos; }
	void SetOffsetRotation(const glm::vec3& rot) { offset.rotation = rot; }
	void SetOffsetScale(const glm::vec3& scale) { offset.scale = scale; }
};

// Changes how the model of this entity looks. The other entities with the same model file stay as they are.
struct Material {
	// One for each material of the model file, in the order of MeshModel::GetMaterials(), and at least one.
	std::vector<MaterialSlot> slots;

	Material(Entity& entity) { AddMissingSlots(entity); }
	// only move it, as the Canvas
	Material(Material&&) noexcept            = default;
	Material& operator=(Material&&) noexcept = default;
	void AddMissingSlots(Entity& entity);  // for another model, which can have more materials
	void SetColor(const glm::vec4& color);  // of every slot
};

struct Animation {
	Unique<AnimationList> animationList;
	std::string filePath;
	u32 selectedIndex = 0;  // clip selected in the editor

	Animation(std::string_view path)
		: animationList(AnimationList::LoadAnimationsFromFile(std::string(path)))
		, filePath(path) {}
};

struct Camera {
	Rava::Camera view;
	Transform offset{glm::vec3(0.0f)};
	bool mainCamera      = false;
	bool fixedAspect     = false;
	bool smoothTranslate = true;

	Camera()
		: Camera(false) {}
	Camera(bool isCurrentCamera)
		: mainCamera(isCurrentCamera) {}
};

struct PointLight {
	glm::vec3 color      = {1.0f, 1.0f, 1.0f};
	float lightIntensity = 0.2f;
	float radius         = 0.1f;

	PointLight()
		: PointLight({1.0f, 1.0f, 1.0f}){};
	PointLight(glm::vec3 col, float intensity = 0.2f, float radius = 0.1f) {
		color          = col;
		lightIntensity = intensity;
		this->radius   = radius;
	}
};

struct DirectionalLight {
	glm::vec3 color      = {1.0f, 1.0f, 1.0f};
	float lightIntensity = 3.0f;
	glm::vec3 direction  = {-1.0f, -3.0f, -1.0f};  // before the rotation of the Transform

	DirectionalLight()
		: DirectionalLight({1.0f, 1.0f, 1.0f}){};
	DirectionalLight(glm::vec3 col, float intensity = 3.0f, glm::vec3 dir = {-1.0f, -3.0f, -1.0f}) {
		color          = col;
		lightIntensity = intensity;
		direction      = dir;
	}
};

struct RigidBody {
	UniquePx<physx::PxRigidActor> actor = nullptr;
	Transform offset{glm::vec3(0.0f)};
	physx::PxTransform syncedPose{physx::PxIdentity};  // actor pose when it last matched the entity's Transform
	physx::PxMaterial* material = nullptr;
	bool useDefaultMaterial     = false;

	// call CreateActor after changing these
	PhysicsSystem::ColliderType colliderType = PhysicsSystem::ColliderType::Box;
	bool isTrigger                           = false;
	bool isDynamic                           = false;
	float density                            = 0.0f;  // 0 keeps the default mass of PhysX, which is 1
	glm::bvec3 freezeRotation{false};                 // collisions do not turn it around these axes, SetRotation does

	std::vector<glm::vec3> colliderLines;  // to draw the actor, empty until it is drawn

	// How fast colliders that are in each other are pushed apart, in m/s. Without a limit they shoot away.
	static constexpr float MAX_DEPENETRATION_VELOCITY = 3.0f;
	// Space that a dynamic one keeps to the others, in meters. Without it, it trips over the edges of the triangles
	// of a flat ground.
	static constexpr float COLLIDER_GAP = 0.005f;

	RigidBody() = delete;
	NO_COPY(RigidBody)
	RigidBody(
		Entity& entity,
		PhysicsSystem::ColliderType colliderType,
		bool isTrigger                = false,
		bool isDynamic                = false,
		physx::PxMaterial* pxMaterial = nullptr
	);
	~RigidBody();

	void CreateActor(Entity& entity);  // replaces the current actor
	void SetFreezeRotation(const glm::bvec3& axes);

	// In m/s. Unlike a change of the Transform, it does not put the entity into a wall.
	// Only a dynamic one without a parent has a velocity.
	void SetVelocity(const glm::vec3& velocity);
	glm::vec3 GetVelocity() const;

	// The default material belongs to all of them, so this gives it a copy of its own to change.
	physx::PxMaterial& GetOwnMaterial();
	void ResetMaterial();  // back to the default one

	// The parent moves a dynamic one as well, and physics only moves it again after it is detached.
	void SetMovedByParent(bool isMovedByParent);

	physx::PxTransform GetPose(const Transform& transform) const {
		return ToTransform(transform.position - offset.position, glm::quat(transform.rotation - offset.rotation));
	}
	physx::PxTransform GetPose(const entt::registry& registry, entt::entity entity) const;  // also with a parent

	void UpdateMassAndInertia(float newDensity) {
		density = newDensity;
		if (density > 0.0f && actor->getType() == physx::PxActorType::eRIGID_DYNAMIC) {
			physx::PxRigidDynamic* rigidBody = reinterpret_cast<physx::PxRigidDynamic*>(actor.get());
			physx::PxRigidBodyExt::updateMassAndInertia(*rigidBody, density);
		}
	}

   private:
	void ApplyMaterial();  // to the shape of the actor
};

// A sound of the entity, which stops when the entity is destroyed. AudioSystem::PlaySE is for the ones that should not.
struct AudioSource {
	Unique<Sound> sound;  // nullptr when the file could not be loaded
	std::string filePath;
	float volume      = 1.0f;
	bool loop         = false;
	bool playOnStart  = false;  // of the game, or when the entity is created later
	bool is3D         = true;   // from the position of the entity, otherwise it is the same everywhere
	float minDistance = 1.0f;   // from the camera, up to here it is as loud as the volume
	float maxDistance = 30.0f;  // from here it cannot be heard

	bool isWaiting  = false;  // for AudioSystem, which starts it in this frame or when the editor starts to play
	bool hasStarted = false;  // playOnStart is only used once

	AudioSource() = default;
	AudioSource(std::string_view path) { SetFile(std::string(path)); }

	void SetFile(const std::string& path);
	void Play() { isWaiting = sound != nullptr; }  // from the beginning, also when it already plays
	void Stop();
	bool IsPlaying() const { return isWaiting || (sound && sound->IsPlaying()); }
};

// The UI of the game, on top of the scene or at the entity in the world.
struct Canvas {
	enum class Space {
		Screen,
		World  // such as a name or an HP bar, its buttons cannot be clicked
	};

	bool enable = true;
	Space space = Space::Screen;
	// The UI is made for this size of the screen, and scaled to fit in other ones. In the world it is only the shape.
	glm::vec2 referenceResolution{1920.0f, 1080.0f};
	std::vector<Unique<UIElement>> elements;  // images, texts and buttons, the first one is in front

	// only in the space of the screen
	int order = 0;  // canvases with a higher one are in front of the others

	// Only in the space of the world, where the middle of the bottom edge is at the position of the entity + offset.
	glm::vec3 offset{0.0f, 2.0f, 0.0f};  // in meters, also turns with the entity when it is not a billboard
	float worldWidth       = 2.0f;       // of the whole canvas, in meters
	bool isBillboard       = true;       // always faces the camera, otherwise it faces the +Z of the entity
	bool isConstantSize    = false;      // always as large as it is CONSTANT_SIZE_DISTANCE away from the camera
	bool isHiddenByObjects = true;       // by the ones in front of it

	static constexpr float CONSTANT_SIZE_DISTANCE = 10.0f;

	// Only move it. A vector of Unique says that it can be copied, which EnTT would try.
	Canvas()                             = default;
	Canvas(Canvas&&) noexcept            = default;
	Canvas& operator=(Canvas&&) noexcept = default;

	// The pointer can be used until the element is removed. nullptr when there is none of that name.
	UIImage* FindImage(std::string_view name) const { return Find<UIImage>(name); }
	UIText* FindText(std::string_view name) const { return Find<UIText>(name); }
	UIButton* FindButton(std::string_view name) const { return Find<UIButton>(name); }

	template <typename T>
	T* Find(std::string_view name) const {
		for (auto& element : elements) {
			if (T* found = dynamic_cast<T*>(element.get()); found && found->name == name) {
				return found;
			}
		}
		return nullptr;
	}

	// in front of the others
	template <typename T>
	T& Add(const std::string& name) {
		auto element  = std::make_unique<T>();
		element->name = name;
		T& added      = *element;
		elements.insert(elements.begin(), std::move(element));
		return added;
	}

	glm::vec2 GetReferenceSize() const { return glm::max(referenceResolution, glm::vec2{1.0f}); }

	// from the units of the canvas to pixels of the screen
	float GetScale(const glm::vec2& screenSize) const {
		const glm::vec2 scale = screenSize / GetReferenceSize();
		return glm::min(scale.x, scale.y);
	}
};

}  // namespace Rava::Component