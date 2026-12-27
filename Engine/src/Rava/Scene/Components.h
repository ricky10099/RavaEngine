#pragma once

#include "ravapch.h"
#include "Rava/Core/Engine.h"
#include "Rava/Resources/MeshModel.h"
#include "Rava/Resources/AnimationList.h"
#include "Rava/Scene/Camera.h"
#include "Rava/Physics/PhysicsSystem.h"
#include "Rava/Scene/Entity.h"
#include "Rava/UI/UIElement.h"

namespace Rava::Component {
struct Name {
	std::string data = "Empty Entity";

	Name()            = default;
	Name(const Name&) = default;
	Name(std::string_view name)
		: data(name) {}

	void SetName(std::string_view name) { data = name; }
};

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

	glm::mat3 NormalMatrix() const {
		return glm::mat3_cast(glm::quat(rotation)) * (glm::mat3)glm::scale(glm::mat4(1.0f), 1.0f / scale);
	}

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

	glm::quat GetQuaternion() { return glm::quat(rotation); }

	void Translate(const glm::vec3& translation) { position += translation; }
};

struct Model {
	Shared<MeshModel> model;  // nullptr when the file could not be loaded
	std::string filePath;
	Transform offset{glm::vec3(0.0f)};
	bool enable = true;

	Model()             = delete;
	Model(const Model&) = default;
	Model(std::string_view path)
		: model(MeshModel::CreateMeshModelFromFile(path))
		, filePath(path) {}
	bool HasSkeleton() const { return model && model->HasSkeleton(); }
	void SetOffsetPosition(const glm::vec3& pos) { offset.position = pos; }
	void SetOffsetRotation(const glm::vec3& rot) { offset.rotation = rot; }
	void SetOffsetScale(const glm::vec3& scale) { offset.scale = scale; }
};

struct Animation {
	Unique<AnimationList> animationList;
	std::string filePath;
	u32 selectedIndex = 0;  // clip selected in the editor

	Animation(std::string_view path)
		: animationList(AnimationList::LoadAnimationsFromFile(path))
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

	std::vector<glm::vec3> colliderLines;  // to draw the actor, empty until it is drawn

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

	physx::PxTransform GetPose(const Transform& transform) const {
		return ToTransform(transform.position - offset.position, glm::quat(transform.rotation - offset.rotation));
	}

	void UpdateMassAndInertia(float newDensity) {
		density = newDensity;
		if (density > 0.0f && actor->getType() == physx::PxActorType::eRIGID_DYNAMIC) {
			physx::PxRigidDynamic* rigidBody = reinterpret_cast<physx::PxRigidDynamic*>(actor.get());
			physx::PxRigidBodyExt::updateMassAndInertia(*rigidBody, density);
		}
	}
};

// The UI of the game, on top of the scene. It does not use the Transform of the entity.
struct Canvas {
	bool enable = true;
	// The UI is made for this size of the screen, and scaled to fit in other ones.
	glm::vec2 referenceResolution{1920.0f, 1080.0f};
	int order = 0;                            // canvases with a higher one are in front of the others
	std::vector<Unique<UIElement>> elements;  // images, texts and buttons, the first one is in front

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