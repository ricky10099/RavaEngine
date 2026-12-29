#include "ravapch.h"

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/RenderSystem/WireframeRenderSystem.h"
#include "Rava/Resources/Skeleton.h"
#include "Rava/Scene/Components.h"

namespace Vulkan {
namespace {
struct WireframePushConstants {
	glm::mat4 modelMatrix{1.0f};
	glm::vec4 color{1.0f};
};

constexpr glm::vec4 STATIC_COLOR{0.3f, 0.7f, 1.0f, 1.0f};
constexpr glm::vec4 DYNAMIC_COLOR{0.4f, 1.0f, 0.4f, 1.0f};
constexpr glm::vec4 TRIGGER_COLOR{1.0f, 0.9f, 0.2f, 1.0f};
constexpr glm::vec4 BONE_COLOR{1.0f, 1.0f, 1.0f, 1.0f};
constexpr glm::vec4 FREE_COLOR{0.2f, 1.0f, 0.3f, 1.0f};
constexpr glm::vec4 BLOCKED_COLOR{1.0f, 0.2f, 0.2f, 1.0f};
constexpr float HIDDEN_ALPHA = 0.25f;  // of the part of a line that is behind a model, except for the bones

constexpr int CIRCLE_SEGMENTS = 32;

void AddLine(std::vector<glm::vec3>& points, const glm::vec3& start, const glm::vec3& end) {
	points.push_back(start);
	points.push_back(end);
}

// from the direction of axisX to the direction of axisY, a whole circle by default
void AddArc(
	std::vector<glm::vec3>& points,
	const glm::vec3& center,
	const glm::vec3& axisX,
	const glm::vec3& axisY,
	int segments = CIRCLE_SEGMENTS
) {
	const float step = glm::two_pi<float>() / CIRCLE_SEGMENTS;
	for (int i = 0; i < segments; ++i) {
		AddLine(
			points,
			center + axisX * glm::cos(step * i) + axisY * glm::sin(step * i),
			center + axisX * glm::cos(step * (i + 1)) + axisY * glm::sin(step * (i + 1))
		);
	}
}

void AddBox(std::vector<glm::vec3>& points, const glm::vec3& halfExtents) {
	for (int axis = 0; axis < 3; ++axis) {
		// the four edges along this axis
		for (int corner = 0; corner < 4; ++corner) {
			glm::vec3 start           = -halfExtents;
			start[(axis + 1) % 3]     = corner & 1 ? halfExtents[(axis + 1) % 3] : -halfExtents[(axis + 1) % 3];
			start[(axis + 2) % 3]     = corner & 2 ? halfExtents[(axis + 2) % 3] : -halfExtents[(axis + 2) % 3];
			glm::vec3 end             = start;
			end[axis]                 = halfExtents[axis];
			AddLine(points, start, end);
		}
	}
}

void AddSphere(std::vector<glm::vec3>& points, float radius) {
	const glm::vec3 x{radius, 0.0f, 0.0f}, y{0.0f, radius, 0.0f}, z{0.0f, 0.0f, radius};
	AddArc(points, glm::vec3{0.0f}, x, y);
	AddArc(points, glm::vec3{0.0f}, y, z);
	AddArc(points, glm::vec3{0.0f}, z, x);
}

// A capsule of PhysX is along the x axis.
void AddCapsule(std::vector<glm::vec3>& points, float radius, float halfHeight) {
	const glm::vec3 y{0.0f, radius, 0.0f}, z{0.0f, 0.0f, radius};
	for (float side : {-1.0f, 1.0f}) {
		const glm::vec3 center{side * halfHeight, 0.0f, 0.0f};
		const glm::vec3 outside{side * radius, 0.0f, 0.0f};
		AddArc(points, center, y, z);
		AddArc(points, center, y, outside, CIRCLE_SEGMENTS / 2);
		AddArc(points, center, z, outside, CIRCLE_SEGMENTS / 2);
	}
	const glm::vec3 height{halfHeight, 0.0f, 0.0f};
	for (const glm::vec3& offset : {y, -y, z, -z}) {
		AddLine(points, offset - height, offset + height);
	}
}

// A plane of PhysX is endless and its normal is the x axis, so only show a part of it.
void AddPlane(std::vector<glm::vec3>& points) {
	constexpr int SIZE = 10;
	for (int i = -SIZE; i <= SIZE; i += 2) {
		AddLine(points, {0.0f, i, -SIZE}, {0.0f, i, SIZE});
		AddLine(points, {0.0f, -SIZE, i}, {0.0f, SIZE, i});
	}
	AddLine(points, glm::vec3{0.0f}, {1.0f, 0.0f, 0.0f});
}

void AddConvexMesh(std::vector<glm::vec3>& points, const physx::PxConvexMeshGeometry& geometry) {
	const physx::PxConvexMesh& mesh = *geometry.convexMesh;
	const physx::PxVec3* vertices   = mesh.getVertices();
	const physx::PxU8* indices      = mesh.getIndexBuffer();
	for (u32 i = 0; i < mesh.getNbPolygons(); ++i) {
		physx::PxHullPolygon polygon;
		mesh.getPolygonData(i, polygon);
		for (u32 j = 0; j < polygon.mNbVerts; ++j) {
			const u32 start = indices[polygon.mIndexBase + j];
			const u32 end   = indices[polygon.mIndexBase + (j + 1) % polygon.mNbVerts];
			// the polygon on the other side has the same edge in the other direction
			if (start < end) {
				AddLine(
					points,
					Rava::ToVec3(geometry.scale.transform(vertices[start])),
					Rava::ToVec3(geometry.scale.transform(vertices[end]))
				);
			}
		}
	}
}

// Only the edges where the surface bends or ends. A flat ground can have thousands of triangles, and drawing
// all of them would cover the whole scene.
void AddTriangleMesh(std::vector<glm::vec3>& points, const physx::PxTriangleMeshGeometry& geometry) {
	constexpr float FLAT = 0.9999f;  // cosine of the angle between two triangles

	struct Edge {
		glm::vec3 normal;  // of the first triangle
		u32 triangleCount = 0;
		bool isBent       = false;
	};

	const physx::PxTriangleMesh& mesh = *geometry.triangleMesh;
	const bool is16Bit                = mesh.getTriangleMeshFlags().isSet(physx::PxTriangleMeshFlag::e16_BIT_INDICES);
	const auto getIndex               = [&](u32 i) -> u32 {
		return is16Bit ? static_cast<const physx::PxU16*>(mesh.getTriangles())[i]
					   : static_cast<const physx::PxU32*>(mesh.getTriangles())[i];
	};

	// a model can have several vertices at the same position, use the first of them
	std::vector<glm::vec3> vertices(mesh.getNbVertices());
	std::vector<u32> firstVertex(vertices.size());
	std::map<std::array<float, 3>, u32> positions;
	for (u32 i = 0; i < vertices.size(); ++i) {
		vertices[i]    = Rava::ToVec3(geometry.scale.transform(mesh.getVertices()[i]));
		firstVertex[i] = positions.try_emplace({vertices[i].x, vertices[i].y, vertices[i].z}, i).first->second;
	}

	std::map<std::pair<u32, u32>, Edge> edges;
	for (u32 i = 0; i < mesh.getNbTriangles(); ++i) {
		const u32 triangle[]   = {firstVertex[getIndex(i * 3)], firstVertex[getIndex(i * 3 + 1)], firstVertex[getIndex(i * 3 + 2)]};
		const glm::vec3 normal = glm::cross(
			vertices[triangle[1]] - vertices[triangle[0]], vertices[triangle[2]] - vertices[triangle[0]]
		);
		const float length = glm::length(normal);
		if (length == 0.0f) {
			continue;
		}
		for (int j = 0; j < 3; ++j) {
			Edge& edge = edges[std::minmax({triangle[j], triangle[(j + 1) % 3]})];
			if (edge.triangleCount == 0) {
				edge.normal = normal / length;
			} else if (glm::dot(edge.normal, normal / length) < FLAT) {
				edge.isBent = true;
			}
			++edge.triangleCount;
		}
	}
	for (const auto& [vertex, edge] : edges) {
		if (edge.isBent || edge.triangleCount == 1) {
			AddLine(points, vertices[vertex.first], vertices[vertex.second]);
		}
	}
}

// The lines of what PhysX really uses, in the space of the actor.
std::vector<glm::vec3> CreateColliderLines(const physx::PxRigidActor& actor) {
	std::vector<glm::vec3> lines;
	std::vector<physx::PxShape*> shapes(actor.getNbShapes());
	actor.getShapes(shapes.data(), static_cast<physx::PxU32>(shapes.size()));
	for (const physx::PxShape* shape : shapes) {
		const size_t first                = lines.size();
		const physx::PxGeometry& geometry = shape->getGeometry();
		switch (geometry.getType()) {
			case physx::PxGeometryType::eBOX:
				AddBox(lines, Rava::ToVec3(static_cast<const physx::PxBoxGeometry&>(geometry).halfExtents));
				break;
			case physx::PxGeometryType::eSPHERE:
				AddSphere(lines, static_cast<const physx::PxSphereGeometry&>(geometry).radius);
				break;
			case physx::PxGeometryType::eCAPSULE: {
				const auto& capsule = static_cast<const physx::PxCapsuleGeometry&>(geometry);
				AddCapsule(lines, capsule.radius, capsule.halfHeight);
				break;
			}
			case physx::PxGeometryType::ePLANE:
				AddPlane(lines);
				break;
			case physx::PxGeometryType::eCONVEXMESH:
				AddConvexMesh(lines, static_cast<const physx::PxConvexMeshGeometry&>(geometry));
				break;
			case physx::PxGeometryType::eTRIANGLEMESH:
				AddTriangleMesh(lines, static_cast<const physx::PxTriangleMeshGeometry&>(geometry));
				break;
			default:
				break;
		}

		const physx::PxTransform localPose = shape->getLocalPose();
		for (size_t i = first; i < lines.size(); ++i) {
			lines[i] = Rava::ToVec3(localPose.transform(Rava::ToVec3(lines[i])));
		}
	}
	return lines;
}

// Wide near the start and pointed at the end, so that the direction of the bone can be seen.
void AddBone(std::vector<glm::vec3>& points, const glm::vec3& start, const glm::vec3& end) {
	const glm::vec3 bone = end - start;
	const float length   = glm::length(bone);
	if (length < std::numeric_limits<float>::epsilon()) {
		return;
	}

	const glm::vec3 direction = bone / length;
	const glm::vec3 up        = glm::abs(direction.y) < 0.99f ? glm::vec3{0.0f, 1.0f, 0.0f} : glm::vec3{1.0f, 0.0f, 0.0f};
	const glm::vec3 side      = glm::normalize(glm::cross(direction, up)) * length * 0.1f;
	const glm::vec3 front     = glm::cross(direction, side);
	const glm::vec3 middle    = start + bone * 0.15f;
	const glm::vec3 corners[] = {middle + side, middle + front, middle - side, middle - front};
	for (int i = 0; i < 4; ++i) {
		AddLine(points, start, corners[i]);
		AddLine(points, corners[i], corners[(i + 1) % 4]);
		AddLine(points, corners[i], end);
	}
}
}  // namespace

WireframeRenderSystem::WireframeRenderSystem(VkRenderPass renderPass, VkDescriptorSetLayout globalSetLayout) {
	CreatePipelineLayout(globalSetLayout);
	CreatePipelines(renderPass);
}

WireframeRenderSystem::~WireframeRenderSystem() {
	vkDestroyPipelineLayout(VKContext->GetLogicalDevice(), m_pipelineLayout, nullptr);
}

void WireframeRenderSystem::CreatePipelineLayout(VkDescriptorSetLayout globalSetLayout) {
	VkPushConstantRange pushConstantRange{};
	pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	pushConstantRange.offset     = 0;
	pushConstantRange.size       = sizeof(WireframePushConstants);

	VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
	pipelineLayoutInfo.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipelineLayoutInfo.setLayoutCount         = 1;
	pipelineLayoutInfo.pSetLayouts            = &globalSetLayout;
	pipelineLayoutInfo.pushConstantRangeCount = 1;
	pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

	VkResult result = vkCreatePipelineLayout(VKContext->GetLogicalDevice(), &pipelineLayoutInfo, nullptr, &m_pipelineLayout);
	VK_CHECK(result, "Failed to Create Pipeline Layout!");
}

void WireframeRenderSystem::CreatePipelines(VkRenderPass renderPass) {
	ENGINE_ASSERT(m_pipelineLayout != nullptr, "Cannot Create Pipeline before Pipeline Layout!");

	PipelineConfig pipelineConfig{};
	Pipeline::DefaultPipelineConfig(pipelineConfig);
	pipelineConfig.inputAssemblyInfo.topology        = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
	pipelineConfig.depthStencilInfo.depthWriteEnable = VK_FALSE;
	pipelineConfig.bindingDescriptions               = {{0, sizeof(glm::vec3), VK_VERTEX_INPUT_RATE_VERTEX}};
	pipelineConfig.attributeDescriptions             = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}};
	pipelineConfig.renderPass                        = renderPass;
	pipelineConfig.pipelineLayout                    = m_pipelineLayout;
	m_pipeline = std::make_unique<Pipeline>("Shaders/Wireframe.vert.spv", "Shaders/Wireframe.frag.spv", pipelineConfig);

	pipelineConfig.depthStencilInfo.depthTestEnable = VK_FALSE;
	m_overlayPipeline = std::make_unique<Pipeline>("Shaders/Wireframe.vert.spv", "Shaders/Wireframe.frag.spv", pipelineConfig);
}

