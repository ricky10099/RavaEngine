#pragma once

#include "Rava/Core/EngineLayer.h"
#include "Rava/Scene/Scene.h"
#include "Rava/Scene/Camera.h"
#include "AssetsPanel.h"
#include "Rava/Resources/MaterialSlot.h"

namespace Rava {
class Engine;
struct UIElement;
struct UIImage;
struct UITextContent;
namespace Component {
struct RigidBody;
}
class Editor : public EngineLayer {
   public:
	Editor(Engine& engine);
	~Editor();

	NO_COPY(Editor)

	void Init(VkRenderPass renderPass, u32 imageCount) override;
	void ViewportRecreated(VkImageView viewportImage) override;
	void CanvasImageRecreated(VkImageView canvasImage) override;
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

	struct EditorWindow {
		const char* name;
		bool isOpen = true;
	};

	Engine& m_engine;
	EditorState m_state = EditorState::Edit;

	FileAction m_fileAction    = FileAction::None;  // done by the next Update
	FileAction m_waitingAction = FileAction::None;  // waits for the answer about unsaved changes
	bool m_saveBeforeAction    = false;
	std::string m_sceneToLoad;  // empty when the user chooses the file
	std::string m_savedText;    // the scene when it was loaded or saved
	std::string m_errorMessage;
	bool m_isChangingPlay = false;

	VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
	VkDescriptorSet m_viewportTexture = VK_NULL_HANDLE;
	VkSampler m_textureSampler        = VK_NULL_HANDLE;

	EditorWindow m_viewportWindow{"Viewport"};
	EditorWindow m_canvasWindow{"Canvas"};
	EditorWindow m_sceneHierarchyWindow{"Scene Hierarchy"};
	EditorWindow m_propertiesWindow{"Properties"};
	EditorWindow m_renderSettingWindow{"Render Setting"};
	EditorWindow m_assetsWindow{"Assets"};
	EditorWindow m_logWindow{"Log"};
	// in the order of the Window menu
	const std::array<EditorWindow*, 7> m_windows{&m_viewportWindow,   &m_canvasWindow,        &m_sceneHierarchyWindow,
												 &m_propertiesWindow, &m_renderSettingWindow, &m_assetsWindow,
												 &m_logWindow};

	bool m_viewportHovered = false;
	bool m_focusViewport   = false;  // at the next frame
	bool m_isMovingCamera  = false;  // since the right button was pressed in the viewport

	Shared<Entity> m_selectedEntity = nullptr;
	Entity* m_shownEntity           = nullptr;  // the selected one when the Scene Hierarchy was drawn, only to compare
	int m_gizmoType;

	// Changes the selected element while the left mouse button is held in the Canvas panel.
	struct ElementDrag {
		bool isActive  = false;
		bool hasMoved  = false;     // otherwise it is a click
		bool canSelect = false;     // the click selects what is there, because the element was already selected before
		glm::ivec2 side{0};         // the edges that are moved, -1 is left or top and 1 right or bottom. 0 moves the element
		glm::vec2 mouse{0.0f};      // at the start, as the others
		glm::vec2 position{0.0f};
		glm::vec2 size{0.0f};
	};

	Shared<Entity> m_canvasEntity = nullptr;  // in the Canvas panel, only use it with GetCanvasEntity
	VkDescriptorSet m_canvasTexture = VK_NULL_HANDLE;
	glm::vec2 m_canvasPosition{0.0f};         // of the top left of the canvas in the panel, in pixels
	float m_canvasScale    = 1.0f;            // from units of the canvas to pixels
	bool m_isCanvasFitted  = true;            // always show the whole canvas, until the user zooms or moves it
	bool m_isMovingCanvas  = false;           // since the right or middle button was pressed in the panel
	bool m_isCanvasHovered = false;

	UIElement* m_selectedElement = nullptr;  // of the canvas of the selected entity, only use it with GetSelectedElement
	bool m_showSelectedElement   = false;    // in the Properties panel, at the next frame
	glm::vec2 m_lastClick{-1.0f};            // where an element was selected
	ElementDrag m_elementDrag;

