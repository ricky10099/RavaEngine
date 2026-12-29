#include "ravapch.h"

#include "Rava/Resources/MeshModel.h"
#include "Rava/Resources/FileCache.h"
#include "Rava/Resources/ModelLoader.h"
#include "Rava/Resources/Skeleton.h"
#include "Rava/Vulkan/MaterialDescriptor.h"
#include "Rava/Vulkan/Renderer.h"

namespace Rava {
std::vector<VkVertexInputBindingDescription> Vertex::GetBindingDescriptions() {
	std::vector<VkVertexInputBindingDescription> bindingDescriptions(1);
	bindingDescriptions[0].binding   = 0;
	bindingDescriptions[0].stride    = sizeof(Vertex);
	bindingDescriptions[0].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
	return bindingDescriptions;
}

std::vector<VkVertexInputAttributeDescription> Vertex::GetAttributeDescriptions() {
	std::vector<VkVertexInputAttributeDescription> attributeDescriptions{};

	attributeDescriptions.push_back({0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)});
	attributeDescriptions.push_back({1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, color)});
	attributeDescriptions.push_back({2, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)});
	attributeDescriptions.push_back({3, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)});
	attributeDescriptions.push_back({4, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, tangent)});
	attributeDescriptions.push_back({5, 0, VK_FORMAT_R32G32B32A32_SINT, offsetof(Vertex, jointIds)});
	attributeDescriptions.push_back({6, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, weights)});

	return attributeDescriptions;
}

Shared<MeshModel> MeshModel::Load(const std::string& filePath) {
	static FileCache<MeshModel> s_loadedModels;

	return s_loadedModels.Get(filePath, [&]() -> Shared<MeshModel> {
		ModelLoader loader{filePath};
		if (!loader.LoadModel()) {
			ENGINE_ERROR("Failed to load Model file {0}", filePath);
			return nullptr;
		}
		return std::make_shared<MeshModel>(loader);
	});
}

MeshModel::MeshModel(const ModelLoader& loader) {
	CopyMeshes(loader.meshes);
	CreateVertexBuffers(loader.vertices);
	CreateIndexBuffers(loader.indices);
	m_skeleton  = loader.skeleton;
	m_vertices  = loader.vertices;
	m_indices   = loader.indices;
	m_materials = loader.materials;
}

MeshModel::~MeshModel() {
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
}

void MeshModel::CopyMeshes(const std::vector<Mesh>& meshes) {
	for (auto& mesh : meshes) {
		m_meshes.push_back(mesh);
	}
}

void MeshModel::CreateVertexBuffers(const std::vector<Vertex>& vertices) {
	m_vertexCount = static_cast<u32>(vertices.size());
	ENGINE_ASSERT(m_vertexCount >= 3, "Vertex count must be at least 3");
	VkDeviceSize bufferSize = sizeof(vertices[0]) * m_vertexCount;
	u32 vertexSize          = sizeof(vertices[0]);

	Vulkan::Buffer stagingBuffer{
		vertexSize,
		m_vertexCount,
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
	};

	stagingBuffer.Map();
	stagingBuffer.WriteToBuffer((void*)vertices.data());

	m_vertexBuffer = std::make_unique<Vulkan::Buffer>(
		vertexSize,
		m_vertexCount,
		VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
	);

	Vulkan::CopyBuffer(stagingBuffer.GetBuffer(), m_vertexBuffer->GetBuffer(), bufferSize);
}

void MeshModel::CreateIndexBuffers(const std::vector<u32>& indices) {
	m_indexCount     = static_cast<u32>(indices.size());
	m_hasIndexBuffer = m_indexCount > 0;

	if (!m_hasIndexBuffer) {
		return;
	}

	VkDeviceSize bufferSize = sizeof(indices[0]) * m_indexCount;
	u32 indexSize           = sizeof(indices[0]);

	Vulkan::Buffer stagingBuffer{
		indexSize,
		m_indexCount,
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
	};

	stagingBuffer.Map();
	stagingBuffer.WriteToBuffer((void*)indices.data());

	m_indexBuffer = std::make_unique<Vulkan::Buffer>(
		indexSize,
		m_indexCount,
		VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
	);

	Vulkan::CopyBuffer(stagingBuffer.GetBuffer(), m_indexBuffer->GetBuffer(), bufferSize);
}