void WireframeRenderSystem::AddColliders(entt::registry& registry) {
	for (auto [entity, rigidBody] : registry.view<Rava::Component::RigidBody>().each()) {
		if (rigidBody.colliderLines.empty()) {
			rigidBody.colliderLines = CreateColliderLines(*rigidBody.actor);
		}

		const physx::PxTransform pose = rigidBody.actor->getGlobalPose();
		LineBatch batch{};
		batch.modelMatrix =
			glm::translate(glm::mat4(1.0f), Rava::ToVec3(pose.p)) * glm::mat4_cast(Rava::ToQuat(pose.q));
		batch.color      = rigidBody.isTrigger ? TRIGGER_COLOR : rigidBody.isDynamic ? DYNAMIC_COLOR : STATIC_COLOR;
		batch.firstPoint = static_cast<u32>(m_points.size());
		batch.pointCount = static_cast<u32>(rigidBody.colliderLines.size());
		m_points.insert(m_points.end(), rigidBody.colliderLines.begin(), rigidBody.colliderLines.end());
		m_batches.push_back(batch);
	}
}

void WireframeRenderSystem::AddBones(entt::registry& registry) {
	auto view = registry.view<Rava::Component::Model, Rava::Component::Transform>();
	for (auto entity : view) {
		auto& mesh = view.get<Rava::Component::Model>(entity);
		if (!mesh.HasSkeleton()) {
			continue;
		}

		LineBatch batch{};
		batch.modelMatrix = Rava::Component::GetWorldMatrix(registry, entity) * mesh.offset.GetTransform();
		batch.color       = BONE_COLOR;
		batch.firstPoint  = static_cast<u32>(m_points.size());
		batch.isBone      = true;

		const auto& bones = mesh.pose->skeleton.bones;
		for (const auto& bone : bones) {
			if (!bone.isBone) {
				continue;
			}
			// other nodes can be between two bones
			i32 parent = bone.parentIndex;
			while (parent >= 0 && !bones[parent].isBone) {
				parent = bones[parent].parentIndex;
			}
			if (parent >= 0) {
				AddBone(m_points, glm::vec3(bones[parent].globalTransform[3]), glm::vec3(bone.globalTransform[3]));
			}
		}
		batch.pointCount = static_cast<u32>(m_points.size()) - batch.firstPoint;
		m_batches.push_back(batch);
	}
}

