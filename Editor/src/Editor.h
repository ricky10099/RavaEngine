#pragma once

#include "Rava/Core/EngineLayer.h"
#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Camera.h"

namespace Rava {
class Engine;
struct UIElement;
struct UIImage;
struct UITextContent;
class Editor : public EngineLayer {
   public:
	Editor(Engine& engine);
	~Editor();

	NO_COPY(Editor)

	void Init(VkRenderPass renderPass, u32 imageCount) override;
	void ViewportRecreated(VkImageView viewportImage) override;
	void SceneLoaded() override;

	void Update() override;
	void NewFrame() override;
	void Organize(Scene* scene) override;
	void Render(VkCommandBuffer commandBuffer) override;
	void RenderOtherWindows() override;

	void SetSelectedEntity(Shared<Entity> entity) { m_selectedEntity = entity; }

	static void DrawRotationControl(const std::string& label, glm::vec3& radians, float columnWidth = 70.0f);
	static void DrawVec3Control(const std::string& label, glm::vec3& values, float resetValue = 0.0f, float columnWidth = 70.0f);

	template <typename T, typename UIFunction>
	static void DrawComponent(const std::string& name, Shared<Entity> entity, UIFunction uiFunction, bool removable = true);

   private:
	enum class EditorState {
		Edit,
		Debug,  // play with the editor camera
		Run,
	};

	enum class FileAction {
		None,
		New,
		Load,
		Save,
		SaveAs,
		Exit,
	};

	Engine& m_engine;
	EditorState m_state = EditorState::Edit;

	FileAction m_fileAction    = FileAction::None;  // done by the next Update
	FileAction m_waitingAction = FileAction::None;  // waits for the answer about unsaved changes
	bool m_saveBeforeAction    = false;
	std::string m_savedText;  // the scene when it was loaded or saved
	std::string m_errorMessage;
	bool m_isChangingPlay = false;

	VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
	VkDescriptorSet m_viewportTexture = VK_NULL_HANDLE;
	VkSampler m_textureSampler        = VK_NULL_HANDLE;

	bool m_viewportHovered = false;
	bool m_focusViewport   = false;  // at the next frame
	bool m_isMovingCamera  = false;  // since the right button was pressed in the viewport

	Shared<Entity> m_selectedEntity = nullptr;
	int m_gizmoType;

	Camera m_editorCamera;
	glm::vec3 m_editorCameraPosition   = {0.0f, 2.0f, 2.0f};
	glm::vec3 m_editorCameraRotation   = {0.0f, 0.0f, 0.0f};
	glm::vec3 m_editorCameraForward    = {0.0f, 0.0f, -1.0f};
	glm::vec3 m_editorCameraRight      = {-m_editorCameraForward.z, 0.0f, m_editorCameraForward.x};
	glm::vec3 m_editorCameraUp         = {0.0f, 1.0f, 0.0f};
	glm::vec2 m_mouseRotateStartPos    = {0.0f, 0.0f};
	glm::vec2 m_mouseTranslateStartPos = {0.0f, 0.0f};

   private:
	void DrawMenuBar(Scene* scene);
	void DrawFilePopups(Scene* scene);
	void RequestFileAction(FileAction action);
	void RunFileAction();
	void NewScene();
	void OpenScene(const std::string& filePath);
	bool SaveScene(bool chooseFile);
	std::string GetSceneText();
	bool HasUnsavedChanges() { return GetSceneText() != m_savedText; }
	static void WindowCloseCallback(GLFWwindow* window);

	void SetPlaying(EditorState state);
	void DrawRigidBody(Shared<Entity> entity);
	void DrawCanvas(Shared<Entity> entity);
	static void DrawElementList(std::vector<Unique<UIElement>>& elements);
	static bool DrawElement(UIElement& element);
	static void DrawImageFile(UIImage& image);
	static void DrawTextSettings(UITextContent& text);
	static bool DrawFileName(const std::string& filePath, bool isLoaded);
	static void DrawAnchorCombo(const char* label, glm::vec2& anchor);
	void EditorInputHandle();
	void RunButton();
	void UpdateEditorCamera();
	void GizmoInputHandle();
	void DrawDockSpace();
	void DrawViewport();
	void DrawProperties();
	void DrawSceneHierarchy(Scene* scene);
	bool DrawGizmo(const glm::vec2& position, const glm::vec2& size);
	void DrawGizmoButtons(const glm::vec2& position, const glm::vec2& size);
	Shared<Entity> PickEntity(const glm::vec2& position, const glm::vec2& size);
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