	AssetsPanel m_assetsPanel;

	std::deque<LogMessage> m_logMessages;
	std::array<bool, 3> m_showLog{true, true, true};  // Info, Warn and Error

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
	void RequestFileAction(FileAction action, const std::string& sceneToLoad = "");
	void RunFileAction();
	void NewScene();
	void OpenScene(const std::string& filePath);
	bool SaveScene(bool chooseFile);
	std::string GetSceneText();
	const std::string& GetSceneFilePath() const;  // of the same scene
	bool HasUnsavedChanges() { return GetSceneText() != m_savedText; }
	void SaveClosedWindows();
	static void WindowCloseCallback(GLFWwindow* window);

	void SetPlaying(EditorState state);
	static void DrawBoneCombo(Entity& entity);
	void DrawRigidBody(Shared<Entity> entity);
	void DrawPhysicsMaterial(Component::RigidBody& rigidBody);
	static void DrawMaterial(Shared<Entity> entity);
	static void DrawMaterialSlot(MaterialSlot& slot, const Material& modelMaterial);
	// value is for the materials that can also have a number instead of a picture
	static void DrawMaterialPicture(
		const char* label,
		MaterialSlot& slot,
		Material::TextureIndices index,
		const Material& modelMaterial,
		std::optional<float>* value = nullptr,
		float modelValue            = 0.0f
	);
	static void DrawMaterialValue(std::optional<float>& value, float modelValue, bool hasModelPicture);
	void DrawCanvas(Shared<Entity> entity);
	static void DrawAudioSource(Shared<Entity> entity);
	void DrawElementList(std::vector<Unique<UIElement>>& elements);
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
	// also returns the point that was hit
	Shared<Entity> PickEntity(const glm::vec2& position, const glm::vec2& size, glm::vec3* point = nullptr);
	std::pair<glm::vec3, glm::vec3> GetMouseLine(const glm::vec2& position, const glm::vec2& size) const;
	glm::vec3 GetDropPosition(const glm::vec2& position, const glm::vec2& size);
	UIElement* GetSelectedElement();
	Shared<Entity> GetCanvasEntity();
	void DrawCanvasPanel();
	void DrawRenderSetting();
	void DrawAssets();
	void DrawLog();
	// These are false or nullptr, with an error message, when the file cannot be loaded.
	bool SetAsset(Entity& entity, const std::string& filePath);  // adds the component, or changes the file of it
	Shared<Entity> CreateEntityFromAsset(Scene* scene, const std::string& filePath, const glm::vec3& position);
	void DrawCanvasCombo(const Shared<Entity>& canvasEntity);
	void MoveCanvas(const glm::vec2& panelPosition, const glm::vec2& panelSize, const glm::vec2& canvasSize);
	void SelectElement(const Shared<Entity>& canvasEntity, const glm::vec2& position);
	void StartElementDrag(const glm::ivec2& side, bool canSelect);
	bool DrawElementFrame(const Shared<Entity>& canvasEntity, const glm::vec2& position);
	// nullptr has the entities without a parent
	using EntityTree = std::unordered_map<const Entity*, std::vector<Shared<Entity>>>;
	void DrawEntityNode(Scene* scene, const Shared<Entity>& entity, const EntityTree& tree, std::function<void()>& change);
	void DrawEntityMenu(Scene* scene, const Shared<Entity>& entity, std::function<void()>& change);
	static void MoveEntity(Scene* scene, Entity* entity, Entity* parent, const Entity* neighbor, bool isBelow);
	void DrawComponents(Shared<Entity> entity);
	template <typename T>
	void DisplayAddComponentEntry(const std::string& entryName);
	template <typename T>
	void DisplayAddComponentFromFile(const std::string& entryName);
	void SetEditorStyle();
	void SetEditorThemeColors();
};
}  // namespace Rava