// A square for each cell: green can be walked on, red cannot.
void WireframeRenderSystem::AddNavigation(const Rava::NavigationGrid& navigation) {
	constexpr float HEIGHT = 0.05f;                                  // meters above the ground, or it would hide the lines
	const float half       = navigation.GetCellSize() / 2.0f * 0.9f;  // with a gap, so that both colors can be seen
	const glm::vec3 x{half, 0.0f, 0.0f}, z{0.0f, 0.0f, half};
	for (bool isFree : {false, true}) {
		LineBatch batch{};
		batch.color      = isFree ? FREE_COLOR : BLOCKED_COLOR;
		batch.firstPoint = static_cast<u32>(m_points.size());
		for (int cell = 0; cell < navigation.GetCellCount(); ++cell) {
			if (navigation.IsFree(cell) != isFree) {
				continue;
			}
			const glm::vec3 center    = navigation.GetCenter(cell) + glm::vec3{0.0f, HEIGHT, 0.0f};
			const glm::vec3 corners[] = {center - x - z, center + x - z, center + x + z, center - x + z};
			for (int i = 0; i < 4; ++i) {
				AddLine(m_points, corners[i], corners[(i + 1) % 4]);
			}
		}
		batch.pointCount = static_cast<u32>(m_points.size()) - batch.firstPoint;
		m_batches.push_back(batch);
	}
}

