#pragma once

#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Vulkan/Buffer.h"
#include "Rava/Resources/MaterialSlot.h"

namespace Rava {
class ModelLoader;
struct Bone;
struct Skeleton;
struct Vertex {
	glm::vec3 position{};
	glm::vec4 color{};
	glm::vec3 normal{};
	glm::vec2 uv{};
	glm::vec3 tangent;
	glm::ivec4 jointIds;
	glm::vec4 weights;

	static std::vector<VkVertexInputBindingDescription> GetBindingDescriptions();
	static std::vector<VkVertexInputAttributeDescription> GetAttributeDescriptions();

	bool operator==(const Vertex& other) const {
		return position == other.position && color == other.color && normal == other.normal && uv == other.uv;
	}
};

struct Mesh {
	u32 firstIndex;
	u32 firstVertex;
	u32 indexCount;
	u32 vertexCount;
	u32 instanceCount;
	u32 materialIndex;
};

struct EntityPushConstantData {
	glm::mat4 modelMatrix{1.f};
	glm::mat3x4 normalMatrix{1.f};  // a mat3 in the shader, where each column takes the space of a vec4
	glm::vec4 color{1.f};
};
static_assert(sizeof(EntityPushConstantData) <= 128, "Not every GPU has more space for push constants");

// struct Node {
//	glm::mat4 transform;
//	i32 parentNode;
//	std::vector<i32> children;
//	i32 boneID = -1;
//	glm::mat4 boneOffset;
// };

// The data of a model file. It does not change, so all entities with the same file share it.
class MeshModel {
   public:
	struct Bounds {
		glm::vec3 lower;
		glm::vec3 upper;
	};

   public:
	MeshModel(const ModelLoader& loader);
	~MeshModel();

	NO_COPY(MeshModel)

	static Shared<MeshModel> Load(const std::string& filePath);  // nullptr when the file could not be loaded

	void Bind(VkCommandBuffer commandBuffer);
	// slots: from the Material component of the entity, nullptr when it has none. Its colors are written to push.
	// poseDescriptorSet: from the ModelPose of the entity, when the bones move the vertices.
	void Draw(
		const FrameInfo& frameInfo,
		const VkPipelineLayout& pipelineLayout,
		EntityPushConstantData push,
		std::vector<MaterialSlot>* slots,
		VkDescriptorSet poseDescriptorSet = VK_NULL_HANDLE
	);
	void DrawMesh(const VkCommandBuffer& commandBuffer, const Mesh& mesh) const;

	// The first triangle on the way from start to end, as a fraction of that way. Nothing when all are missed.
	// Both are in the space of the model. With a skeleton its bones move the vertices, as they are drawn.
	std::optional<float> Raycast(const glm::vec3& start, const glm::vec3& end, const Skeleton* skeleton = nullptr) const;

	const std::vector<Material>& GetMaterials() const { return m_materials; }
	Bounds GetBounds() const;
	float GetWidth() const;
	const std::vector<Vertex> GetVertices() { return m_vertices; }
	const std::vector<u32> GetIndices() { return m_indices; }
	bool HasSkeleton() const { return m_skeleton ? true : false; }
	// As it is in the file. The bones of an entity are in its ModelPose.
	const Shared<const Skeleton>& GetSkeleton() const { return m_skeleton; }

   private:
	std::vector<Mesh> m_meshes{};
	std::vector<Material> m_materials;
	// std::vector<Node> m_nodes{};
	std::map<std::string, i32> nodeMap;
	std::vector<Vertex> m_vertices;
	std::vector<u32> m_indices;

	Unique<Vulkan::Buffer> m_vertexBuffer;
	u32 m_vertexCount;

	bool m_hasIndexBuffer = false;
	Unique<Vulkan::Buffer> m_indexBuffer;
	u32 m_indexCount;

   private:
	static glm::vec3 GetAnimatedPosition(const Vertex& vertex, const Skeleton& skeleton);

	void CopyMeshes(const std::vector<Mesh>& meshes);

	void CreateVertexBuffers(const std::vector<Vertex>& vertices);
	void CreateIndexBuffers(const std::vector<u32>& indices);

	void BindDescriptors(
		const FrameInfo& frameInfo,
		const VkPipelineLayout& pipelineLayout,
		const Material& material,
		VkDescriptorSet poseDescriptorSet
	);
	// void PushConstantsPbr(const FrameInfo& frameInfo, const VkPipelineLayout& pipelineLayout, const Mesh& mesh);

   private:
	Shared<const Skeleton> m_skeleton;
};
}  // namespace Rava