void MeshModel::Bind(VkCommandBuffer commandBuffer) {
	VkBuffer buffers[]     = {m_vertexBuffer->GetBuffer()};
	VkDeviceSize offsets[] = {0};
	vkCmdBindVertexBuffers(commandBuffer, 0, 1, buffers, offsets);

	if (m_hasIndexBuffer) {
		vkCmdBindIndexBuffer(commandBuffer, m_indexBuffer->GetBuffer(), 0, VK_INDEX_TYPE_UINT32);
	}
}

void MeshModel::Draw(
	const FrameInfo& frameInfo,
	const VkPipelineLayout& pipelineLayout,
	EntityPushConstantData push,
	std::vector<MaterialSlot>* slots,
	VkDescriptorSet poseDescriptorSet
) {
	for (auto& mesh : m_meshes) {
		if (mesh.indexCount == 0) {
			continue;
		}
		const Material* material = &m_materials[mesh.materialIndex];
		push.color               = glm::vec4(1.0f);
		if (slots && mesh.materialIndex < slots->size()) {
			MaterialSlot& slot = (*slots)[mesh.materialIndex];
			material           = &slot.GetMaterial(*material, frameInfo.frameIndex);
			push.color         = slot.color;
		}

		vkCmdPushConstants(
			frameInfo.commandBuffer,
			pipelineLayout,
			VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
			0,
			sizeof(EntityPushConstantData),
			&push
		);
		BindDescriptors(frameInfo, pipelineLayout, *material, poseDescriptorSet);
		DrawMesh(frameInfo.commandBuffer, mesh);
	}
}

void MeshModel::DrawMesh(const VkCommandBuffer& commandBuffer, const Mesh& mesh) const {
	if (m_hasIndexBuffer) {
		vkCmdDrawIndexed(commandBuffer, mesh.indexCount, 1, mesh.firstIndex, 0, 0);
	} else {
		vkCmdDraw(commandBuffer, mesh.vertexCount, 1, mesh.firstVertex, 0);
	}
}

void MeshModel::BindDescriptors(
	const FrameInfo& frameInfo,
	const VkPipelineLayout& pipelineLayout,
	const Material& material,
	VkDescriptorSet poseDescriptorSet
) {
	const VkDescriptorSet& materialDescriptorSet = material.materialDescriptor->GetDescriptorSet();

	std::vector<VkDescriptorSet> descriptorSets = {frameInfo.globalDescriptorSet, materialDescriptorSet};
	if (poseDescriptorSet != VK_NULL_HANDLE) {
		descriptorSets.push_back(poseDescriptorSet);
	}
	vkCmdBindDescriptorSets(
		frameInfo.commandBuffer,                  // VkCommandBuffer        commandBuffer,
		VK_PIPELINE_BIND_POINT_GRAPHICS,          // VkPipelineBindPoint    pipelineBindPoint,
		pipelineLayout,                           // VkPipelineLayout       layout,
		0,                                        // uint32_t               firstSet,
		static_cast<u32>(descriptorSets.size()),  // uint32_t               descriptorSetCount,
		descriptorSets.data(),                    // const VkDescriptorSet* pDescriptorSets,
		0,                                        // uint32_t               dynamicOffsetCount,
		nullptr                                   // const uint32_t*        pDynamicOffsets);
	);
}