void WireframeRenderSystem::UploadPoints(int frameIndex) {
	const u32 pointCount = static_cast<u32>(m_points.size());
	auto& buffer         = m_vertexBuffers[frameIndex];
	// the GPU does not use the buffer of this frame any more, so it can be replaced by a bigger one
	if (!buffer || buffer->GetInstanceCount() < pointCount) {
		buffer = std::make_unique<Buffer>(
			sizeof(glm::vec3),
			pointCount * 2,
			VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
		);
		buffer->Map();
	}
	buffer->WriteToBuffer(m_points.data(), pointCount * sizeof(glm::vec3));
}

void WireframeRenderSystem::DrawBatch(FrameInfo& frameInfo, const LineBatch& batch, float alpha) {
	if (batch.pointCount == 0) {
		return;
	}

	WireframePushConstants push{};
	push.modelMatrix = batch.modelMatrix;
	push.color       = glm::vec4(glm::vec3(batch.color), alpha);
	vkCmdPushConstants(
		frameInfo.commandBuffer,
		m_pipelineLayout,
		VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		0,
		sizeof(WireframePushConstants),
		&push
	);
	vkCmdDraw(frameInfo.commandBuffer, batch.pointCount, 1, batch.firstPoint, 0);
}

void WireframeRenderSystem::Render(
	FrameInfo& frameInfo,
	entt::registry& registry,
	bool showCollider,
	bool showBone,
	const Rava::NavigationGrid* navigation
) {
	m_points.clear();
	m_batches.clear();
	if (showCollider) {
		AddColliders(registry);
	}
	if (showBone) {
		AddBones(registry);
	}
	if (navigation) {
		AddNavigation(*navigation);
	}
	if (m_points.empty()) {
		return;
	}
	UploadPoints(frameInfo.frameIndex);

	VkBuffer buffer     = m_vertexBuffers[frameInfo.frameIndex]->GetBuffer();
	VkDeviceSize offset = 0;
	vkCmdBindVertexBuffers(frameInfo.commandBuffer, 0, 1, &buffer, &offset);
	vkCmdBindDescriptorSets(
		frameInfo.commandBuffer,
		VK_PIPELINE_BIND_POINT_GRAPHICS,
		m_pipelineLayout,
		0,
		1,
		&frameInfo.globalDescriptorSet,
		0,
		nullptr
	);

	// bones are inside of the models, so they are always on top
	m_overlayPipeline->Bind(frameInfo.commandBuffer);
	for (const auto& batch : m_batches) {
		DrawBatch(frameInfo, batch, batch.isBone ? 1.0f : HIDDEN_ALPHA);
	}

	// the part of the others that is not behind a model
	m_pipeline->Bind(frameInfo.commandBuffer);
	for (const auto& batch : m_batches) {
		if (!batch.isBone) {
			DrawBatch(frameInfo, batch, 1.0f);
		}
	}
}
}  // namespace Vulkan
