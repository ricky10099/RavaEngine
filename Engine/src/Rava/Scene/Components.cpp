#include "ravapch.h"

#include "Rava/Scene/Components.h"

namespace Rava::Component {
namespace {
glm::vec3 GetScale(const glm::mat4& matrix) {
	const glm::vec3 scale{glm::length(matrix[0]), glm::length(matrix[1]), glm::length(matrix[2])};
	return glm::determinant(glm::mat3(matrix)) < 0.0f ? -scale : scale;  // it can be mirrored
}

glm::mat4 RemoveScale(const glm::mat4& matrix) {
	const glm::vec3 scale = GetScale(matrix);
	const bool hasZero    = scale.x == 0.0f || scale.y == 0.0f || scale.z == 0.0f;
	return hasZero ? matrix : glm::scale(matrix, 1.0f / scale);
}
}  // namespace

Transform Transform::FromMatrix(const glm::mat4& matrix) {
	Transform transform;
	transform.position = glm::vec3(matrix[3]);
	transform.scale    = GetScale(matrix);
	if (transform.scale.x != 0.0f && transform.scale.y != 0.0f && transform.scale.z != 0.0f) {
		transform.rotation = glm::eulerAngles(glm::quat_cast(glm::mat3(RemoveScale(matrix))));
	}
	return transform;
}

glm::mat4 GetWorldMatrix(const entt::registry& registry, entt::entity entity) {
	const glm::mat4 matrix = registry.get<Transform>(entity).GetTransform();
	return registry.all_of<Parent>(entity) ? GetParentMatrix(registry, entity) * matrix : matrix;
}

Transform GetWorldTransform(const entt::registry& registry, entt::entity entity) {
	return registry.all_of<Parent>(entity) ? Transform::FromMatrix(GetWorldMatrix(registry, entity))
										   : registry.get<Transform>(entity);
}

glm::mat4 GetParentMatrix(const entt::registry& registry, entt::entity entity) {
	const auto* parent = registry.try_get<Parent>(entity);
	if (!parent) {
		return glm::mat4(1.0f);
	}

	const entt::entity parentEntity = parent->entity->GetEntityID();
	const glm::mat4 matrix          = GetWorldMatrix(registry, parentEntity);
	const auto* model               = parent->bone.empty() ? nullptr : registry.try_get<Model>(parentEntity);
	const Bone* bone                = model ? model->FindBone(parent->bone) : nullptr;
	if (!bone) {
		return matrix;
	}
	// The bones of a file can have any scale, such as 0.01, which is not for the things that follow them.
	return matrix * RemoveScale(model->offset.GetTransform() * bone->globalTransform);
}

void Material::AddMissingSlots(Entity& entity) {
	const auto* model  = entity.HasComponent<Model>() ? entity.GetComponent<Model>()->model.get() : nullptr;
	const size_t count = model ? model->GetMaterials().size() : 0;
	slots.resize(std::max({slots.size(), count, size_t{1}}));
}

void Material::SetColor(const glm::vec4& color) {
	for (MaterialSlot& slot : slots) {
		slot.color = color;
	}
}

const Bone* Model::FindBone(const std::string& name) const {
	if (!HasSkeleton()) {
		return nullptr;
	}
	const Skeleton& skeleton = pose->skeleton;
	const auto found         = skeleton.boneMap.find(name);
	return found == skeleton.boneMap.end() ? nullptr : &skeleton.bones[found->second];
}

RigidBody::RigidBody(
	Entity& entity, PhysicsSystem::ColliderType colliderType, bool isTrigger, bool isDynamic, physx::PxMaterial* pxMaterial
)
	: colliderType(colliderType)
	, isTrigger(isTrigger)
	, isDynamic(isDynamic) {
	if (pxMaterial) {
		material = pxMaterial;
	} else {
		material           = Engine::s_Instance->GetPhysicsSystem().GetDefaultPxMaterial();
		useDefaultMaterial = true;
	}

	CreateActor(entity);
}

void RigidBody::CreateActor(Entity& entity) {
	physx::PxTransform localTm(GetPose(entity.GetScene()->GetRegistry(), entity.GetEntityID()));
	syncedPose = localTm;
	colliderLines.clear();

	if (isDynamic) {
		actor           = WrapUnique(Engine::s_Instance->GetPhysicsSystem().GetPhysics().createRigidDynamic(localTm));
		actor->userData = reinterpret_cast<void*>(&entity);
	} else {
		actor           = WrapUnique(Engine::s_Instance->GetPhysicsSystem().GetPhysics().createRigidStatic(localTm));
		actor->userData = reinterpret_cast<void*>(&entity);
	}

	auto flags =
		physx::PxShapeFlag::eVISUALIZATION | physx::PxShapeFlag::eSCENE_QUERY_SHAPE | physx::PxShapeFlag::eSIMULATION_SHAPE;
	if (isTrigger) {
		flags = physx::PxShapeFlag::eTRIGGER_SHAPE;
	}

	glm::vec3 lower{}, upper{};
	physx::PxShape* shape = nullptr;
	MeshModel* meshModel = nullptr;
	float width                = 1.0f;
	if (entity.HasComponent<Component::Model>()) {
		meshModel = entity.GetComponent<Model>()->model.get();
	}
	bool hasModel = meshModel != nullptr;
	if (hasModel) {
		lower     = meshModel->GetBounds().lower;
		upper     = meshModel->GetBounds().upper;
		width     = meshModel->GetWidth();
	}

	auto shapeType = colliderType;
	bool needModel = shapeType == PhysicsSystem::ColliderType::Plane || shapeType == PhysicsSystem::ColliderType::ConvexMesh
				  || shapeType == PhysicsSystem::ColliderType::TriangleMesh;
	if (needModel && !hasModel) {
		ENGINE_WARN("The collider of {0} needs a model, using a box instead", entity.GetName());
		shapeType = PhysicsSystem::ColliderType::Box;
	}

	switch (shapeType) {
		case PhysicsSystem::ColliderType::Box: {
			physx::PxBoxGeometry box;
			if (hasModel) {
				box = physx::PxBoxGeometry(ToVec3(entity.GetWorldScale() * (upper - lower) / 2.0f));
			} else {
				box = physx::PxBoxGeometry(0.5f, 0.5f, 0.5f);
			}
			shape = physx::PxRigidActorExt::createExclusiveShape(*actor, box, *material, flags);
			break;
		}
		case PhysicsSystem::ColliderType::Sphere: {
			shape = physx::PxRigidActorExt::createExclusiveShape(*actor, physx::PxSphereGeometry(width / 2.0f), *material, flags);
			break;
		}
		case PhysicsSystem::ColliderType::Capsule: {
			if (hasModel) {
				shape = physx::PxRigidActorExt::createExclusiveShape(
					*actor, physx::PxCapsuleGeometry(width / 2.0f, upper.y - lower.y - width), *material, flags
				);
			} else {
				shape = physx::PxRigidActorExt::createExclusiveShape(
					*actor, physx::PxCapsuleGeometry(width / 2.0f, 1.0f), *material, flags
				);
			}
			break;
		}
		case PhysicsSystem::ColliderType::Plane: {
			shape = physx::PxRigidActorExt::createExclusiveShape(*actor, physx::PxPlaneGeometry(), *material, flags);
			shape->setLocalPose(physx::PxTransformFromPlaneEquation(physx::PxPlane(ToVec3(meshModel->GetVertices()[0].normal), 0.0f)));
			break;
		}
		case PhysicsSystem::ColliderType::ConvexMesh: {
			const auto convexMesh = Engine::s_Instance->GetPhysicsSystem().CreateConvexMesh(*meshModel);
			physx::PxConvexMeshGeometry convexGeometry(convexMesh, physx::PxMeshScale(ToVec3(entity.GetWorldScale())));
			physx::PxRigidActorExt::createExclusiveShape(*actor, convexGeometry, *material, flags);
			break;
		}
		case PhysicsSystem::ColliderType::TriangleMesh: {
			const auto triangleMesh =
				Engine::s_Instance->GetPhysicsSystem().CreateTriangleMesh(*meshModel);
			physx::PxTriangleMeshGeometry meshGeometry(triangleMesh, physx::PxMeshScale(ToVec3(entity.GetWorldScale())));
			physx::PxRigidActorExt::createExclusiveShape(*actor, meshGeometry, *material, flags);
			break;
		}
	}

	// The origin of a model can be anywhere, such as at its feet, so move these shapes to the center of the model.
	// The other shapes are made from the vertices, which are at the right place already.
	bool isCentered = shapeType == PhysicsSystem::ColliderType::Box || shapeType == PhysicsSystem::ColliderType::Sphere
				   || shapeType == PhysicsSystem::ColliderType::Capsule;
	if (hasModel && isCentered) {
		const physx::PxTransform center(ToVec3(entity.GetWorldScale() * (lower + upper) / 2.0f));
		shape->setLocalPose(center);
		if (isDynamic) {
			static_cast<physx::PxRigidDynamic*>(actor.get())->setCMassLocalPose(center);
		}
	}

	if (auto* dynamicActor = actor->is<physx::PxRigidDynamic>()) {
		dynamicActor->setMaxDepenetrationVelocity(MAX_DEPENETRATION_VELOCITY);
		if (dynamicActor->getShapes(&shape, 1) == 1 && !isTrigger) {
			shape->setRestOffset(COLLIDER_GAP);
		}
	}
	SetFreezeRotation(freezeRotation);
	UpdateMassAndInertia(density);
}

void RigidBody::SetFreezeRotation(const glm::bvec3& axes) {
	freezeRotation = axes;
	if (auto* dynamicActor = actor->is<physx::PxRigidDynamic>()) {
		dynamicActor->setRigidDynamicLockFlag(physx::PxRigidDynamicLockFlag::eLOCK_ANGULAR_X, axes.x);
		dynamicActor->setRigidDynamicLockFlag(physx::PxRigidDynamicLockFlag::eLOCK_ANGULAR_Y, axes.y);
		dynamicActor->setRigidDynamicLockFlag(physx::PxRigidDynamicLockFlag::eLOCK_ANGULAR_Z, axes.z);
	}
}

void RigidBody::SetVelocity(const glm::vec3& velocity) {
	auto* dynamicActor = actor->is<physx::PxRigidDynamic>();
	if (dynamicActor && !dynamicActor->getRigidBodyFlags().isSet(physx::PxRigidBodyFlag::eKINEMATIC)) {
		dynamicActor->setLinearVelocity(ToVec3(velocity));
	}
}

glm::vec3 RigidBody::GetVelocity() const {
	const auto* dynamicActor = actor->is<physx::PxRigidDynamic>();
	return dynamicActor ? ToVec3(dynamicActor->getLinearVelocity()) : glm::vec3(0.0f);
}

physx::PxMaterial& RigidBody::GetOwnMaterial() {
	if (useDefaultMaterial) {
		material = Engine::s_Instance->GetPhysicsSystem().GetPhysics().createMaterial(
			material->getStaticFriction(), material->getDynamicFriction(), material->getRestitution()
		);
		useDefaultMaterial = false;
		ApplyMaterial();
	}
	return *material;
}

void RigidBody::ResetMaterial() {
	if (useDefaultMaterial) {
		return;
	}
	physx::PxMaterial* oldMaterial = material;
	material                       = Engine::s_Instance->GetPhysicsSystem().GetDefaultPxMaterial();
	useDefaultMaterial             = true;
	ApplyMaterial();
	oldMaterial->release();
}

void RigidBody::ApplyMaterial() {
	physx::PxShape* shape = nullptr;
	if (actor->getShapes(&shape, 1) == 1) {
		shape->setMaterials(&material, 1);
	}
}

void RigidBody::SetMovedByParent(bool isMovedByParent) {
	auto* dynamicActor = actor->is<physx::PxRigidDynamic>();
	if (!dynamicActor
		|| dynamicActor->getRigidBodyFlags().isSet(physx::PxRigidBodyFlag::eKINEMATIC) == isMovedByParent) {
		return;
	}
	dynamicActor->setRigidBodyFlag(physx::PxRigidBodyFlag::eKINEMATIC, isMovedByParent);
	if (!isMovedByParent && dynamicActor->getScene()) {
		dynamicActor->wakeUp();
	}
}

physx::PxTransform RigidBody::GetPose(const entt::registry& registry, entt::entity entity) const {
	if (!registry.all_of<Parent>(entity)) {
		return GetPose(registry.get<Transform>(entity));
	}
	// the offset turns with the parent
	const Transform world    = GetWorldTransform(registry, entity);
	const glm::quat rotation = world.GetQuaternion();
	return ToTransform(
		world.position - rotation * offset.position, rotation * glm::inverse(offset.GetQuaternion())
	);
}

void AudioSource::SetFile(const std::string& path) {
	filePath = path;
	sound    = path.empty() ? nullptr : Sound::Load(path, AudioSystem::Group::SE);
	isWaiting &= sound != nullptr;
}

void AudioSource::Stop() {
	isWaiting = false;
	if (sound) {
		sound->Stop();
	}
}

RigidBody::~RigidBody() {
	if (!useDefaultMaterial) {
		material->release();
	}

	// the actor may belong to no physics scene yet, or to one that is not the current one
	if (actor->getScene()) {
		actor->getScene()->removeActor(*actor);
	}
}
}  // namespace Rava::Component