std::optional<float> MeshModel::Raycast(const glm::vec3& start, const glm::vec3& end, const Skeleton* skeleton) const {
	std::vector<glm::vec3> positions(m_vertices.size());
	Bounds bounds{glm::vec3{std::numeric_limits<float>::max()}, glm::vec3{std::numeric_limits<float>::lowest()}};
	for (size_t i = 0; i < m_vertices.size(); ++i) {
		positions[i] = skeleton ? GetAnimatedPosition(m_vertices[i], *skeleton) : m_vertices[i].position;
		bounds.lower = glm::min(bounds.lower, positions[i]);
		bounds.upper = glm::max(bounds.upper, positions[i]);
	}

	// most models are missed, so check the box around the model before its triangles
	const glm::vec3 direction = end - start;
	float enter = 0.0f, leave = 1.0f;
	for (int axis = 0; axis < 3; ++axis) {
		if (direction[axis] == 0.0f) {
			if (start[axis] < bounds.lower[axis] || start[axis] > bounds.upper[axis]) {
				return std::nullopt;
			}
			continue;
		}
		const float side1 = (bounds.lower[axis] - start[axis]) / direction[axis];
		const float side2 = (bounds.upper[axis] - start[axis]) / direction[axis];
		enter             = glm::max(enter, glm::min(side1, side2));
		leave             = glm::min(leave, glm::max(side1, side2));
	}
	constexpr float ROUNDING = 1e-5f;  // for a flat model
	if (enter > leave + ROUNDING) {
		return std::nullopt;
	}

	std::optional<float> nearest;
	const size_t count = m_hasIndexBuffer ? m_indices.size() : m_vertices.size();
	for (size_t i = 0; i + 2 < count; i += 3) {
		const glm::vec3& corner1 = positions[m_hasIndexBuffer ? m_indices[i] : i];
		const glm::vec3& corner2 = positions[m_hasIndexBuffer ? m_indices[i + 1] : i + 1];
		const glm::vec3& corner3 = positions[m_hasIndexBuffer ? m_indices[i + 2] : i + 2];

		// Moller-Trumbore, for both sides of the triangle
		const glm::vec3 edge1 = corner2 - corner1;
		const glm::vec3 edge2 = corner3 - corner1;
		const glm::vec3 p     = glm::cross(direction, edge2);
		const float inverse   = 1.0f / glm::dot(edge1, p);  // infinite when parallel, which fails the tests below
		const glm::vec3 toRay = start - corner1;
		const float u         = glm::dot(toRay, p) * inverse;
		if (!(u >= 0.0f && u <= 1.0f)) {
			continue;
		}
		const glm::vec3 q    = glm::cross(toRay, edge1);
		const float v        = glm::dot(direction, q) * inverse;
		const float fraction = glm::dot(edge2, q) * inverse;
		if (v >= 0.0f && u + v <= 1.0f && fraction >= 0.0f && fraction <= nearest.value_or(1.0f)) {
			nearest = fraction;
		}
	}
	return nearest;
}

// the same as in ModelAnimation.vert.glsl
glm::vec3 MeshModel::GetAnimatedPosition(const Vertex& vertex, const Skeleton& skeleton) {
	glm::vec4 position{0.0f};
	for (int i = 0; i < MAX_JOINT_INFLUENCE; ++i) {
		if (vertex.weights[i] == 0.0f) {
			continue;
		}
		if (vertex.jointIds[i] >= MAX_JOINTS) {
			return vertex.position;
		}
		position += skeleton.skeletonUbo.jointsMatrices[vertex.jointIds[i]] * glm::vec4(vertex.position, 1.0f)
				  * vertex.weights[i];
	}
	return glm::vec3(position);
}

MeshModel::Bounds MeshModel::GetBounds() const {
	glm::vec3 lower{std::numeric_limits<float>::max()};
	glm::vec3 upper{std::numeric_limits<float>::lowest()};

	for (auto& v : m_vertices) {
		lower = min(v.position, lower);
		upper = max(v.position, upper);
	}

	return {lower, upper};
}

float MeshModel::GetWidth() const {
	auto b = GetBounds();
	return b.upper.x - b.lower.x;
}
}  // namespace Rava