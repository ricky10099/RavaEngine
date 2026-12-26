#include "ravapch.h"

#include "Rava/Scene/Components.h"

namespace Rava::Component {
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
	physx::PxTransform localTm(GetPose(*entity.GetComponent<Transform>()));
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
				box = physx::PxBoxGeometry(ToVec3(entity.GetScale() * (upper - lower) / 2.0f));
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
			physx::PxConvexMeshGeometry convexGeometry(convexMesh, physx::PxMeshScale(ToVec3(entity.GetScale())));
			physx::PxRigidActorExt::createExclusiveShape(*actor, convexGeometry, *material, flags);
			break;
		}
		case PhysicsSystem::ColliderType::TriangleMesh: {
			const auto triangleMesh =
				Engine::s_Instance->GetPhysicsSystem().CreateTriangleMesh(*meshModel);
			physx::PxTriangleMeshGeometry meshGeometry(triangleMesh, physx::PxMeshScale(ToVec3(entity.GetScale())));
			physx::PxRigidActorExt::createExclusiveShape(*actor, meshGeometry, *material, flags);
			break;
		}
	}

	// The origin of a model can be anywhere, such as at its feet, so move these shapes to the center of the model.
	// The other shapes are made from the vertices, which are at the right place already.
	bool isCentered = shapeType == PhysicsSystem::ColliderType::Box || shapeType == PhysicsSystem::ColliderType::Sphere
				   || shapeType == PhysicsSystem::ColliderType::Capsule;
	if (hasModel && isCentered) {
		const physx::PxTransform center(ToVec3(entity.GetScale() * (lower + upper) / 2.0f));
		shape->setLocalPose(center);
		if (isDynamic) {
			static_cast<physx::PxRigidDynamic*>(actor.get())->setCMassLocalPose(center);
		}
	}

	UpdateMassAndInertia(density);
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