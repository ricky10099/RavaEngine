#pragma once

#include "Rava/Core/EngineLayer.h"
#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Camera.h"

namespace Rava {
class Engine;
class Editor : public EngineLayer {
   public:
	Editor(Engine& engine);
	~Editor();

	NO_COPY(Editor)

	void Init(VkRenderPass renderPass, const std::vector<VkImageView>& swapChainImages) override;
	void SwapChainRecreated(const std::vector<VkImageView>& swapChainImages) override;
	void SceneLoaded() override;

	void Update() override;
	void NewFrame() override;
	void Organize(Scene* scene) override;
	void Render(VkCommandBuffer commandBuffer) override;

	void SetSelectedEntity(Shared<Entity> entity) { m_selectedEntity = entity; }

	static void DrawVec3Control(const std::string& label, glm::vec3& values, float resetValue = 0.0f, float columnWidth = 70.0f);

	template <typename T, typename UIFunction>
	static void DrawComponent(const std::string& name, Shared<Entity> entity, UIFunction uiFunction, bool removable = true);

   private:
	enum class EditorState {
		Edit,
		Debug,  // play with the editor camera
		Run,
	};

	Engine& m_engine;
	EditorState m_state = EditorState::Edit;

	VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
	std::vector<VkDescriptorSet> m_descriptorSets;
	VkSampler m_textureSampler = VK_NULL_HANDLE;

	bool m_viewportFocused = false, m_viewportHovered = false;

	glm::vec2 m_viewportSize = {0.0f, 0.0f};
	// glm::vec2 m_viewportBounds[2];
	Shared<Entity> m_selectedEntity = nullptr;
	int m_gizmoType                 = -1;

	Camera m_editorCamera;
	glm::vec3 m_editorCameraPosition   = {0.0f, 2.0f, 2.0f};
	glm::vec3 m_editorCameraRotation   = {0.0f, 0.0f, 0.0f};
	glm::vec3 m_editorCameraForward    = {0.0f, 0.0f, -1.0f};
	glm::vec3 m_editorCameraRight      = {-m_editorCameraForward.z, 0.0f, m_editorCameraForward.x};
	glm::vec3 m_editorCameraUp         = {0.0f, 1.0f, 0.0f};
	glm::vec2 m_mouseRotateStartPos    = {0.0f, 0.0f};
	glm::vec2 m_mouseTranslateStartPos = {0.0f, 0.0f};

   private:
	void EditorInputHandle();
	void RunButton();
	void UpdateEditorCamera();
	void GizmoInputHandle();
	void DrawSceneHierarchy(Scene* scene);
	void DrawGizmo();
	bool DrawEntityNode(Scene* scene, const Shared<Entity>& entity, u32 index);
	void DrawComponents(Shared<Entity> entity);
	template <typename T>
	void DisplayAddComponentEntry(const std::string& entryName);
	template <typename T>
	void DisplayAddComponentFromFile(const std::string& entryName);
	void SetEditorStyle();
	void SetEditorThemeColors();
};
}  // namespace Rava
