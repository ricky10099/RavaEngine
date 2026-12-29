#pragma once

#include <ufbx/ufbx.h>

#include "Rava/Resources/MeshModel.h"
#include "Rava/Resources/AnimationList.h"

namespace Vulkan {
class Buffer;
}

namespace Rava {
class Texture;
class Material;
struct Skeleton;
class ModelLoader {
   public:
	std::vector<u32> indices{};
	std::vector<Vertex> vertices{};
	std::vector<Mesh> meshes{};
	//std::vector<Node> nodes{};
	std::vector<Material> materials{};
	std::map<std::string, i32> nodeMap;
	std::map<std::string, u32> boneMap;

   public:
	ModelLoader() = delete;
	ModelLoader(const std::string& filePath);
	~ModelLoader() = default;

	bool LoadModel(const u32 instanceCount = 1);

   private:
	std::string m_filePath;
	std::string m_path;
	ufbx_scene* m_modelScene = nullptr;
	std::unordered_map<const ufbx_material*, u32> m_materialIndices;  // in materials

	u32 m_instanceCount = 1;
	u32 m_instanceIndex = 0;

	bool m_fbxNoTangents = false;

   private:
	u32 GetMaterialIndex(const ufbx_material* fbxMaterial);  // loads it the first time. nullptr is for no material
	void LoadMaterial(const ufbx_material* fbxMaterial, ufbx_material_pbr_map materialProperty, int materialIndex);
	std::shared_ptr<Texture> LoadTexture(ufbx_material_map const& materialMap, bool useSRGB);
	void LoadNode(const ufbx_node* fbxNode);
	void LoadMesh(const ufbx_node* fbxNode, const u32 partIndex, const ufbx_material* fbxMaterial, Mesh& mesh);

	void CalculateTangentsFromIndexBuffer(const std::vector<u32>& indices);
	void CalculateTangents();

	glm::mat4 ufbxToglm(const ufbx_matrix& ufbxMat);
	glm::vec3 ufbxToglm(const ufbx_vec3& ufbxVec3);
	glm::quat ufbxToglm(const ufbx_quat& ufbxQuat);

   public:
	Shared<Skeleton> skeleton;
	std::vector<AnimationClip> animations;

   public:
	bool LoadAnimations();
	bool AddAnimation();

   private:
	void LoadSkeletons();
	void LoadAnimationClips();
	// void AddAnimationClip();
};
}  // namespace Rava