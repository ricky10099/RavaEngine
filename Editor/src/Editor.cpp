#include "ravapch.h"

#include <ranges>

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>
#include <imgui/backends/imgui_impl_glfw.h>
#include <imgui/backends/imgui_impl_vulkan.h>
#include <ImGuizmo/ImGuizmo.h>

#include "Editor.h"
#include "Rava/Core/FileUtils.h"
#include "Rava/Vulkan/VKUtils.h"
#include "Rava/Core/Engine.h"
#include "Rava/Scene/SceneSerializer.h"
#include "Rava/Scene/TypeRegistry.h"
#include "Rava/Vulkan/Renderer.h"
#include "Rava/Scene/Components.h"
#include "Rava/Scene/Entity.h"
#include "Rava/Scene/Camera.h"
#include "Rava/Resources/Skeleton.h"
#include "Rava/Core/Input.h"
#include "Rava/Core/Window.h"
#include "Rava/UI/Font.h"
#include "Rava/UI/UITexture.h"

namespace Rava {

namespace {
constexpr auto SCENES_DIR     = "Assets/Scenes";
constexpr auto ENTITY_PAYLOAD = "Entity";  // a pointer to the one that is dragged
constexpr float GIZMO_SIZE    = 64.0f;     // in pixels
constexpr float CLICK_SIZE    = 3.0f;      // in pixels, moving the mouse further than this is not a click
constexpr float DROP_DISTANCE = 5.0f;      // in meters from the camera, for a file that is dropped on the sky
Editor* s_instance            = nullptr;   // for the callback of the window

constexpr std::array LOG_LEVELS{"Info", "Warn", "Error"};
constexpr std::array LOG_COLORS{
	ImVec4{0.95f, 0.96f, 0.98f, 1.0f},
	ImVec4{1.0f, 0.8f, 0.25f, 1.0f},
	ImVec4{1.0f, 0.4f, 0.35f, 1.0f}
};

// The index in LOG_LEVELS, Critical is shown as an Error.
int GetLevelIndex(const LogMessage& message) {
	return std::clamp(static_cast<int>(message.level) - static_cast<int>(spdlog::level::info), 0, 2);
}

// The path of the file of the Assets panel that is dropped on this area of the current window. Other types are ignored.
std::optional<std::string> GetDroppedAsset(const ImRect& area, std::initializer_list<AssetType> types) {
	const ImGuiPayload* dragged = ImGui::GetDragDropPayload();
	if (!dragged || !dragged->IsDataType(AssetsPanel::PAYLOAD)
		|| !std::ranges::contains(types, GetAssetType(static_cast<const char*>(dragged->Data)))) {
		return std::nullopt;
	}

	std::optional<std::string> filePath;
	if (ImGui::BeginDragDropTargetCustom(area, ImGui::GetID("Dropped Asset"))) {
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(AssetsPanel::PAYLOAD)) {
			filePath = static_cast<const char*>(payload->Data);
		}
		ImGui::EndDragDropTarget();
	}
	return filePath;
}
}  // namespace

Editor::Editor(Engine& engine)
	: m_engine(engine)
	, m_gizmoType(ImGuizmo::OPERATION::TRANSLATE) {
	const Window& window = m_engine.GetWindow();
	m_editorCamera.SetPerspectiveProjection(
		glm::radians(50.f), static_cast<float>(window.Width()) / window.Height(), 0.1f, 100.f
	);
	m_editorCamera.SetViewYXZ(m_editorCameraPosition, m_editorCameraRotation);
}

void Editor::Init(VkRenderPass renderPass, u32 imageCount) {
	// set up a descriptor pool stored on this instance, see header for more comments on this.
	VkDescriptorPoolSize pool_sizes[] = {
		{			   VK_DESCRIPTOR_TYPE_SAMPLER, 1000},
		{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000},
		{		 VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000},
		{		 VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000},
		{  VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000},
		{  VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000},
		{        VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000},
		{        VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000},
		{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000},
		{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000},
		{      VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000}
	};

	VkDescriptorPoolCreateInfo pool_info = {};
	pool_info.sType                      = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	pool_info.flags                      = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
	pool_info.maxSets                    = 1000 * IM_ARRAYSIZE(pool_sizes);
	pool_info.poolSizeCount              = static_cast<u32>(IM_ARRAYSIZE(pool_sizes));
	pool_info.pPoolSizes                 = pool_sizes;

	VkResult result = vkCreateDescriptorPool(VKContext->GetLogicalDevice(), &pool_info, nullptr, &m_descriptorPool);
	VK_CHECK(result, "Failed to set up Descriptor pool for ImGui");

	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	(void)io;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;  // Enable Keyboard Controls
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;   // Enable Gamepad Controls
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;      // Enable Docking
	io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;    // Enable Multi-Viewport / Platform Windows

	float fontSize = 18.0f;
	io.Fonts->AddFontFromFileTTF(
		"Assets/System/Fonts/GenJyuuGothic/GenJyuuGothicX-Monospace-Regular.ttf",
		fontSize,
		nullptr,
		io.Fonts->GetGlyphRangesChineseFull()
	);
	io.Fonts->AddFontFromFileTTF(
		"Assets/System/Fonts/GenJyuuGothic/GenJyuuGothicX-Monospace-Light.ttf",
		fontSize,
		nullptr,
		io.Fonts->GetGlyphRangesChineseFull()
	);
	io.FontDefault = io.Fonts->AddFontFromFileTTF(
		"Assets/System/Fonts/GenJyuuGothic/GenJyuuGothicX-Monospace-Bold.ttf",
		fontSize,
		nullptr,
		io.Fonts->GetGlyphRangesChineseFull()
	);

	SetEditorStyle();
	SetEditorThemeColors();
	SaveClosedWindows();

	// Setup Platform/Renderer backends
	// Initialize imgui for vulkan
	ImGui_ImplGlfw_InitForVulkan((GLFWwindow*)m_engine.GetGLFWWindow(), true);
	ImGui_ImplVulkan_InitInfo init_info = {};
	init_info.Instance                  = VKContext->GetInstance();
	init_info.PhysicalDevice            = VKContext->GetPhysicalDevice();
	init_info.Device                    = VKContext->GetLogicalDevice();
	init_info.QueueFamily               = VKContext->GetPhysicalQueueFamilies().graphicsFamily;
	init_info.Queue                     = VKContext->GetGraphicsQueue();
	init_info.PipelineCache             = VK_NULL_HANDLE;
	init_info.DescriptorPool            = m_descriptorPool;
	init_info.RenderPass                = renderPass;
	init_info.Subpass                   = 0;
	init_info.Allocator                 = VK_NULL_HANDLE;
	init_info.MinImageCount             = 2;
	init_info.ImageCount                = imageCount;
	init_info.CheckVkResultFn           = CheckVKResult;
	ImGui_ImplVulkan_Init(&init_info);

	VkSamplerCreateInfo samplerInfo{};
	samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	samplerInfo.magFilter               = VK_FILTER_LINEAR;
	samplerInfo.minFilter               = VK_FILTER_LINEAR;
	samplerInfo.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerInfo.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerInfo.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerInfo.anisotropyEnable        = VK_FALSE;
	samplerInfo.maxAnisotropy           = 1.0f;
	samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
	samplerInfo.unnormalizedCoordinates = VK_FALSE;
	samplerInfo.compareEnable           = VK_FALSE;
	samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
	samplerInfo.mipmapMode              = VK_SAMPLER_MIPMAP_MODE_LINEAR;
	samplerInfo.mipLodBias              = 0.0f;
	samplerInfo.minLod                  = 0.0f;
	samplerInfo.maxLod                  = 0.0f;

	result = vkCreateSampler(VKContext->GetLogicalDevice(), &samplerInfo, nullptr, &m_textureSampler);
	VK_CHECK(result, "failed to create texture sampler!");

	// ask about unsaved changes before the window closes
	glfwSetWindowCloseCallback(m_engine.GetGLFWWindow(), WindowCloseCallback);
	s_instance = this;
}

// Keeps the closed windows in imgui.ini, which only has the places of the windows.
void Editor::SaveClosedWindows() {
	ImGuiSettingsHandler handler;
	handler.TypeName   = "Editor";
	handler.TypeHash   = ImHashStr(handler.TypeName);
	handler.UserData   = this;
	handler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler* handler, const char*) { return handler->UserData; };
	handler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler*, void* editor, const char* line) {
		for (EditorWindow* window : static_cast<Editor*>(editor)->m_windows) {
			if (line == std::format("Closed={}", window->name)) {
				window->isOpen = false;
			}
		}
	};
	handler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* file) {
		file->append("[Editor][Windows]\n");
		for (const EditorWindow* window : static_cast<Editor*>(handler->UserData)->m_windows) {
			if (!window->isOpen) {
				file->appendf("Closed=%s\n", window->name);
			}
		}
		file->append("\n");
	};
	ImGui::AddSettingsHandler(&handler);
}

Editor::~Editor() {
	s_instance = nullptr;
	if (m_descriptorPool == VK_NULL_HANDLE) {
		return;
	}
	ImGui_ImplVulkan_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	vkDestroyDescriptorPool(VKContext->GetLogicalDevice(), m_descriptorPool, nullptr);
	vkDestroySampler(VKContext->GetLogicalDevice(), m_textureSampler, nullptr);
}

void Editor::NewFrame() {
	ImGui_ImplVulkan_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();
	ImGuizmo::BeginFrame();
}

void Editor::Render(VkCommandBuffer commandBuffer) {
	ImGui::Render();
	ImDrawData* drawdata = ImGui::GetDrawData();
	ImGui_ImplVulkan_RenderDrawData(drawdata, commandBuffer);
}

// The panels that are dragged out of the main window. They can show the viewport, so the scene has to be drawn first.
void Editor::RenderOtherWindows() {
	ImGuiIO& io = ImGui::GetIO();
	if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
		ImGui::UpdatePlatformWindows();
		ImGui::RenderPlatformWindowsDefault();
	}
}

void Editor::Organize(Scene* scene) {
	DrawMenuBar(scene);
	DrawDockSpace();
	DrawFilePopups(scene);
	// the code of the scene can destroy the selected entity while playing
	if (m_selectedEntity && !scene->GetRegistry().valid(m_selectedEntity->GetEntityID())) {
		m_selectedEntity = nullptr;
	}
	DrawProperties();  // before an entity can be selected, or a text that is typed here goes to the new one
	DrawSceneHierarchy(scene);
	DrawViewport();
	DrawCanvasPanel();  // after the canvas can be removed
	DrawAssets();
	DrawLog();

	DrawRenderSetting();
	GizmoInputHandle();
	m_engine.overlay.showGrid = m_state != EditorState::Run;  // Run looks like the game

	//ImGui::ShowDemoWindow();
}

// The whole window is a place to dock the panels.
void Editor::DrawDockSpace() {
	const ImGuiViewport* window = ImGui::GetMainViewport();
	const ImGuiID dockSpace     = ImGui::GetID("Editor Dock Space");

	// The first layout. After that, ImGui keeps the layout of the user in imgui.ini.
	if (!ImGui::DockBuilderGetNode(dockSpace)) {
		ImGui::DockBuilderAddNode(dockSpace, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockSpace, window->WorkSize);

		ImGuiID center     = dockSpace;
		ImGuiID right      = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.3f, nullptr, &center);
		ImGuiID left       = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.27f, nullptr, &center);
		ImGuiID bottomLeft = ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.33f, nullptr, &left);

		ImGui::DockBuilderDockWindow("Viewport", center);
		ImGui::DockBuilderDockWindow("Canvas", center);
		ImGui::DockBuilderDockWindow("Scene Hierarchy", left);
		ImGui::DockBuilderDockWindow("Render Setting", bottomLeft);
		ImGui::DockBuilderDockWindow("Properties", right);
		ImGui::DockBuilderFinish(dockSpace);
	}

	// below the Viewport, also for a layout that was saved before there was this panel
	const ImGuiWindowSettings* viewport = ImGui::FindWindowSettingsByID(ImHashStr("Viewport"));
	const ImGuiDockNode* node           = viewport ? ImGui::DockBuilderGetNode(viewport->DockId) : nullptr;
	if (node && !ImGui::FindWindowSettingsByID(ImHashStr("Log"))) {
		ImGui::DockBuilderSetNodeSize(node->ID, node->SizeRef);  // a saved node has no size before it is drawn
		const ImGuiID bottom = ImGui::DockBuilderSplitNode(node->ID, ImGuiDir_Down, 0.25f, nullptr, nullptr);
		ImGui::DockBuilderDockWindow("Log", bottom);
		ImGui::DockBuilderFinish(dockSpace);
	}
	const ImGuiWindowSettings* log = ImGui::FindWindowSettingsByID(ImHashStr("Log"));
	if (log && !ImGui::FindWindowSettingsByID(ImHashStr("Assets"))) {
		ImGui::DockBuilderDockWindow("Assets", log->DockId);  // a tab next to it
	}

	// the X of a group closes all of its windows, so only the tabs have one
	ImGui::DockSpaceOverViewport(dockSpace, window, ImGuiDockNodeFlags_NoCloseButton);
}

void Editor::DrawRenderSetting() {
	if (!m_renderSettingWindow.isOpen) {
		return;
	}
	ImGui::Begin(m_renderSettingWindow.name, &m_renderSettingWindow.isOpen);
	ImGui::ColorEdit3("Clear Color", (float*)&m_engine.clearColor);
	float gamma = m_engine.GetGamma();
	if (ImGui::DragFloat("Gamma", &gamma, 0.1f, 0.0f, 10.0f)) {
		m_engine.SetGamma(gamma);
	}
	float exposure = m_engine.GetExposure();
	if (ImGui::DragFloat("Exposure", &exposure, 0.1f, 0.0f, 10.0f)) {
		m_engine.SetExposure(exposure);
	}
	const auto getResolutionName = [](u32 resolution) { return resolution == 0 ? "Off" : std::to_string(resolution); };
	const u32 shadowResolution   = m_engine.GetShadowResolution();
	if (ImGui::BeginCombo("Shadow Resolution", getResolutionName(shadowResolution).c_str())) {
		for (u32 resolution : {0, 512, 1024, 2048, 4096}) {
			if (ImGui::Selectable(getResolutionName(resolution).c_str(), resolution == shadowResolution)) {
				m_engine.SetShadowResolution(resolution);
			}
		}
		ImGui::EndCombo();
	}
	ImGui::SetItemTooltip("Of the directional light. Higher is sharper, but slower");
	ImGui::Checkbox("Show Collider", &m_engine.overlay.showCollider);
	ImGui::Checkbox("Show Rigging Bone", &m_engine.overlay.showBone);
	ImGui::Checkbox("Show Navigation", &m_engine.overlay.showNavigation);
	ImGui::SetItemTooltip(
		"Where characters can walk: green can be reached, red cannot. Only in a scene that builds its navigation, "
		"and changes are seen after playing the scene"
	);
	ImGui::Checkbox("Show Screen Space UI", &m_engine.showUI);
	ImGui::SetItemTooltip("In the Viewport. While it is hidden, its buttons cannot be clicked there");
	ImGui::End();
}

void Editor::DrawAssets() {
	if (!m_assetsWindow.isOpen) {
		return;
	}
	if (ImGui::Begin(m_assetsWindow.name, &m_assetsWindow.isOpen)) {
		const std::string openedFile = m_assetsPanel.Draw(m_textureSampler);
		if (GetAssetType(openedFile) == AssetType::Scene && m_state == EditorState::Edit) {
			RequestFileAction(FileAction::Load, openedFile);
		}
	}
	ImGui::End();
}

bool Editor::SetAsset(Entity& entity, const std::string& filePath) {
	bool isLoaded = false;
	switch (GetAssetType(filePath)) {
		case AssetType::Model: {
			Component::Model model(filePath);
			isLoaded = model.model != nullptr;
			if (!isLoaded) {
				break;
			}
			if (entity.HasComponent<Component::Model>()) {
				auto* current = entity.GetComponent<Component::Model>();
				model.offset  = current->offset;
				model.enable  = current->enable;
				*current      = std::move(model);
			} else {
				entity.AddComponent<Component::Model>(std::move(model));
			}
			if (entity.HasComponent<Component::RigidBody>()) {
				entity.GetComponent<Component::RigidBody>()->CreateActor(entity);  // the collider has the size of the model
			}
			break;
		}
		case AssetType::Sound: {
			Component::AudioSource source(filePath);
			isLoaded = source.sound != nullptr;
			if (!isLoaded) {
				break;
			}
			if (entity.HasComponent<Component::AudioSource>()) {
				entity.GetComponent<Component::AudioSource>()->SetFile(filePath);
			} else {
				entity.AddComponent<Component::AudioSource>(std::move(source));
			}
			break;
		}
		case AssetType::Picture: {
			constexpr auto DIFFUSE = Material::DIFFUSE_MAP_INDEX;
			const auto texture     = Texture::Load(filePath, Material::IsSRGB(DIFFUSE));
			isLoaded               = texture != nullptr;
			if (!isLoaded) {
				break;
			}
			const bool hasMaterial = entity.HasComponent<Component::Material>();
			auto* material         = hasMaterial ? entity.GetComponent<Component::Material>() : entity.AddMaterial();
			material->slots.front().SetPicture(DIFFUSE, filePath);
			break;
		}
		default:
			break;
	}
	if (!isLoaded) {
		m_errorMessage = "Could not load " + filePath + ".\nThe reason is in the log.";
	}
	return isLoaded;
}

Shared<Entity> Editor::CreateEntityFromAsset(Scene* scene, const std::string& filePath, const glm::vec3& position) {
	auto entity = scene->CreateEntity<Entity>(PathToUtf8(Utf8ToPath(filePath).stem()));
	if (!SetAsset(*entity, filePath)) {
		entity->Destroy();
		return nullptr;
	}

	entity->SetPosition(position);
	if (entity->HasComponent<Component::Model>()) {
		// the origin of a model can be anywhere, so put its lowest point there
		const float bottom = entity->GetComponent<Component::Model>()->model->GetBounds().lower.y;
		entity->Translate({0.0f, -bottom, 0.0f});
	}
	m_selectedEntity  = entity;
	m_selectedElement = nullptr;
	return entity;
}

// The messages of ENGINE_INFO, LOG_INFO and the levels above.
void Editor::DrawLog() {
	for (LogMessage& message : Log::TakeMessages()) {
		LogMessage* last = m_logMessages.empty() ? nullptr : &m_logMessages.back();
		if (last && last->level == message.level && last->text == message.text) {
			last->time = message.time;
			last->count++;
		} else {
			m_logMessages.push_back(std::move(message));
		}
	}
	while (m_logMessages.size() > Log::MAX_MESSAGES) {
		m_logMessages.pop_front();
	}

	if (!m_logWindow.isOpen) {
		return;  // after the messages are taken, so that it has them when it is opened
	}
	if (ImGui::Begin(m_logWindow.name, &m_logWindow.isOpen)) {
		if (ImGui::Button("Clear")) {
			m_logMessages.clear();
		}
		std::array<int, LOG_LEVELS.size()> counts{};
		for (const LogMessage& message : m_logMessages) {
			counts[GetLevelIndex(message)] += message.count;
		}
		for (size_t i = 0; i < LOG_LEVELS.size(); ++i) {
			ImGui::SameLine();
			// only the part after ### is the ID, so it stays the same when the number changes
			const std::string label = std::format("{0} ({1})###{0}", LOG_LEVELS[i], counts[i]);
			ImGui::Checkbox(label.c_str(), &m_showLog[i]);
		}
		ImGui::Separator();

		ImGui::BeginChild("Messages");
		for (size_t i = 0; i < m_logMessages.size(); ++i) {
			const LogMessage& message = m_logMessages[i];
			const int level           = GetLevelIndex(message);
			if (!m_showLog[level]) {
				continue;
			}
			ImGui::PushID(static_cast<int>(i));
			ImGui::TextDisabled("%s", message.time.c_str());
			ImGui::SameLine();
			if (message.count > 1) {
				ImGui::TextDisabled("(x%d)", message.count);
				ImGui::SameLine();
			}
			ImGui::PushStyleColor(ImGuiCol_Text, LOG_COLORS[level]);
			ImGui::PushTextWrapPos();
			ImGui::TextUnformatted(message.text.c_str());
			ImGui::PopTextWrapPos();
			ImGui::PopStyleColor();
			if (ImGui::BeginPopupContextItem("Message")) {
				if (ImGui::MenuItem("Copy")) {
					ImGui::SetClipboardText(message.text.c_str());
				}
				ImGui::EndPopup();
			}
			ImGui::PopID();
		}
		// follow the new messages, until the user scrolls up
		if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
			ImGui::SetScrollHereY(1.0f);
		}
		ImGui::EndChild();
	}
	ImGui::End();
}

// Shows the scene, and the gizmo of the selected entity on top of it.
void Editor::DrawViewport() {
	if (!m_viewportWindow.isOpen) {
		m_viewportHovered = false;
		m_engine.SetViewportMouse({0.0f, 0.0f}, false);
		return;
	}
	if (std::exchange(m_focusViewport, false)) {
		ImGui::SetNextWindowFocus();
	}
	// Input only knows the main window, so do not let the viewport leave it on its own
	const ImGuiWindow* window = ImGui::FindWindowByName(m_viewportWindow.name);
	if (!window || !window->DockIsActive) {
		ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);
	}

	// the keys are for the camera and the game, and dragging is for the gizmo
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
	if (m_viewportHovered) {
		flags |= ImGuiWindowFlags_NoMove;
	}

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.0f, 0.0f});
	const bool visible = ImGui::Begin(m_viewportWindow.name, &m_viewportWindow.isOpen, flags);
	ImGui::PopStyleVar();

	m_viewportHovered    = false;
	const ImVec2 panel   = ImGui::GetContentRegionAvail();
	const glm::vec2 size = {std::floor(panel.x), std::floor(panel.y)};
	if (visible && size.x >= 1.0f && size.y >= 1.0f) {
		m_engine.SetViewportSize(static_cast<u32>(size.x), static_cast<u32>(size.y));

		const ImVec2 position = ImGui::GetCursorScreenPos();
		ImGui::Image((ImTextureID)m_viewportTexture, ImVec2{size.x, size.y});
		m_viewportHovered = ImGui::IsItemHovered();
		if (m_viewportHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
			ImGui::SetWindowFocus();  // so that the keys for the camera are not typed into a text field
		}
		if (m_state != EditorState::Run) {  // the mouse belongs to the game there
			const ImRect area(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
			if (const auto filePath = GetDroppedAsset(area, {AssetType::Model, AssetType::Sound})) {
				CreateEntityFromAsset(
					m_engine.GetCurrentScene(), *filePath, GetDropPosition({position.x, position.y}, size)
				);
			}
		}

		bool isMouseOverScene = m_viewportHovered;
		// the gizmo is for the editor camera
		if (m_state != EditorState::Run) {
			const bool isOverGizmo = DrawGizmo({position.x, position.y}, size);
			DrawGizmoButtons({position.x, position.y}, size);

			// the left button also moves the camera while the right one is held
			isMouseOverScene &= !isOverGizmo && !ImGui::IsAnyItemHovered() && !ImGui::IsMouseDown(ImGuiMouseButton_Right);
			if (isMouseOverScene && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !m_engine.GetUISystem().IsMouseUsed()) {
				m_selectedEntity = PickEntity({position.x, position.y}, size);
			}
		}

		const ImVec2 windowPosition = ImGui::GetMainViewport()->Pos;
		m_engine.SetViewportMouse({position.x - windowPosition.x, position.y - windowPosition.y}, isMouseOverScene);
	} else {
		m_engine.SetViewportMouse({0.0f, 0.0f}, false);
	}
	ImGui::End();
}

void Editor::GizmoInputHandle() {
	// do not react to keys that are meant for the game or for a text field
	if (m_state == EditorState::Run || ImGui::GetIO().WantTextInput) {
		return;
	}

	if (!Input::IsMouseButtonPressing(Mouse::ButtonRight)) {
		if (Input::IsKeyPressed(Key::Q)) {
			if (!ImGuizmo::IsUsing()) {
				m_gizmoType = -1;
			}
		}
		if (Input::IsKeyPressed(Key::W)) {
			if (!ImGuizmo::IsUsing()) {
				m_gizmoType = ImGuizmo::OPERATION::TRANSLATE;
			}
		}
		if (Input::IsKeyPressed(Key::E)) {
			if (!ImGuizmo::IsUsing()) {
				m_gizmoType = ImGuizmo::OPERATION::ROTATE;
			}
		}
		if (Input::IsKeyPressed(Key::R)) {
			if (!ImGuizmo::IsUsing()) {
				m_gizmoType = ImGuizmo::OPERATION::SCALE;
			}
		}
	}
}

void Editor::ViewportRecreated(VkImageView viewportImage) {
	if (m_viewportTexture != VK_NULL_HANDLE) {
		ImGui_ImplVulkan_RemoveTexture(m_viewportTexture);
	}
	m_viewportTexture =
		ImGui_ImplVulkan_AddTexture(m_textureSampler, viewportImage, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void Editor::CanvasImageRecreated(VkImageView canvasImage) {
	if (m_canvasTexture != VK_NULL_HANDLE) {
		ImGui_ImplVulkan_RemoveTexture(m_canvasTexture);
	}
	m_canvasTexture = ImGui_ImplVulkan_AddTexture(m_textureSampler, canvasImage, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void Editor::SceneLoaded() {
	m_selectedEntity  = nullptr;
	m_selectedElement = nullptr;
	m_canvasEntity    = nullptr;
	m_elementDrag     = {};
	// the game can load another scene while playing
	if (m_state == EditorState::Edit && !m_isChangingPlay) {
		m_savedText = SceneSerializer::ToText(*m_engine.GetCurrentScene());
	}
}

void Editor::DrawMenuBar(Scene* scene) {
	const bool canEdit = m_state == EditorState::Edit;
	if (ImGui::BeginMainMenuBar()) {
		if (ImGui::BeginMenu("File")) {
			if (ImGui::MenuItem("New", "Ctrl+N", false, canEdit)) {
				RequestFileAction(FileAction::New);
			}
			if (ImGui::MenuItem("Load Scene...", "Ctrl+O", false, canEdit)) {
				RequestFileAction(FileAction::Load);
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Save", "Ctrl+S", false, canEdit)) {
				RequestFileAction(FileAction::Save);
			}
			if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S", false, canEdit)) {
				RequestFileAction(FileAction::SaveAs);
			}
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Window")) {
			for (EditorWindow* window : m_windows) {
				ImGui::MenuItem(window->name, nullptr, &window->isOpen);
			}
			ImGui::EndMenu();
		}

		const std::string& filePath = scene->GetFilePath();
		ImGui::TextDisabled("%s", filePath.empty() ? "(not saved to a file)" : filePath.c_str());
		if (!canEdit) {
			ImGui::TextDisabled("- Playing");
		}
		ImGui::EndMainMenuBar();
	}

	if (canEdit && m_waitingAction == FileAction::None) {
		if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_N)) {
			RequestFileAction(FileAction::New);
		} else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O)) {
			RequestFileAction(FileAction::Load);
		} else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S)) {
			RequestFileAction(FileAction::Save);
		} else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S)) {
			RequestFileAction(FileAction::SaveAs);
		}
	}
}

void Editor::DrawFilePopups(Scene* scene) {
	const char* unsavedTitle = "Unsaved changes";
	if (m_waitingAction != FileAction::None && !ImGui::IsPopupOpen(unsavedTitle)) {
		ImGui::OpenPopup(unsavedTitle);
	}
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2{0.5f, 0.5f});
	if (ImGui::BeginPopupModal(unsavedTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		const std::string& filePath = GetSceneFilePath();
		ImGui::Text("Save the changes to %s?", filePath.empty() ? "the new scene" : filePath.c_str());

		const bool save     = ImGui::Button("Save");
		ImGui::SameLine();
		const bool dontSave = ImGui::Button("Don't Save");
		ImGui::SameLine();
		const bool cancel   = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape);
		if (save || dontSave) {
			m_fileAction       = m_waitingAction;
			m_saveBeforeAction = save;
		}
		if (save || dontSave || cancel) {
			m_waitingAction = FileAction::None;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	const char* errorTitle = "Error";
	if (!m_errorMessage.empty() && !ImGui::IsPopupOpen(errorTitle)) {
		ImGui::OpenPopup(errorTitle);
	}
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2{0.5f, 0.5f});
	if (ImGui::BeginPopupModal(errorTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::TextUnformatted(m_errorMessage.c_str());
		if (ImGui::Button("OK")) {
			m_errorMessage.clear();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

void Editor::WindowCloseCallback(GLFWwindow* window) {
	if (s_instance && s_instance->HasUnsavedChanges()) {
		glfwSetWindowShouldClose(window, GLFW_FALSE);
		s_instance->m_waitingAction = FileAction::Exit;
	}
}

void Editor::RequestFileAction(FileAction action, const std::string& sceneToLoad) {
	m_sceneToLoad = sceneToLoad;
	const bool losesChanges = action == FileAction::New || action == FileAction::Load;
	if (losesChanges && HasUnsavedChanges()) {
		m_waitingAction = action;
	} else {
		m_fileAction = action;
	}
}

// Runs before the frame begins, because it can replace the scene.
void Editor::RunFileAction() {
	const FileAction action = std::exchange(m_fileAction, FileAction::None);
	if (std::exchange(m_saveBeforeAction, false) && !SaveScene(false)) {
		return;
	}

	switch (action) {
		case FileAction::New:
			NewScene();
			break;
		case FileAction::Load: {
			std::string filePath = std::exchange(m_sceneToLoad, "");
			if (!filePath.empty() || OpenFileDialog(filePath, SCENES_DIR, L"json")) {
				OpenScene(ToRelativePath(filePath));
			}
			break;
		}
		case FileAction::Save:
			SaveScene(false);
			break;
		case FileAction::SaveAs:
			SaveScene(true);
			break;
		case FileAction::Exit:
			glfwSetWindowShouldClose(m_engine.GetGLFWWindow(), GLFW_TRUE);
			break;
		case FileAction::None:
			break;
	}
}

void Editor::NewScene() {
	auto scene = std::make_unique<Scene>("Scene");

	auto light = scene->CreateEntity<Entity>("Directional Light");
	light->AddComponent<Component::DirectionalLight>();
	auto camera = scene->CreateEntity<Entity>("Camera");
	camera->AddComponent<Component::Camera>(true);
	camera->SetPosition({0.0f, 2.0f, 8.0f});

	m_engine.LoadScene(std::move(scene));
}

void Editor::OpenScene(const std::string& filePath) {
	auto scene = SceneSerializer::Load(filePath);
	if (!scene) {
		m_errorMessage = "Could not load " + filePath + ".\nThe reason is in the log.";
		return;
	}
	m_engine.LoadScene(std::move(scene));
}

// Returns false when the scene is not saved.
bool Editor::SaveScene(bool chooseFile) {
	Scene* scene         = m_engine.GetCurrentScene();
	std::string filePath = GetSceneFilePath();
	if (chooseFile || filePath.empty()) {
		std::filesystem::create_directories(SCENES_DIR);
		if (filePath.empty()) {
			filePath = "NewScene.json";
		}
		if (!SaveFileDialog(filePath, SCENES_DIR, L"json")) {
			return false;
		}
		filePath = ToRelativePath(filePath);
	}

	std::string text = GetSceneText();
	if (!SceneSerializer::SaveText(text, filePath)) {
		m_errorMessage = "Could not save " + filePath + ".\nThe reason is in the log.";
		return false;
	}
	m_savedText = text;
	scene->SetFilePath(filePath);

	// The code of a scene class that is not registered is not in the file. Continue with what was saved.
	if (TypeRegistry::GetSceneType(*scene).empty()) {
		OpenScene(filePath);
	}
	return true;
}

// The scene as it is edited, not as it is while playing.
std::string Editor::GetSceneText() {
	if (m_state != EditorState::Edit) {
		return m_engine.GetPlayText();
	}
	return SceneSerializer::ToText(*m_engine.GetCurrentScene());
}

const std::string& Editor::GetSceneFilePath() const {
	return m_state != EditorState::Edit ? m_engine.GetPlayFilePath() : m_engine.GetCurrentScene()->GetFilePath();
}

void Editor::SetPlaying(EditorState state) {
	if (m_selectedEntity && m_selectedEntity->IsDestroyed()) {
		m_selectedEntity = nullptr;  // by the game, since the last frame
	}

	// The scene is created again, so find the selected entity by its place in the list. The list can also be another one
	// after playing, because the game can create and destroy entities. Then find it by its name.
	const auto getPlace = [this](const Shared<Entity>& entity) {
		const auto& entities = m_engine.GetCurrentScene()->GetAllEntities();
		const auto found     = std::ranges::find(entities, entity);
		return std::pair(found - entities.begin(), found == entities.end() ? "" : entity->GetName());
	};
	const auto findEntity = [this](const auto& place) -> Shared<Entity> {
		const auto& [index, name] = place;
		const auto& entities      = m_engine.GetCurrentScene()->GetAllEntities();
		if (index < std::ssize(entities) && entities[index]->GetName() == name) {
			return entities[index];
		}
		const auto found = std::ranges::find(entities, name, &Entity::GetName);
		return found == entities.end() ? nullptr : *found;
	};
	const auto selectedPlace = getPlace(m_selectedEntity);
	const auto canvasPlace   = getPlace(m_canvasEntity);

	size_t selectedElement = 0;
	const bool hasElement  = GetSelectedElement() != nullptr;
	if (hasElement) {
		const auto& elements = m_selectedEntity->GetComponent<Component::Canvas>()->elements;
		while (elements[selectedElement].get() != m_selectedElement) {
			++selectedElement;
		}
	}

	m_isChangingPlay = true;
	m_state          = state;
	if (state == EditorState::Edit) {
		m_engine.Stop();
	} else {
		m_engine.Play();
		m_viewportWindow.isOpen = true;
		m_focusViewport         = true;
	}
	m_isChangingPlay = false;

	m_canvasEntity   = findEntity(canvasPlace);
	m_selectedEntity = findEntity(selectedPlace);
	if (hasElement && m_selectedEntity && m_selectedEntity->HasComponent<Component::Canvas>()) {
		const auto& elements = m_selectedEntity->GetComponent<Component::Canvas>()->elements;
		m_selectedElement    = selectedElement < elements.size() ? elements[selectedElement].get() : nullptr;
	}
}

void Editor::Update() {
	RunFileAction();
	if (m_waitingAction != FileAction::None) {
		return;  // the question about unsaved changes is open
	}

	if (m_state == EditorState::Run) {
		RunButton();
	} else {
		EditorInputHandle();
		UpdateEditorCamera();
	}
}

void Editor::EditorInputHandle() {
	static glm::vec3 currentRotation{0.0f};
	if (Input::IsMouseButtonPressed(Mouse::Button1)) {
		m_mouseRotateStartPos = Input::GetMousePosition();
		currentRotation       = m_editorCameraRotation;
		m_isMovingCamera      = m_viewportHovered;
	}

	if (m_isMovingCamera && Input::IsMouseButtonPressing(Mouse::Button1)) {
		glm::vec3 moveDirection{0.0f};
		glm::vec3 rotation{0.0f};

		if (Input::IsKeyPressing(Key::W)) {
			moveDirection += m_editorCameraForward;
		}
		if (Input::IsKeyPressing(Key::S)) {
			moveDirection -= m_editorCameraForward;
		}
		if (Input::IsKeyPressing(Key::A)) {
			moveDirection -= m_editorCameraRight;
		}
		if (Input::IsKeyPressing(Key::D)) {
			moveDirection += m_editorCameraRight;
		}
		if (Input::IsKeyPressing(Key::Q)) {
			moveDirection += m_editorCameraUp;
		}
		if (Input::IsKeyPressing(Key::E)) {
			moveDirection -= m_editorCameraUp;
		}

		if (Input::IsMouseButtonPressed()) {
			m_mouseTranslateStartPos = Input::GetMousePosition();
		}

		if (Input::IsMouseButtonPressing()) {
			if (Input::GetMouseY() - m_mouseTranslateStartPos.y > 100.0f) {
				moveDirection -= m_editorCameraForward;
			} else if (Input::GetMouseY() - m_mouseTranslateStartPos.y < -100.0f) {
				moveDirection += m_editorCameraForward;
			}

			if (Input::GetMouseX() - m_mouseTranslateStartPos.x > 100.0f) {
				moveDirection += m_editorCameraUp;
			} else if (Input::GetMouseX() - m_mouseTranslateStartPos.x < -100.0f) {
				moveDirection -= m_editorCameraUp;
			}
		} else {
			rotation.y = (Input::GetMouseX() - m_mouseRotateStartPos.x) / m_engine.GetWindow().Width();
			rotation.x = (Input::GetMouseY() - m_mouseRotateStartPos.y) / m_engine.GetWindow().Height();
		}

		if (glm::dot(rotation, rotation) > std::numeric_limits<float>::epsilon()) {
			m_editorCameraRotation = currentRotation - 1.0f * rotation;
		}
		if (glm::dot(moveDirection, moveDirection) > std::numeric_limits<float>::epsilon()) {
			m_editorCameraPosition += 3.0f * Timestep::DeltaTime() * glm::normalize(moveDirection);
		}
	}

	if (Input::IsKeyPressed(Key::F5)) {
		if (m_state == EditorState::Edit) {
			SetPlaying(EditorState::Debug);
		} else if (m_state == EditorState::Debug) {
			SetPlaying(EditorState::Edit);
		}
	}

	if (Input::IsKeyPressed(Key::F7)) {
		auto& physicsSystem = m_engine.GetPhysicsSystem();
		if (physicsSystem.IsPaused()) {
			physicsSystem.Unpause();
		} else {
			physicsSystem.Pause();
		}
	}

	RunButton();
}


void Editor::RunButton() {
	if (Input::IsKeyPressed(Key::F6)) {
		if (m_state == EditorState::Edit) {
			SetPlaying(EditorState::Run);
		} else if (m_state == EditorState::Run) {
			SetPlaying(EditorState::Edit);
		}
	}
}


void Editor::UpdateEditorCamera() {
	m_engine.SetMainCamera(m_editorCamera);

	m_editorCamera.MoveCamera(m_editorCameraPosition, m_editorCameraRotation);
	m_editorCamera.SetAspectRatio(m_engine.GetAspectRatio());
	m_editorCamera.RecalculateProjection();
	m_editorCameraForward = {-sin(m_editorCameraRotation.y), 0.0f, -cos(m_editorCameraRotation.y)};
	m_editorCameraRight   = {-m_editorCameraForward.z, 0.0f, m_editorCameraForward.x};
	m_editorCameraUp      = {0.0f, 1.0f, 0.0f};
}

void Editor::DrawProperties() {
	if (!m_propertiesWindow.isOpen) {
		return;
	}
	ImGui::Begin(m_propertiesWindow.name, &m_propertiesWindow.isOpen);
	if (m_selectedEntity) {
		DrawComponents(m_selectedEntity);
		const ImRect& area = ImGui::GetCurrentWindow()->InnerRect;
		auto filePath      = GetDroppedAsset(area, {AssetType::Model, AssetType::Sound});
		if (!filePath && m_selectedEntity->HasComponent<Component::Model>()) {
			filePath = GetDroppedAsset(area, {AssetType::Picture});
		}
		if (filePath) {
			SetAsset(*m_selectedEntity, *filePath);
		}
	}

	ImGui::End();
}

void Editor::DrawSceneHierarchy(Scene* scene) {
	if (!m_sceneHierarchyWindow.isOpen) {
		return;
	}
	ImGui::Begin(m_sceneHierarchyWindow.name, &m_sceneHierarchyWindow.isOpen);

	EntityTree tree;
	for (const auto& entity : scene->GetAllEntities()) {
		tree[entity->GetParent()].push_back(entity);
	}

	std::function<void()> change;  // of the entities, after all of them are drawn
	for (const auto& entity : tree[nullptr]) {
		DrawEntityNode(scene, entity, tree, change);
	}
	m_shownEntity = m_selectedEntity.get();

	// dropped below the list
	const ImVec2 listEnd = ImGui::GetCursorScreenPos();
	const ImRect blank(listEnd, ImGui::GetCurrentWindow()->InnerRect.Max);
	if (blank.GetHeight() > 0.0f && ImGui::BeginDragDropTargetCustom(blank, ImGui::GetID("Blank"))) {
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(ENTITY_PAYLOAD)) {
			change = [scene, entity = *static_cast<Entity* const*>(payload->Data)] {
				MoveEntity(scene, entity, nullptr, nullptr, false);
			};
		}
		ImGui::EndDragDropTarget();
	}
	if (const auto filePath =
			GetDroppedAsset(ImGui::GetCurrentWindow()->InnerRect, {AssetType::Model, AssetType::Sound})) {
		change = [this, scene, filePath] { CreateEntityFromAsset(scene, *filePath, glm::vec3(0.0f)); };
	}

	if (change) {
		change();
		if (m_selectedEntity && m_selectedEntity->IsDestroyed()) {
			m_selectedEntity = {};
		}
	}

	if (ImGui::IsMouseDown(0) && ImGui::IsWindowHovered()) {
		m_selectedEntity = {};
	}

	// Right-click on blank space
	ImGuiPopupFlags flags = ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems;
	if (ImGui::BeginPopupContextWindow(0, flags)) {
		if (ImGui::MenuItem("Create Empty Entity")) {
			scene->CreateEntity<Entity>("Empty Entity");
		}
		for (auto& type : TypeRegistry::GetEntityTypes()) {
			if (type != "Entity" && ImGui::MenuItem(("Create " + type).c_str())) {
				TypeRegistry::CreateEntity(type, *scene, type);
			}
		}

		ImGui::EndPopup();
	}

	ImGui::End();
}

// Returns whether the mouse is over the gizmo.
bool Editor::DrawGizmo(const glm::vec2& position, const glm::vec2& size) {
	ImGuizmo::SetOrthographic(false);
	const auto& projectionMatrix = m_editorCamera.GetProjection();
	auto& viewMatrix             = m_editorCamera.GetView();
	ImGuizmo::SetDrawlist();  // of the viewport
	ImGuizmo::SetRect(position.x, position.y, size.x, size.y);
	ImGuizmo::SetGizmoSizeClipSpace(GIZMO_SIZE * 2.0f / glm::max(size.x, size.y));  // the same in every viewport

	if (m_selectedEntity && m_gizmoType != -1) {
		glm::mat4 matrix = m_selectedEntity->GetWorldMatrix();

		bool snap       = Input::IsKeyPressing(Key::LeftControl);
		float snapValue = 0.5f;
		if (m_gizmoType == ImGuizmo::OPERATION::ROTATE) {
			snapValue = 5.0f;
		}
		float snapValues[3] = {snapValue, snapValue, snapValue};

		ImGuizmo::Manipulate(
			glm::value_ptr(viewMatrix),
			glm::value_ptr(projectionMatrix),
			(ImGuizmo::OPERATION)m_gizmoType,
			ImGuizmo::LOCAL,
			glm::value_ptr(matrix),
			nullptr,
			snap ? snapValues : nullptr
		);

		if (ImGuizmo::IsUsing()) {
			m_selectedEntity->SetWorldMatrix(matrix);
		}
		return ImGuizmo::IsOver();
	}
	return false;
}

// At the top right of the viewport. They show the type of the gizmo, and W, E and R change it too.
void Editor::DrawGizmoButtons(const glm::vec2& position, const glm::vec2& size) {
	constexpr float BUTTON_SIZE = 30.0f;
	constexpr float SPACING     = 4.0f;
	constexpr float MARGIN      = 8.0f;

	struct GizmoButton {
		int type;
		const char* name;
		const char* tooltip;
	};
	constexpr GizmoButton BUTTONS[] = {
		{ImGuizmo::OPERATION::TRANSLATE, "##Translate", "Translate (W)"},
		{   ImGuizmo::OPERATION::ROTATE,    "##Rotate",    "Rotate (E)"},
		{    ImGuizmo::OPERATION::SCALE,     "##Scale",     "Scale (R)"},
	};
	constexpr int COUNT = IM_ARRAYSIZE(BUTTONS);

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	ImVec2 corner{position.x + size.x - MARGIN - COUNT * BUTTON_SIZE - (COUNT - 1) * SPACING, position.y + MARGIN};
	for (const auto& [type, name, tooltip] : BUTTONS) {
		const bool isSelected = m_gizmoType == type;
		if (isSelected) {
			const ImVec4 color = ImGui::GetStyleColorVec4(ImGuiCol_TabSelected);
			ImGui::PushStyleColor(ImGuiCol_Button, color);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color);
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, color);
		}
		ImGui::SetCursorScreenPos(corner);
		if (ImGui::Button(name, ImVec2{BUTTON_SIZE, BUTTON_SIZE})) {
			m_gizmoType = type;
		}
		if (isSelected) {
			ImGui::PopStyleColor(3);
		}
		ImGui::SetItemTooltip("%s", tooltip);

		// the icon, from the center of the button
		const ImU32 white = ImGui::GetColorU32(ImGuiCol_Text);
		const ImVec2 center{corner.x + BUTTON_SIZE / 2.0f, corner.y + BUTTON_SIZE / 2.0f};
		const auto at = [&](float x, float y) { return ImVec2{center.x + x, center.y + y}; };
		if (type == ImGuizmo::OPERATION::TRANSLATE) {
			// arrows in four directions
			drawList->AddLine(at(-8.0f, 0.0f), at(8.0f, 0.0f), white, 2.0f);
			drawList->AddLine(at(0.0f, -8.0f), at(0.0f, 8.0f), white, 2.0f);
			drawList->AddTriangleFilled(at(10.0f, 0.0f), at(6.0f, 4.0f), at(6.0f, -4.0f), white);
			drawList->AddTriangleFilled(at(-10.0f, 0.0f), at(-6.0f, -4.0f), at(-6.0f, 4.0f), white);
			drawList->AddTriangleFilled(at(0.0f, 10.0f), at(-4.0f, 6.0f), at(4.0f, 6.0f), white);
			drawList->AddTriangleFilled(at(0.0f, -10.0f), at(4.0f, -6.0f), at(-4.0f, -6.0f), white);
		} else if (type == ImGuizmo::OPERATION::ROTATE) {
			// a circle that ends with an arrow at the right
			drawList->PathArcTo(center, 7.5f, 0.0f, glm::radians(290.0f));
			drawList->PathStroke(white, ImDrawFlags_None, 2.0f);
			drawList->AddTriangleFilled(at(7.5f, -5.0f), at(12.0f, 1.0f), at(3.0f, 1.0f), white);
		} else {
			// a small box that grows to a big one
			drawList->AddRect(at(-9.0f, -9.0f), at(9.0f, 9.0f), white, 0.0f, ImDrawFlags_None, 1.5f);
			drawList->AddRectFilled(at(-9.0f, 1.0f), at(-1.0f, 9.0f), white);
			drawList->AddLine(at(-1.0f, 1.0f), at(4.0f, -4.0f), white, 2.0f);
			drawList->AddTriangleFilled(at(6.5f, -6.5f), at(6.5f, -0.5f), at(0.5f, -6.5f), white);
		}
		corner.x += BUTTON_SIZE + SPACING;
	}
}

// What is under the mouse is a line from the near to the far side of what the camera sees.
std::pair<glm::vec3, glm::vec3> Editor::GetMouseLine(const glm::vec2& position, const glm::vec2& size) const {
	const ImVec2 mouse          = ImGui::GetMousePos();
	const glm::vec2 clip        = {(mouse.x - position.x) / size.x * 2.0f - 1.0f, 1.0f - (mouse.y - position.y) / size.y * 2.0f};
	const glm::mat4 clipToWorld = glm::inverse(m_editorCamera.GetProjection() * m_editorCamera.GetView());
	glm::vec4 start             = clipToWorld * glm::vec4(clip, 0.0f, 1.0f);
	glm::vec4 end               = clipToWorld * glm::vec4(clip, 1.0f, 1.0f);
	return {glm::vec3(start / start.w), glm::vec3(end / end.w)};
}

// The entity or the ground under the mouse, otherwise a place in front of the camera.
glm::vec3 Editor::GetDropPosition(const glm::vec2& position, const glm::vec2& size) {
	glm::vec3 point;
	if (PickEntity(position, size, &point)) {
		return point;
	}

	const auto [start, end] = GetMouseLine(position, size);
	const float height      = start.y - end.y;
	const float ground      = height != 0.0f ? start.y / height : -1.0f;  // where the line is at Y = 0, from 0 to 1
	if (ground >= 0.0f && ground <= 1.0f) {
		return glm::mix(start, end, ground);
	}
	return start + glm::normalize(end - start) * DROP_DISTANCE;
}

// The nearest entity under the mouse, nullptr when there is none. Entities that draw nothing cannot be picked.
Shared<Entity> Editor::PickEntity(const glm::vec2& position, const glm::vec2& size, glm::vec3* point) {
	const auto [startPoint, endPoint] = GetMouseLine(position, size);
	const glm::vec4 start(startPoint, 1.0f);
	const glm::vec4 end(endPoint, 1.0f);

	Shared<Entity> nearestEntity;
	float nearest       = 1.0f;
	const auto checkHit = [&](const Shared<Entity>& entity, std::optional<float> hit) {
		if (hit && *hit <= nearest) {
			nearest       = *hit;
			nearestEntity = entity;
		}
	};
	for (const auto& entity : m_engine.GetCurrentScene()->GetAllEntities()) {
		const glm::mat4 world = entity->GetWorldMatrix();
		if (entity->HasComponent<Component::Model>()) {
			const auto& mesh = *entity->GetComponent<Component::Model>();
			if (mesh.model) {
				const glm::mat4 worldToModel = glm::inverse(world * mesh.offset.GetTransform());
				const bool isAnimated        = entity->HasComponent<Component::Animation>() && mesh.HasSkeleton();
				const Skeleton* skeleton     = isAnimated ? &mesh.pose->skeleton : nullptr;
				checkHit(
					entity, mesh.model->Raycast(glm::vec3(worldToModel * start), glm::vec3(worldToModel * end), skeleton)
				);
			}
		}
		if (entity->HasComponent<Component::PointLight>()) {
			// it is drawn as a circle that faces the camera
			const glm::vec3 center = glm::vec3(world[3]);
			const glm::vec3 line   = glm::vec3(end - start);
			const float hit        = glm::dot(center - glm::vec3(start), line) / glm::dot(line, line);
			const float distance   = glm::distance(glm::vec3(start) + line * hit, center);
			if (hit >= 0.0f && distance <= entity->GetComponent<Component::PointLight>()->radius) {
				checkHit(entity, hit);
			}
		}
	}
	if (nearestEntity && point) {
		*point = glm::mix(startPoint, endPoint, nearest);
	}
	return nearestEntity;
}

// nullptr when there is none, or when it was removed.
UIElement* Editor::GetSelectedElement() {
	if (m_selectedElement) {
		const bool hasCanvas = m_selectedEntity && m_selectedEntity->HasComponent<Component::Canvas>();
		if (!hasCanvas
			|| !std::ranges::contains(
				m_selectedEntity->GetComponent<Component::Canvas>()->elements, m_selectedElement, &Unique<UIElement>::get
			)) {
			m_selectedElement = nullptr;
		}
	}
	return m_selectedElement;
}

// The canvas in the Canvas panel. It stays there when something else is selected. nullptr when the scene has none.
Shared<Entity> Editor::GetCanvasEntity() {
	Scene* scene          = m_engine.GetCurrentScene();
	const auto& entities  = scene->GetAllEntities();
	const auto isInCanvas = [&](const Shared<Entity>& entity) {
		return entity && scene->GetRegistry().valid(entity->GetEntityID()) && entity->HasComponent<Component::Canvas>();
	};

	if (isInCanvas(m_selectedEntity)) {
		m_canvasEntity = m_selectedEntity;
	} else if (!isInCanvas(m_canvasEntity)) {
		const auto first = std::ranges::find_if(entities, isInCanvas);
		m_canvasEntity   = first == entities.end() ? nullptr : *first;
	}
	return m_canvasEntity;
}

// Shows one canvas without the scene. This is the place to select, move and resize its elements.
void Editor::DrawCanvasPanel() {
	if (!m_canvasWindow.isOpen) {
		m_isCanvasHovered = false;
		m_elementDrag     = {};
		m_isMovingCanvas  = false;
		return;
	}

	// next to the Viewport, for a layout that was saved before there was this panel
	if (const ImGuiWindow* viewport = ImGui::FindWindowByName(m_viewportWindow.name)) {
		ImGui::SetNextWindowDockID(viewport->DockId, ImGuiCond_FirstUseEver);
	}

	ImGuiWindowFlags flags = ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
	if (m_isCanvasHovered || m_elementDrag.isActive || m_isMovingCanvas) {
		flags |= ImGuiWindowFlags_NoMove;
	}
	const bool visible = ImGui::Begin(m_canvasWindow.name, &m_canvasWindow.isOpen, flags);
	m_isCanvasHovered  = false;

	const Shared<Entity> canvasEntity = GetCanvasEntity();
	if (visible && !canvasEntity) {
		ImGui::TextDisabled("There is no canvas in this scene. Add one with Add Component > Canvas.");
	}
	if (visible && canvasEntity) {
		DrawCanvasCombo(canvasEntity);

		const ImVec2 corner    = ImGui::GetCursorScreenPos();
		const ImVec2 available = ImGui::GetContentRegionAvail();
		const glm::vec2 panelPosition{corner.x, corner.y};
		const glm::vec2 panelSize{std::floor(available.x), std::floor(available.y)};
		if (panelSize.x >= 1.0f && panelSize.y >= 1.0f) {
			m_engine.SetCanvasImageSize(static_cast<u32>(panelSize.x), static_cast<u32>(panelSize.y));
			ImGui::Image((ImTextureID)m_canvasTexture, ImVec2{panelSize.x, panelSize.y});
			m_isCanvasHovered = ImGui::IsItemHovered();

			auto* canvas               = canvasEntity->GetComponent<Component::Canvas>();
			const glm::vec2 canvasSize = canvas->GetReferenceSize();
			MoveCanvas(panelPosition, panelSize, canvasSize);

			ImDrawList* drawList     = ImGui::GetWindowDrawList();
			const glm::vec2 position = panelPosition + m_canvasPosition;
			const glm::vec2 end      = position + canvasSize * m_canvasScale;
			drawList->PushClipRect(corner, ImVec2{corner.x + panelSize.x, corner.y + panelSize.y}, true);
			drawList->AddRect({position.x, position.y}, {end.x, end.y}, ImGui::GetColorU32(ImGuiCol_TextDisabled));

			const bool isMouseOverFrame = DrawElementFrame(canvasEntity, position);
			if (!isMouseOverFrame && m_isCanvasHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
				SelectElement(canvasEntity, position);
				if (GetSelectedElement()) {
					StartElementDrag({0, 0}, false);
				}
			}
			drawList->PopClipRect();

			m_engine.canvasView = {canvas, m_canvasPosition, m_canvasScale};
		}
	} else {
		m_elementDrag    = {};
		m_isMovingCanvas = false;
	}
	ImGui::End();
}

void Editor::DrawCanvasCombo(const Shared<Entity>& canvasEntity) {
	ImGui::SetNextItemWidth(200.0f);
	if (ImGui::BeginCombo("##Canvas", canvasEntity->GetName().c_str())) {
		for (const auto& entity : m_engine.GetCurrentScene()->GetAllEntities()) {
			if (!entity->HasComponent<Component::Canvas>()) {
				continue;
			}
			ImGui::PushID(static_cast<int>(entity->GetEntityID()));
			if (ImGui::Selectable(entity->GetName().c_str(), entity == canvasEntity)) {
				m_selectedEntity  = entity;
				m_selectedElement = nullptr;
			}
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (ImGui::Button("Fit")) {
		m_isCanvasFitted = true;
	}
	ImGui::SetItemTooltip("Show the whole canvas. Zoom with the mouse wheel, and move with the right or middle button");
	ImGui::SameLine();
	ImGui::Text("%.0f%%", m_canvasScale * 100.0f);
}

// Zooming and moving in the Canvas panel.
void Editor::MoveCanvas(const glm::vec2& panelPosition, const glm::vec2& panelSize, const glm::vec2& canvasSize) {
	constexpr float MARGIN    = 20.0f;
	constexpr float MIN_SCALE = 0.05f;
	constexpr float MAX_SCALE = 16.0f;
	constexpr float ZOOM_STEP = 1.15f;

	const ImGuiIO& io  = ImGui::GetIO();
	const bool canMove = m_isCanvasHovered && !m_elementDrag.isActive;
	if (canMove && io.MouseWheel != 0.0f) {
		// what is under the mouse stays there
		const glm::vec2 mouse = glm::vec2{io.MousePos.x, io.MousePos.y} - panelPosition;
		const glm::vec2 point = (mouse - m_canvasPosition) / m_canvasScale;
		m_canvasScale         = glm::clamp(m_canvasScale * std::pow(ZOOM_STEP, io.MouseWheel), MIN_SCALE, MAX_SCALE);
		m_canvasPosition      = mouse - point * m_canvasScale;
		m_isCanvasFitted      = false;
	}

	if (canMove
		&& (ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle))) {
		m_isMovingCanvas = true;
	}
	m_isMovingCanvas &= ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsMouseDown(ImGuiMouseButton_Middle);
	if (m_isMovingCanvas && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) {
		m_canvasPosition += glm::vec2{io.MouseDelta.x, io.MouseDelta.y};
		m_isCanvasFitted = false;
	}

	if (m_isCanvasFitted) {
		const glm::vec2 scale = glm::max(panelSize - 2.0f * MARGIN, glm::vec2{1.0f}) / canvasSize;
		m_canvasScale         = glm::clamp(glm::min(scale.x, scale.y), MIN_SCALE, MAX_SCALE);
		m_canvasPosition      = (panelSize - canvasSize * m_canvasScale) / 2.0f;
	}
	m_canvasPosition = glm::round(m_canvasPosition);  // on whole pixels, so that nothing is blurry
}

// Selects the element under the mouse that is in front. Clicking the same place again selects the one behind it.
// position is the top left of the canvas.
void Editor::SelectElement(const Shared<Entity>& canvasEntity, const glm::vec2& position) {
	const ImVec2 mousePosition = ImGui::GetMousePos();
	const glm::vec2 mouse      = {mousePosition.x, mousePosition.y};
	const bool isSamePlace     = glm::distance(mouse, m_lastClick) <= CLICK_SIZE;
	m_lastClick                = mouse;

	const auto& canvas    = *canvasEntity->GetComponent<Component::Canvas>();
	const glm::vec2 point = (mouse - position) / m_canvasScale;
	std::vector<UIElement*> found;
	for (const auto& element : canvas.elements) {
		const auto rect = element->GetRect(canvas.GetReferenceSize());
		if (element->enable && glm::all(glm::greaterThanEqual(point, rect.min)) && glm::all(glm::lessThan(point, rect.max))) {
			found.push_back(element.get());
		}
	}

	UIElement* selected = found.empty() ? nullptr : found.front();
	const auto current  = std::ranges::find(found, GetSelectedElement());
	if (isSamePlace && current != found.end()) {
		selected = found[(current - found.begin() + 1) % found.size()];
	}
	m_selectedEntity      = canvasEntity;
	m_selectedElement     = selected;
	m_showSelectedElement = selected != nullptr;
}

void Editor::StartElementDrag(const glm::ivec2& side, bool canSelect) {
	const ImVec2 mouse      = ImGui::GetMousePos();
	m_elementDrag           = {};
	m_elementDrag.isActive  = true;
	m_elementDrag.canSelect = canSelect;
	m_elementDrag.side      = side;
	m_elementDrag.mouse     = {mouse.x, mouse.y};
	m_elementDrag.position  = m_selectedElement->position;
	m_elementDrag.size      = m_selectedElement->size;
}

// The frame of the selected element in the Canvas panel. Dragging moves the element, or resizes it at the edges and corners.
// Returns whether the mouse is used for that.
bool Editor::DrawElementFrame(const Shared<Entity>& canvasEntity, const glm::vec2& position) {
	UIElement* element = GetSelectedElement();
	if (!element || m_selectedEntity != canvasEntity) {
		m_elementDrag = {};
		return false;
	}

	const float scale          = m_canvasScale;
	const ImVec2 mousePosition = ImGui::GetMousePos();
	const glm::vec2 mouse      = {mousePosition.x, mousePosition.y};

	if (m_elementDrag.isActive) {
		const glm::vec2 distance = mouse - m_elementDrag.mouse;
		m_elementDrag.hasMoved |= glm::length(distance) > CLICK_SIZE;
		if (m_elementDrag.hasMoved) {
			const float step    = ImGui::GetIO().KeyCtrl ? 10.0f : 1.0f;
			const auto snap     = [&](float value) { return std::round(value / step) * step; };
			element->position   = m_elementDrag.position;
			element->size       = m_elementDrag.size;
			const bool isMoving = m_elementDrag.side == glm::ivec2{0};
			for (int i = 0; i < 2; ++i) {
				const int side = m_elementDrag.side[i];
				if (isMoving) {
					element->position[i] = snap(m_elementDrag.position[i] + distance[i] / scale);
				} else if (side != 0) {
					// the opposite edge stays where it is, wherever the anchor is
					element->size[i]    = std::max(snap(m_elementDrag.size[i] + side * distance[i] / scale), 1.0f);
					const float growth  = element->size[i] - m_elementDrag.size[i];
					element->position[i] += element->anchor[i] * growth - (side < 0 ? growth : 0.0f);
				}
			}
		}
	}

	const auto rect     = element->GetRect(canvasEntity->GetComponent<Component::Canvas>()->GetReferenceSize());
	const glm::vec2 min = position + rect.min * scale;
	const glm::vec2 max = position + rect.max * scale;

	// the edges can be grabbed from both sides, but a small element still has some space inside to move it
	constexpr float EDGE_SIZE = 6.0f;
	const glm::vec2 inside    = glm::min((max - min) / 4.0f, glm::vec2{EDGE_SIZE});
	glm::ivec2 side{0};
	bool isMouseOver = m_isCanvasHovered && !m_isMovingCanvas;
	for (int i = 0; i < 2; ++i) {
		side[i] = mouse[i] < min[i] + inside[i] ? -1 : mouse[i] > max[i] - inside[i] ? 1 : 0;
		isMouseOver &= mouse[i] >= min[i] - EDGE_SIZE && mouse[i] <= max[i] + EDGE_SIZE;
	}

	if (m_elementDrag.isActive) {
		side = m_elementDrag.side;
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
			const bool isClick = !m_elementDrag.hasMoved && m_elementDrag.canSelect;
			m_elementDrag      = {};
			if (isClick) {
				SelectElement(canvasEntity, position);
				return true;
			}
		}
		isMouseOver = true;
	} else if (isMouseOver && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
		StartElementDrag(side, side == glm::ivec2{0});
	}

	if (isMouseOver) {
		ImGuiMouseCursor cursor = ImGuiMouseCursor_ResizeAll;
		if (side.x != 0 && side.y != 0) {
			cursor = side.x == side.y ? ImGuiMouseCursor_ResizeNWSE : ImGuiMouseCursor_ResizeNESW;
		} else if (side.x != 0) {
			cursor = ImGuiMouseCursor_ResizeEW;
		} else if (side.y != 0) {
			cursor = ImGuiMouseCursor_ResizeNS;
		}
		ImGui::SetMouseCursor(cursor);
	}

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const ImU32 color    = ImGui::GetColorU32(ImGuiCol_TabSelected);
	drawList->AddRect({min.x, min.y}, {max.x, max.y}, color, 0.0f, ImDrawFlags_None, 2.0f);
	for (int y = 0; y <= 2; ++y) {
		for (int x = 0; x <= 2; ++x) {
			if (x == 1 && y == 1) {
				continue;
			}
			constexpr float HANDLE_SIZE = 4.0f;  // from the center
			const glm::vec2 center      = glm::mix(min, max, glm::vec2{x, y} / 2.0f);
			const ImVec2 handleMin      = {center.x - HANDLE_SIZE, center.y - HANDLE_SIZE};
			const ImVec2 handleMax      = {center.x + HANDLE_SIZE, center.y + HANDLE_SIZE};
			drawList->AddRectFilled(handleMin, handleMax, ImGui::GetColorU32(ImGuiCol_Text));
			drawList->AddRect(handleMin, handleMax, color);
		}
	}
	return isMouseOver;
}

// Draws the children of the entity as well.
void Editor::DrawEntityNode(
	Scene* scene, const Shared<Entity>& entity, const EntityTree& tree, std::function<void()>& change
) {
	const auto children    = tree.find(entity.get());
	const bool hasChildren = children != tree.end();

	if (hasChildren && m_selectedEntity && m_selectedEntity.get() != m_shownEntity) {
		// show an entity that was selected somewhere else, such as in the viewport
		for (const Entity* parent = m_selectedEntity->GetParent(); parent; parent = parent->GetParent()) {
			if (parent == entity.get()) {
				ImGui::SetNextItemOpen(true);
			}
		}
	}

	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen
							 | ImGuiTreeNodeFlags_SpanAvailWidth;
	flags |= hasChildren ? ImGuiTreeNodeFlags_None : ImGuiTreeNodeFlags_Leaf;
	flags |= m_selectedEntity == entity ? ImGuiTreeNodeFlags_Selected : ImGuiTreeNodeFlags_None;
	const bool isOpen = ImGui::TreeNodeEx(entity.get(), flags, "%s", entity->GetName().c_str());

	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
		m_selectedEntity  = entity;
		m_selectedElement = nullptr;
	}
	DrawEntityMenu(scene, entity, change);

	if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoHoldToOpenOthers)) {
		Entity* dragged = entity.get();
		ImGui::SetDragDropPayload(ENTITY_PAYLOAD, &dragged, sizeof(dragged));
		ImGui::TextUnformatted(entity->GetName().c_str());
		ImGui::EndDragDropSource();
	}
	if (ImGui::BeginDragDropTarget()) {
		const ImGuiDragDropFlags dropFlags =
			ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect;
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(ENTITY_PAYLOAD, dropFlags)) {
			// near the upper or lower edge it is put above or below this one, otherwise it becomes a child of it
			const ImVec2 min     = ImGui::GetItemRectMin();
			const ImVec2 max     = ImGui::GetItemRectMax();
			const float place    = (ImGui::GetMousePos().y - min.y) / (max.y - min.y);
			const bool isAbove   = place < 0.25f;
			const bool isBelow   = place > 0.75f;
			Entity* parent       = isAbove || isBelow ? entity->GetParent() : entity.get();
			Entity* neighbor     = isAbove || isBelow ? entity.get() : nullptr;
			bool isBelowNeighbor = isBelow;
			if (isBelow && isOpen && hasChildren) {
				// this place is above the first child
				parent          = entity.get();
				neighbor        = children->second.front().get();
				isBelowNeighbor = false;
			}

			const ImU32 color = ImGui::GetColorU32(ImGuiCol_DragDropTarget);
			if (isAbove || isBelow) {
				const float lineY = isBelow ? max.y : min.y;
				ImGui::GetWindowDrawList()->AddLine({min.x, lineY}, {max.x, lineY}, color, 3.0f);
			} else {
				ImGui::GetWindowDrawList()->AddRect(min, max, color, 0.0f, 0, 2.0f);
			}
			if (payload->IsDelivery()) {
				change = [=, dragged = *static_cast<Entity* const*>(payload->Data)] {
					MoveEntity(scene, dragged, parent, neighbor, isBelowNeighbor);
				};
			}
		}
		ImGui::EndDragDropTarget();
	}

	if (isOpen) {
		if (hasChildren) {
			for (const auto& child : children->second) {
				DrawEntityNode(scene, child, tree, change);
			}
		}
		ImGui::TreePop();
	}
}

void Editor::DrawEntityMenu(Scene* scene, const Shared<Entity>& entity, std::function<void()>& change) {
	if (!ImGui::BeginPopupContextItem()) {
		return;
	}
	if (ImGui::MenuItem("Create Empty Child")) {
		change = [this, scene, entity] {
			auto child = scene->CreateEntity<Entity>("Empty Entity");
			child->SetParent(entity);
			*child->GetComponent<Component::Transform>() = {};  // at the parent
			m_selectedEntity = child;
		};
	}
	if (ImGui::MenuItem("Detach From Parent", nullptr, false, entity->GetParent() != nullptr)) {
		change = [entity] { entity->DetachParent(); };
	}
	if (ImGui::MenuItem("Delete Entity")) {
		change = [entity] { entity->Destroy(); };
	}
	ImGui::SetItemTooltip("Also deletes its children");
	ImGui::EndPopup();
}

// Puts the entity above or below the neighbor in the list, or at the end without one. parent can be nullptr.
void Editor::MoveEntity(Scene* scene, Entity* entity, Entity* parent, const Entity* neighbor, bool isBelow) {
	auto& entities  = scene->GetAllEntities();
	const auto item = std::ranges::find(entities, entity, &Shared<Entity>::get);
	// the game can destroy the entity while it is dragged
	if (item == entities.end() || entity == neighbor || (parent && !entity->CanHaveParent(parent))) {
		return;
	}

	const Shared<Entity> moved = *item;
	entities.erase(item);
	auto place = neighbor ? std::ranges::find(entities, neighbor, &Shared<Entity>::get) : entities.end();
	if (place != entities.end() && isBelow) {
		++place;
	}
	entities.insert(place, moved);

	if (!parent) {
		entity->DetachParent();
	} else if (parent != entity->GetParent()) {
		entity->SetParent(parent);
	}
}

void Editor::DrawComponents(Shared<Entity> entity) {
	if (entity->HasComponent<Component::Name>()) {
		auto& name = entity->GetComponent<Component::Name>()->data;
		char buffer[256];
		memset(buffer, 0, sizeof(buffer));
		strncpy_s(buffer, sizeof(buffer), name.data(), sizeof(buffer));
		if (ImGui::InputText("##Tag", buffer, sizeof(buffer))) {
			name = std::string(buffer);
		}
	}
	ImGui::SameLine();
	ImGui::PushItemWidth(-1);

	if (ImGui::Button("Add Component")) {
		ImGui::OpenPopup("Add Component");
	}

	if (ImGui::BeginPopup("Add Component")) {
		DisplayAddComponentEntry<Component::Camera>("Camera");
		DisplayAddComponentEntry<Component::PointLight>("Point Light");
		DisplayAddComponentEntry<Component::DirectionalLight>("Directional Light");
		DisplayAddComponentEntry<Component::Canvas>("Canvas");
		DisplayAddComponentFromFile<Component::Model>("Model");
		if (!entity->HasComponent<Component::Material>()
			&& ImGui::MenuItem("Material", nullptr, false, entity->HasComponent<Component::Model>())) {
			entity->AddMaterial();
		}
		DisplayAddComponentFromFile<Component::Animation>("Animation");
		DisplayAddComponentFromFile<Component::AudioSource>("Audio Source");
		if (!entity->HasComponent<Component::RigidBody>() && ImGui::MenuItem("Rigid Body")) {
			entity->AddRigidBody(PhysicsSystem::ColliderType::Box);
		}
		ImGui::EndPopup();
	}

	ImGui::PopItemWidth();

	DrawComponent<Component::Parent>(
		"Parent",
		entity,
		[&entity](auto& component) {
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(component->entity->GetName().c_str());
			ImGui::SameLine();
			if (ImGui::Button("Detach")) {
				entity->DetachParent();
			} else {
				DrawBoneCombo(*entity);
			}
		},
		false
	);

	DrawComponent<Component::Transform>(
		entity->GetParent() ? "Transform (from the parent)" : "Transform",
		entity,
		[](auto& component) {
			DrawVec3Control("Position", component->position);
			DrawRotationControl("Rotation", component->rotation);
			DrawVec3Control("Scale", component->scale, 1.0f);
		},
		false
	);

	DrawComponent<Component::Camera>("Camera", entity, [](auto& component) {
		auto& camera = component->view;

		DrawVec3Control("Offset Position", component->offset.position, 0.0f, 110.0f);
		DrawRotationControl("Offset Rotation", component->offset.rotation, 110.0f);

		ImGui::Checkbox("Main camera", &component->mainCamera);

		const char* projectionTypeStrings[]     = {"Perspective", "Orthographic"};
		const char* currentProjectionTypeString = projectionTypeStrings[(int)camera.GetProjectionType()];
		if (ImGui::BeginCombo("Projection", currentProjectionTypeString)) {
			for (int i = 0; i < 2; i++) {
				bool isSelected = currentProjectionTypeString == projectionTypeStrings[i];
				if (ImGui::Selectable(projectionTypeStrings[i], isSelected)) {
					currentProjectionTypeString = projectionTypeStrings[i];
					camera.SetProjectionType((Camera::ProjectionType)i);
				}

				if (isSelected) {
					ImGui::SetItemDefaultFocus();
				}
			}

			ImGui::EndCombo();
		}

		if (camera.GetProjectionType() == Camera::ProjectionType::Perspective) {
			float perspectiveVerticalFov = glm::degrees(camera.GetPerspectiveVerticalFOV());
			if (ImGui::DragFloat("Vertical FOV", &perspectiveVerticalFov)) {
				camera.SetPerspectiveVerticalFOV(glm::radians(perspectiveVerticalFov));
			}

			float perspectiveNear = camera.GetPerspectiveNearClip();
			if (ImGui::DragFloat("Near", &perspectiveNear)) {
				camera.SetPerspectiveNearClip(perspectiveNear);
			}

			float perspectiveFar = camera.GetPerspectiveFarClip();
			if (ImGui::DragFloat("Far", &perspectiveFar)) {
				camera.SetPerspectiveFarClip(perspectiveFar);
			}
		}

		if (camera.GetProjectionType() == Camera::ProjectionType::Orthographic) {
			float orthoSize = camera.GetOrthographicSize();
			if (ImGui::DragFloat("Size", &orthoSize)) {
				camera.SetOrthographicSize(orthoSize);
			}

			float orthoNear = camera.GetOrthographicNearClip();
			if (ImGui::DragFloat("Near", &orthoNear)) {
				camera.SetOrthographicNearClip(orthoNear);
			}

			float orthoFar = camera.GetOrthographicFarClip();
			if (ImGui::DragFloat("Far", &orthoFar)) {
				camera.SetOrthographicFarClip(orthoFar);
			}

			ImGui::Checkbox("Fixed Aspect Ratio", &component->fixedAspect);
		}
	});

	DrawComponent<Component::PointLight>("Point Light", entity, [](auto& component) {
		ImGui::ColorEdit3("Color", glm::value_ptr(component->color));
		ImGui::DragFloat("Intensity", &component->lightIntensity, 0.1f, 0.0f, 100.0f);
		ImGui::DragFloat("Radius", &component->radius, 0.1f, 0.0f, 100.0f);
	});

	DrawComponent<Component::DirectionalLight>("Directional Light", entity, [](auto& component) {
		ImGui::ColorEdit3("Color", glm::value_ptr(component->color));
		ImGui::DragFloat("Intensity", &component->lightIntensity, 0.1f, 0.0f, 100.0f);
	});

	DrawComponent<Component::Model>("Model", entity, [](auto& component) {
		DrawVec3Control("Offset Position", component->offset.position, 0.0f, 110.0f);
		DrawRotationControl("Offset Rotation", component->offset.rotation, 110.0f);
		DrawVec3Control("Offset Scale", component->offset.scale, 1.0f);
		ImGui::BeginDisabled(true);
		bool hasSkeleton = component->HasSkeleton();
		ImGui::Checkbox("Has skeleton", &hasSkeleton);
		ImGui::EndDisabled();
	});

	DrawMaterial(entity);

	DrawComponent<Component::Animation>("Animation", entity, [](auto& component) {
		if (component->animationList && component->animationList->Size() > 0) {
			std::string currentAnimationString = component->animationList->GetName(component->selectedIndex);
			if (ImGui::BeginCombo("##Animation Clip", currentAnimationString.c_str())) {
				for (int i = 0; i < component->animationList->Size(); i++) {
					bool isSelected = currentAnimationString == component->animationList->GetName(i);
					if (ImGui::Selectable(component->animationList->GetName(i).c_str(), isSelected)) {
						currentAnimationString = component->animationList->GetName(i);
						component->selectedIndex = i;
					}

					if (isSelected) {
						ImGui::SetItemDefaultFocus();
					}
				}

				ImGui::EndCombo();
			}

			float lineHeight  = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.0f;
			ImVec2 buttonSize = {lineHeight + 20.0f, lineHeight};
			ImGui::SameLine();
			if (ImGui::Button("Play", buttonSize)) {
				component->animationList->Start(component->selectedIndex);
			}
		}
	});

	DrawAudioSource(entity);
	DrawRigidBody(entity);
	DrawCanvas(entity);
}

// The entity has a parent.
void Editor::DrawBoneCombo(Entity& entity) {
	Entity* parent         = entity.GetParent();
	const auto* model      = parent->HasComponent<Component::Model>() ? parent->GetComponent<Component::Model>() : nullptr;
	const bool hasSkeleton = model && model->HasSkeleton();
	const std::string bone = entity.GetComponent<Component::Parent>()->bone;
	if (!hasSkeleton && bone.empty()) {
		return;
	}

	const bool isFound        = model && model->FindBone(bone);
	const std::string preview = bone.empty() ? "None" : isFound ? bone : bone + " (not found)";
	if (ImGui::BeginCombo("Bone", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
		if (ImGui::Selectable("None", bone.empty())) {
			entity.SetParent(parent);
		}
		if (hasSkeleton) {
			const auto& bones = model->pose->skeleton.bones;
			// every bone is below its parent
			const std::function<void(i32, int)> drawChildren = [&](i32 parentIndex, int depth) {
				for (i32 i = 0; i < std::ssize(bones); ++i) {
					if (bones[i].parentIndex != parentIndex) {
						continue;
					}
					const std::string& name = bones[i].name;
					if (!name.empty()) {  // the root of the file has no name
						ImGui::PushID(i);
						if (ImGui::Selectable((std::string(depth * 2, ' ') + name).c_str(), name == bone)) {
							entity.SetParent(parent, name);
						}
						ImGui::PopID();
					}
					drawChildren(i, name.empty() ? depth : depth + 1);
				}
			};
			drawChildren(NO_PARENT, 0);
		}
		ImGui::EndCombo();
	}
	ImGui::SetItemTooltip("Follows this bone of the model of the parent, such as a sword in a hand");
}

void Editor::DrawCanvas(Shared<Entity> entity) {
	if (m_showSelectedElement) {
		ImGui::TreeNodeSetOpen(ImGui::GetID((void*)typeid(Component::Canvas).hash_code()), true);
	}
	DrawComponent<Component::Canvas>("Canvas", entity, [this](auto& component) {
		using Space = Component::Canvas::Space;

		ImGui::Checkbox("Enable", &component->enable);
		int space = static_cast<int>(component->space);
		if (ImGui::Combo("Space", &space, "Screen\0World\0")) {
			component->space = static_cast<Space>(space);
			if (component->elements.empty()) {
				// a new canvas, so start with a shape that fits a name and an HP bar
				component->referenceResolution =
					component->space == Space::World ? glm::vec2{400.0f, 100.0f} : Component::Canvas{}.referenceResolution;
			}
		}
		ImGui::SetItemTooltip(
			"Screen: on top of the scene\nWorld: at the entity, such as a name or an HP bar. Buttons cannot be clicked"
		);
		ImGui::DragFloat2(
			"Reference",
			glm::value_ptr(component->referenceResolution),
			1.0f,
			1.0f,
			16384.0f,
			"%.0f",
			ImGuiSliderFlags_AlwaysClamp
		);
		if (component->space == Space::Screen) {
			ImGui::SetItemTooltip("The size of the screen that the UI is made for");
			ImGui::InputInt("Order", &component->order);
			ImGui::SetItemTooltip("Canvases with a higher order are in front of the others");
		} else {
			ImGui::SetItemTooltip("The shape of the canvas, in the units of its elements");
			DrawVec3Control("Offset", component->offset);
			ImGui::DragFloat(
				"Width", &component->worldWidth, 0.01f, 0.01f, 1000.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp
			);
			ImGui::SetItemTooltip("The size of the whole canvas in the world. The height follows from Reference");
			ImGui::Checkbox("Billboard", &component->isBillboard);
			ImGui::SetItemTooltip("Always face the camera, otherwise turn with the entity");
			ImGui::Checkbox("Constant Size", &component->isConstantSize);
			ImGui::SetItemTooltip(
				"As large as it is %.0f m away, at any distance", Component::Canvas::CONSTANT_SIZE_DISTANCE
			);
			ImGui::Checkbox("Hidden By Objects", &component->isHiddenByObjects);
			ImGui::SetItemTooltip("Otherwise it is also shown through the objects in front of it");
		}
		DrawElementList(component->elements);
	});
}

// The first element is in front, and the names can be dragged to change that.
void Editor::DrawElementList(std::vector<Unique<UIElement>>& elements) {
	static constexpr const char* PAYLOAD = "UIElement";
	constexpr size_t NONE                = static_cast<size_t>(-1);

	Unique<UIElement> added;
	if (ImGui::Button("Add Image")) {
		added = std::make_unique<UIImage>();
	}
	ImGui::SameLine();
	if (ImGui::Button("Add Text")) {
		added = std::make_unique<UIText>();
	}
	ImGui::SameLine();
	if (ImGui::Button("Add Button")) {
		added = std::make_unique<UIButton>();
	}
	size_t removed = NONE;
	size_t moved   = NONE;
	size_t movedTo = NONE;  // it is put in front of this one

	std::vector<u8> isOpen;
	for (size_t i = 0; i < elements.size(); ++i) {
		ImGui::PushID(static_cast<int>(i));
		// the part after ### is the id, so that the node stays open while the name is changed
		const std::string label = elements[i]->name + "###Element";
		const bool isSelected   = elements[i].get() == GetSelectedElement();
		if (m_showSelectedElement) {
			ImGui::SetNextItemOpen(isSelected);
		}
		if (isSelected) {
			ImGui::PushStyleColor(ImGuiCol_Header, ImGui::GetStyleColorVec4(ImGuiCol_TabSelected));
		}
		isOpen.push_back(ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_Framed | ImGuiTreeNodeFlags_SpanAvailWidth));
		if (isSelected) {
			ImGui::PopStyleColor();
			if (m_showSelectedElement) {
				ImGui::SetScrollHereY(0.0f);
			}
		}
		if (ImGui::IsItemClicked()) {
			m_selectedElement = elements[i].get();
		}

		if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoHoldToOpenOthers)) {
			ImGui::SetDragDropPayload(PAYLOAD, &i, sizeof(i));
			ImGui::TextUnformatted(elements[i]->name.c_str());
			ImGui::EndDragDropSource();
		}
		if (ImGui::BeginDragDropTarget()) {
			const ImGuiDragDropFlags flags =
				ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect;
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(PAYLOAD, flags)) {
				// above or below this one, depending on the half where the mouse is
				const ImVec2 min   = ImGui::GetItemRectMin();
				const ImVec2 max   = ImGui::GetItemRectMax();
				const bool isBelow = ImGui::GetMousePos().y > (min.y + max.y) * 0.5f;
				const float lineY  = isBelow ? max.y : min.y;
				ImGui::GetWindowDrawList()->AddLine(
					{min.x, lineY}, {max.x, lineY}, ImGui::GetColorU32(ImGuiCol_DragDropTarget), 3.0f
				);
				if (payload->IsDelivery()) {
					moved   = *static_cast<const size_t*>(payload->Data);
					movedTo = isBelow ? i + 1 : i;
				}
			}
			ImGui::EndDragDropTarget();
		}

		if (isOpen.back()) {
			ImGui::BeginGroup();
			if (!DrawElement(*elements[i])) {
				removed = i;
			}
			ImGui::EndGroup();
			if (ImGui::IsItemActive()) {  // something in the group
				m_selectedElement = elements[i].get();
			}
			ImGui::TreePop();
		}
		ImGui::PopID();
	}

	m_showSelectedElement = false;

	const size_t oldSize = elements.size();
	const bool isAdded   = added != nullptr;
	if (isAdded) {
		m_selectedElement = added.get();
	}
	const auto change    = [&](auto& list, auto newItem) {
		if (isAdded) {
			list.insert(list.begin(), std::move(newItem));
		} else if (removed != NONE) {
			list.erase(list.begin() + removed);
		} else if (moved < movedTo) {
			std::rotate(list.begin() + moved, list.begin() + moved + 1, list.begin() + movedTo);
		} else {
			std::rotate(list.begin() + movedTo, list.begin() + moved, list.begin() + moved + 1);
		}
	};
	if (!isAdded && removed == NONE && (moved >= oldSize || movedTo > oldSize)) {
		return;
	}
	change(elements, std::move(added));
	change(isOpen, u8{true});

	// the nodes are known by their index, so an open node has to follow its element
	for (size_t i = 0; i < isOpen.size(); ++i) {
		ImGui::PushID(static_cast<int>(i));
		ImGui::TreeNodeSetOpen(ImGui::GetID("###Element"), isOpen[i]);
		ImGui::PopID();
	}
}

// Returns false when the element should be removed.
bool Editor::DrawElement(UIElement& element) {
	auto* image  = dynamic_cast<UIImage*>(&element);
	auto* text   = dynamic_cast<UITextContent*>(&element);
	auto* button = dynamic_cast<UIButton*>(&element);

	char buffer[256]{};
	strncpy_s(buffer, sizeof(buffer), element.name.c_str(), _TRUNCATE);
	if (ImGui::InputText("Name", buffer, sizeof(buffer))) {
		element.name = buffer;
	}
	ImGui::Checkbox("Enable", &element.enable);

	if (image) {
		DrawImageFile(*image);
	}
	if (text) {
		DrawTextSettings(*text);
	}
	if (button) {
		ImGui::ColorEdit4("Text Color", glm::value_ptr(button->textColor));
	}

	DrawAnchorCombo("Anchor", element.anchor);
	ImGui::DragFloat2("Position", glm::value_ptr(element.position), 1.0f, 0.0f, 0.0f, "%g");
	ImGui::DragFloat2("Size", glm::value_ptr(element.size), 1.0f, 0.0f, 16384.0f, "%g", ImGuiSliderFlags_AlwaysClamp);
	ImGui::ColorEdit4("Color", glm::value_ptr(element.color));
	if (button) {
		ImGui::Checkbox("Interactable", &button->isInteractable);
		ImGui::ColorEdit4("Hover", glm::value_ptr(button->hoverColor));
		ImGui::SetItemTooltip("These are multiplied with Color");
		ImGui::ColorEdit4("Pressed", glm::value_ptr(button->pressedColor));
		ImGui::ColorEdit4("Disabled", glm::value_ptr(button->disabledColor));
	} else if (image) {
		ImGui::Checkbox("Blocks Buttons", &image->blocksButtons);
		ImGui::SetItemTooltip("Buttons behind it cannot be clicked through it");
		ImGui::SliderFloat("Fill", &image->fillAmount, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
	}

	return !ImGui::Button("Remove");
}

void Editor::DrawMaterial(Shared<Entity> entity) {
	DrawComponent<Component::Material>("Material", entity, [&entity](auto& component) {
		const auto* model = entity->HasComponent<Component::Model>() ? entity->GetComponent<Component::Model>()->model.get()
																	 : nullptr;
		if (!model) {
			ImGui::TextDisabled("There is no model");
			return;
		}

		component->AddMissingSlots(*entity);  // the model can be another one than when the component was added
		const auto& modelMaterials = model->GetMaterials();
		for (size_t i = 0; i < modelMaterials.size(); ++i) {
			ImGui::PushID(static_cast<int>(i));
			if (ImGui::TreeNodeEx(
					"Slot", ImGuiTreeNodeFlags_DefaultOpen, "%d: %s", static_cast<int>(i), modelMaterials[i].name.c_str()
				)) {
				DrawMaterialSlot(component->slots[i], modelMaterials[i]);
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
	});
}

void Editor::DrawMaterialSlot(MaterialSlot& slot, const Material& modelMaterial) {
	ImGui::ColorEdit4("Color", glm::value_ptr(slot.color));
	ImGui::SetItemTooltip("Multiplied with the colors of the material. White does not change them");

	const auto& modelValues = modelMaterial.pbrMaterial;
	DrawMaterialPicture("Diffuse", slot, Material::DIFFUSE_MAP_INDEX, modelMaterial);
	DrawMaterialPicture("Normal", slot, Material::NORMAL_MAP_INDEX, modelMaterial);
	DrawMaterialPicture(
		"Roughness", slot, Material::ROUGHNESS_MAP_INDEX, modelMaterial, &slot.roughness, modelValues.roughness
	);
	DrawMaterialPicture("Metallic", slot, Material::METALLIC_MAP_INDEX, modelMaterial, &slot.metallic, modelValues.metallic);
	DrawMaterialPicture("Emissive", slot, Material::EMISSIVE_MAP_INDEX, modelMaterial);
}

void Editor::DrawMaterialPicture(
	const char* label,
	MaterialSlot& slot,
	Material::TextureIndices index,
	const Material& modelMaterial,
	std::optional<float>* value,
	float modelValue
) {
	constexpr float LABEL_WIDTH = 85.0f;

	const auto& picture = slot.GetPicture(index);
	const ImVec2 start  = ImGui::GetCursorScreenPos();

	ImGui::PushID(label);
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::SameLine();
	ImGui::SetCursorScreenPos({start.x + LABEL_WIDTH, start.y});
	if (ImGui::Button("Picture...")) {
		std::string filePath;
		if (OpenFileDialog(filePath) && !filePath.empty()) {
			slot.SetPicture(index, ToRelativePath(filePath));
		}
	}
	ImGui::SetItemTooltip("Or drag one from the Assets window to this line");
	ImGui::SameLine();
	const bool hasModelPicture = modelMaterial.materialTextures[index] != nullptr;
	if (!picture.filePath.empty()) {
		if (DrawFileName(picture.filePath, picture.texture != nullptr)) {
			slot.SetPicture(index, "");
		}
	} else if (value) {
		DrawMaterialValue(*value, modelValue, hasModelPicture);
	} else {
		ImGui::TextDisabled(hasModelPicture ? "From the model" : "None");
	}

	// the whole line of the window, without a gap to the next one
	const ImRect& window = ImGui::GetCurrentWindow()->InnerRect;
	const float gap      = ImGui::GetStyle().ItemSpacing.y * 0.5f;
	const ImRect line(window.Min.x, start.y - gap, window.Max.x, start.y + ImGui::GetFrameHeight() + gap);
	if (const auto filePath = GetDroppedAsset(line, {AssetType::Picture})) {
		slot.SetPicture(index, *filePath);
	}
	ImGui::PopID();
}

void Editor::DrawMaterialValue(std::optional<float>& value, float modelValue, bool hasModelPicture) {
	bool isChanged = value.has_value();
	if (ImGui::Checkbox("##Change", &isChanged)) {
		value = isChanged ? std::optional(modelValue) : std::nullopt;
	}
	ImGui::SetItemTooltip("Use this value instead of the one of the model");
	ImGui::SameLine();
	ImGui::BeginDisabled(!value);
	ImGui::SetNextItemWidth(-1.0f);
	float shownValue   = value.value_or(modelValue);
	const char* format = !value && hasModelPicture ? "From the model" : "%.2f";
	if (ImGui::SliderFloat("##Value", &shownValue, 0.0f, 1.0f, format, ImGuiSliderFlags_AlwaysClamp)) {
		value = shownValue;
	}
	ImGui::EndDisabled();
}

void Editor::DrawImageFile(UIImage& image) {
	if (ImGui::Button("Picture...")) {
		std::string filePath;
		if (OpenFileDialog(filePath) && !filePath.empty()) {
			image.SetFile(ToRelativePath(filePath));
			if (image.texture) {
				image.size = image.texture->GetSize();
			}
		}
	}
	ImGui::SameLine();
	if (image.filePath.empty()) {
		ImGui::TextDisabled("None");
	} else if (DrawFileName(image.filePath, image.texture != nullptr)) {
		image.SetFile("");
	}
}

void Editor::DrawTextSettings(UITextContent& text) {
	// the text can have any length, so ImGui asks for more space when it is needed
	const auto resize = [](ImGuiInputTextCallbackData* data) {
		if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
			auto* string = static_cast<std::string*>(data->UserData);
			string->resize(data->BufTextLen);
			data->Buf = string->data();
		}
		return 0;
	};
	ImGui::InputTextMultiline(
		"Text",
		text.text.data(),
		text.text.capacity() + 1,
		{ImGui::CalcItemWidth(), ImGui::GetTextLineHeight() * 3.0f + ImGui::GetStyle().FramePadding.y * 2.0f},
		ImGuiInputTextFlags_CallbackResize,
		resize,
		&text.text
	);

	if (ImGui::Button("Font...")) {
		std::string filePath;
		if (OpenFileDialog(filePath, "Assets/System/Fonts") && !filePath.empty()) {
			text.SetFont(ToRelativePath(filePath));
		}
	}
	ImGui::SameLine();
	if (text.fontPath.empty()) {
		ImGui::TextDisabled("Default");
	} else if (DrawFileName(text.fontPath, text.font != nullptr)) {
		text.SetFont("");
	}

	ImGui::DragFloat("Font Size", &text.fontSize, 0.5f, 1.0f, 1000.0f, "%g", ImGuiSliderFlags_AlwaysClamp);
	DrawAnchorCombo("Align", text.alignment);
	ImGui::SetItemTooltip("Where the text is in the rectangle of the element");
}

void Editor::DrawAudioSource(Shared<Entity> entity) {
	DrawComponent<Component::AudioSource>("Audio Source", entity, [](auto& component) {
		if (ImGui::Button("Sound...")) {
			std::string filePath;
			if (OpenFileDialog(filePath) && !filePath.empty()) {
				component->SetFile(ToRelativePath(filePath));
			}
		}
		ImGui::SameLine();
		if (component->filePath.empty()) {
			ImGui::TextDisabled("None");
		} else if (DrawFileName(component->filePath, component->sound != nullptr)) {
			component->SetFile("");
		}

		// directly with the sound, so that it can also be heard while the scene is edited
		ImGui::BeginDisabled(!component->sound);
		if (component->sound && component->sound->IsPlaying()) {
			if (ImGui::Button("Stop")) {
				component->Stop();
			}
		} else if (ImGui::Button("Listen")) {
			component->sound->Play();
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("Heard from the camera of the Viewport panel");

		ImGui::SliderFloat("Volume", &component->volume, 0.0f, 1.0f, "%.2f");
		ImGui::Checkbox("Loop", &component->loop);
		ImGui::Checkbox("Play On Start", &component->playOnStart);
		ImGui::Checkbox("3D", &component->is3D);
		ImGui::SetItemTooltip("Quieter when the camera is further away, and from the side where the entity is");
		if (component->is3D) {
			ImGui::DragFloat(
				"Min Distance", &component->minDistance, 0.1f, 0.0f, 10000.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp
			);
			ImGui::SetItemTooltip("In meters, up to here it is not quieter");
			ImGui::DragFloat(
				"Max Distance", &component->maxDistance, 0.1f, 0.0f, 10000.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp
			);
			ImGui::SetItemTooltip("In meters, from here it cannot be heard");
		}
	});
}

// Returns true when the file should not be used anymore.
bool Editor::DrawFileName(const std::string& filePath, bool isLoaded) {
	const bool isCleared = ImGui::Button("Clear");
	ImGui::SameLine();
	const std::string fileName = PathToUtf8(Utf8ToPath(filePath).filename());
	if (isLoaded) {
		ImGui::TextUnformatted(fileName.c_str());
	} else {
		ImGui::TextDisabled("%s (not found)", fileName.c_str());
	}
	ImGui::SetItemTooltip("%s", filePath.c_str());
	return isCleared;
}

void Editor::DrawAnchorCombo(const char* label, glm::vec2& anchor) {
	static const std::pair<const char*, glm::vec2> anchors[] = {
		{    "Top Left", {0.0f, 0.0f}},
		{         "Top", {0.5f, 0.0f}},
		{   "Top Right", {1.0f, 0.0f}},
		{        "Left", {0.0f, 0.5f}},
		{      "Center", {0.5f, 0.5f}},
		{       "Right", {1.0f, 0.5f}},
		{ "Bottom Left", {0.0f, 1.0f}},
		{      "Bottom", {0.5f, 1.0f}},
		{"Bottom Right", {1.0f, 1.0f}},
	};

	const char* currentName = "Custom";
	for (auto& [name, value] : anchors) {
		if (anchor == value) {
			currentName = name;
		}
	}
	if (ImGui::BeginCombo(label, currentName)) {
		for (auto& [name, value] : anchors) {
			if (ImGui::Selectable(name, anchor == value)) {
				anchor = value;
			}
		}
		ImGui::EndCombo();
	}
}

void Editor::DrawPhysicsMaterial(Component::RigidBody& rigidBody) {
	using CombineMode = physx::PxCombineMode;
	static const std::pair<CombineMode::Enum, const char*> modes[] = {
		{CombineMode::eAVERAGE, "Average"},
		{CombineMode::eMIN, "Min"},
		{CombineMode::eMULTIPLY, "Multiply"},
		{CombineMode::eMAX, "Max"},
	};
	const auto drawCombineMode = [](const char* label, CombineMode::Enum& currentMode) {
		bool changed           = false;
		const char* modeString = "";
		for (auto& [mode, name] : modes) {
			if (mode == currentMode) {
				modeString = name;
			}
		}
		if (ImGui::BeginCombo(label, modeString)) {
			for (auto& [mode, name] : modes) {
				if (ImGui::Selectable(name, mode == currentMode) && mode != currentMode) {
					currentMode = mode;
					changed     = true;
				}
			}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip(
			"How the values of two colliders that touch become one.\n"
			"When they have different settings, the lower one of this list is used."
		);
		return changed;
	};

	const auto flags        = ImGuiSliderFlags_AlwaysClamp;
	float staticFriction    = rigidBody.material->getStaticFriction();
	float dynamicFriction   = rigidBody.material->getDynamicFriction();
	float restitution       = rigidBody.material->getRestitution();
	auto frictionCombine    = rigidBody.material->getFrictionCombineMode();
	auto restitutionCombine = rigidBody.material->getRestitutionCombineMode();

	// it gets its own material when the first value is changed
	ImGui::SeparatorText("Physics Material");
	ImGui::PushItemWidth(-ImGui::CalcTextSize("Restitution Combine").x - ImGui::GetStyle().ItemInnerSpacing.x);
	if (ImGui::DragFloat("Static Friction", &staticFriction, 0.01f, 0.0f, 10.0f, "%.2f", flags)) {
		rigidBody.GetOwnMaterial().setStaticFriction(staticFriction);
	}
	ImGui::SetItemTooltip("Holds it while it does not move");
	if (ImGui::DragFloat("Dynamic Friction", &dynamicFriction, 0.01f, 0.0f, 10.0f, "%.2f", flags)) {
		rigidBody.GetOwnMaterial().setDynamicFriction(dynamicFriction);
	}
	ImGui::SetItemTooltip("Slows it down while it slides");
	if (drawCombineMode("Friction Combine", frictionCombine)) {
		rigidBody.GetOwnMaterial().setFrictionCombineMode(frictionCombine);
	}
	if (ImGui::SliderFloat("Restitution", &restitution, 0.0f, 1.0f, "%.2f", flags)) {
		rigidBody.GetOwnMaterial().setRestitution(restitution);
	}
	ImGui::SetItemTooltip("How much it bounces: 0 is not at all");
	if (drawCombineMode("Restitution Combine", restitutionCombine)) {
		rigidBody.GetOwnMaterial().setRestitutionCombineMode(restitutionCombine);
	}
	ImGui::PopItemWidth();

	ImGui::BeginDisabled(rigidBody.useDefaultMaterial);
	if (ImGui::Button("Reset to Default")) {
		rigidBody.ResetMaterial();
	}
	ImGui::EndDisabled();
}

void Editor::DrawRigidBody(Shared<Entity> entity) {
	DrawComponent<Component::RigidBody>("Rigid Body", entity, [this, &entity](auto& component) {
		using ColliderType = PhysicsSystem::ColliderType;
		static const std::pair<ColliderType, const char*> colliders[] = {
			{ColliderType::Box, "Box"},
			{ColliderType::Sphere, "Sphere"},
			{ColliderType::Capsule, "Capsule"},
			{ColliderType::Plane, "Plane"},
			{ColliderType::ConvexMesh, "Convex Mesh"},
			{ColliderType::TriangleMesh, "Triangle Mesh"},
		};

		bool changed           = false;
		const char* typeString = "";
		for (auto& [type, name] : colliders) {
			if (type == component->colliderType) {
				typeString = name;
			}
		}
		if (ImGui::BeginCombo("Collider", typeString)) {
			for (auto& [type, name] : colliders) {
				// PhysX cannot move these, and has no triggers of the shape of a triangle mesh
				bool onlyStatic = type == ColliderType::Plane || type == ColliderType::TriangleMesh;
				bool noTrigger  = type == ColliderType::TriangleMesh;
				bool possible   = !(onlyStatic && component->isDynamic) && !(noTrigger && component->isTrigger);

				ImGui::BeginDisabled(!possible);
				if (ImGui::Selectable(name, type == component->colliderType) && type != component->colliderType) {
					component->colliderType = type;
					changed                 = true;
				}
				ImGui::EndDisabled();
			}
			ImGui::EndCombo();
		}

		bool isMesh = component->colliderType == ColliderType::TriangleMesh;
		ImGui::BeginDisabled(isMesh || component->colliderType == ColliderType::Plane);
		changed |= ImGui::Checkbox("Dynamic (moved by physics)", &component->isDynamic);
		ImGui::SetItemTooltip("While the entity has a parent, it is moved by that instead");
		ImGui::EndDisabled();
		ImGui::BeginDisabled(isMesh);
		changed |= ImGui::Checkbox("Trigger", &component->isTrigger);
		ImGui::EndDisabled();
		ImGui::BeginDisabled(!component->isDynamic);
		changed |= ImGui::DragFloat("Density", &component->density, 0.01f, 0.0f, 1000.0f);
		ImGui::EndDisabled();

		DrawVec3Control("Offset Position", component->offset.position, 0.0f, 110.0f);
		DrawRotationControl("Offset Rotation", component->offset.rotation, 110.0f);

		ImGui::BeginDisabled(!component->isDynamic);
		glm::bvec3 freeze  = component->freezeRotation;
		bool freezeChanged = false;
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Freeze Rotation");
		ImGui::SetItemTooltip("Collisions do not turn it around these axes");
		static const char* axisNames[] = {"X", "Y", "Z"};
		for (int i = 0; i < 3; i++) {
			ImGui::SameLine();
			freezeChanged |= ImGui::Checkbox(axisNames[i], &freeze[i]);
		}
		if (freezeChanged) {
			component->SetFreezeRotation(freeze);
		}
		ImGui::EndDisabled();

		if (changed) {
			component->CreateActor(*entity);
		}
		if (!component->isTrigger) {
			DrawPhysicsMaterial(*component);
		}
	});
}

template <typename T, typename UIFunction>
void Editor::DrawComponent(const std::string& name, Shared<Entity> entity, UIFunction uiFunction, bool removable) {
	const ImGuiTreeNodeFlags treeNodeFlags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed
										   | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowItemOverlap
										   | ImGuiTreeNodeFlags_FramePadding;
	if (entity->HasComponent<T>()) {
		auto component                = entity->GetComponent<T>();
		ImVec2 contentRegionAvailable = ImGui::GetContentRegionAvail();

		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{4, 4});
		float lineHeight = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.0f;
		ImGui::Separator();
		bool open = ImGui::TreeNodeEx((void*)typeid(T).hash_code(), treeNodeFlags, name.c_str());
		ImGui::PopStyleVar();

		bool removeComponent = false;
		if (removable) {
			ImGui::SameLine(contentRegionAvailable.x - lineHeight * 0.5f);
			if (ImGui::Button("+", ImVec2{lineHeight, lineHeight})) {
				ImGui::OpenPopup("ComponentSettings");
			}

			if (ImGui::BeginPopup("ComponentSettings")) {
				if (ImGui::MenuItem("Remove component")) {
					removeComponent = true;
				}

				ImGui::EndPopup();
			}
		}

		if (open) {
			uiFunction(component);
			ImGui::TreePop();
		}

		if (removeComponent) {
			entity->RemoveComponent<T>();
		}
	}
}

// Only changes the value when it is edited, converting to degrees and back is not exact.
void Editor::DrawRotationControl(const std::string& label, glm::vec3& radians, float columnWidth) {
	const glm::vec3 before = glm::degrees(radians);
	glm::vec3 degrees      = before;
	DrawVec3Control(label, degrees, 0.0f, columnWidth);
	if (degrees != before) {
		radians = glm::radians(degrees);
	}
}

void Editor::DrawVec3Control(const std::string& label, glm::vec3& values, float resetValue, float columnWidth) {
	ImGuiIO& io   = ImGui::GetIO();
	auto boldFont = io.Fonts->Fonts[0];

	// calculating with a parent can leave something like 1e-7 instead of 0
	const auto getFormat = [](float value) { return glm::abs(value) < 0.00005f ? "0" : "%g"; };

	ImGui::PushID(label.c_str());

	ImGui::Columns(2);
	ImGui::SetColumnWidth(0, columnWidth);
	ImGui::Text(label.c_str());
	ImGui::NextColumn();

	ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{0, 0});

	float lineHeight        = GImGui->Font->FontSize + GImGui->Style.FramePadding.y * 2.0f;
	ImVec2 buttonSize       = {lineHeight + 3.0f, lineHeight};
	ImDrawFlags buttonStyle = ImDrawFlags_RoundCornersLeft;
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.8f, 0.1f, 0.15f, 1.0f});
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{0.9f, 0.2f, 0.2f, 1.0f});
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{0.8f, 0.1f, 0.15f, 1.0f});
	ImGui::PushFont(boldFont);
	if (ImGui::Button("X", buttonSize)) {
		values.x = resetValue;
	}
	ImGui::PopFont();
	ImGui::PopStyleColor(3);

	ImGui::SameLine();
	ImGui::DragFloat("##X", &values.x, 0.1f, 0.0f, 0.0f, getFormat(values.x));
	ImGui::PopItemWidth();

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.2f, 0.7f, 0.2f, 1.0f});
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{0.3f, 0.8f, 0.3f, 1.0f});
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{0.2f, 0.7f, 0.2f, 1.0f});
	ImGui::PushFont(boldFont);
	if (ImGui::Button("Y", buttonSize)) {
		values.y = resetValue;
	}
	ImGui::PopFont();
	ImGui::PopStyleColor(3);

	ImGui::SameLine();
	ImGui::DragFloat("##Y", &values.y, 0.1f, 0.0f, 0.0f, getFormat(values.y));
	ImGui::PopItemWidth();

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0.1f, 0.25f, 0.8f, 1.0f});
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4{0.2f, 0.35f, 0.9f, 1.0f});
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4{0.1f, 0.25f, 0.8f, 1.0f});
	ImGui::PushFont(boldFont);
	if (ImGui::Button("Z", buttonSize)) {
		values.z = resetValue;
	}
	ImGui::PopFont();
	ImGui::PopStyleColor(3);

	ImGui::SameLine();
	ImGui::DragFloat("##Z", &values.z, 0.1f, 0.0f, 0.0f, getFormat(values.z));
	ImGui::PopItemWidth();
	ImGui::PopStyleVar();
	ImGui::Columns(1);
	ImGui::PopID();
}

template <typename T>
void Editor::DisplayAddComponentEntry(const std::string& entryName) {
	if (!m_selectedEntity->HasComponent<T>()) {
		if (ImGui::MenuItem(entryName.c_str())) {
			m_selectedEntity->AddComponent<T>();
			ImGui::CloseCurrentPopup();
		}
	}
}

template <typename T>
void Editor::DisplayAddComponentFromFile(const std::string& entryName) {
	if (!m_selectedEntity->HasComponent<T>()) {
		if (ImGui::MenuItem(entryName.c_str())) {
			bool result = false;
			std::string filePath{""};
			result = OpenFileDialog(filePath);
			if (result && filePath != "") {
				m_selectedEntity->AddComponent<T>(ToRelativePath(filePath));
			}
			ImGui::CloseCurrentPopup();
		}
	}
}

void Editor::SetEditorStyle() {
	ImGuiStyle& style = ImGui::GetStyle();

	style.TabBarOverlineSize = 0.0f;
	style.TabBarBorderSize   = 0.0f;
	style.TabRounding        = 5.0f;
	style.WindowRounding     = 5.0f;
	style.FrameRounding      = 5.0f;
	style.GrabRounding       = 3.0f;
	style.DisabledAlpha      = 0.4f;
}

void Editor::SetEditorThemeColors() {
	auto& colors              = ImGui::GetStyle().Colors;
	colors[ImGuiCol_WindowBg] = ImVec4{0.1f, 0.105f, 0.11f, 1.0f};

	// Headers
	colors[ImGuiCol_Header]        = ImVec4{0.2f, 0.205f, 0.21f, 1.0f};
	colors[ImGuiCol_HeaderHovered] = ImVec4(0.9f, 0.3f, 0.0f, 0.8f);
	colors[ImGuiCol_HeaderActive]  = ImVec4{0.9f, 0.3f, 0.0f, 1.0f};

	// Buttons
	colors[ImGuiCol_Button]        = ImVec4{0.2f, 0.205f, 0.21f, 1.0f};
	colors[ImGuiCol_ButtonHovered] = ImVec4{0.3f, 0.305f, 0.31f, 1.0f};
	colors[ImGuiCol_ButtonActive]  = ImVec4{0.15f, 0.1505f, 0.151f, 1.0f};

	// Frame BG
	colors[ImGuiCol_FrameBg]        = ImVec4{0.2f, 0.205f, 0.21f, 1.0f};
	colors[ImGuiCol_FrameBgHovered] = ImVec4{0.3f, 0.305f, 0.31f, 1.0f};
	colors[ImGuiCol_FrameBgActive]  = ImVec4{0.15f, 0.1505f, 0.151f, 1.0f};

	// Tabs
	colors[ImGuiCol_Tab]               = ImVec4{0.15f, 0.1505f, 0.151f, 1.0f};
	colors[ImGuiCol_TabHovered]        = ImVec4{0.38f, 0.3805f, 0.381f, 1.0f};
	colors[ImGuiCol_TabSelected]       = ImVec4{1.0f, 0.3529f, 0.0f, 1.0f};
	colors[ImGuiCol_TabDimmed]         = ImVec4{0.15f, 0.1505f, 0.151f, 1.0f};
	colors[ImGuiCol_TabDimmedSelected] = ImVec4{0.2f, 0.205f, 0.21f, 1.0f};

	// Title
	colors[ImGuiCol_TitleBg]          = ImVec4{0.15f, 0.1505f, 0.151f, 1.0f};
	colors[ImGuiCol_TitleBgActive]    = ImVec4{0.15f, 0.1505f, 0.151f, 1.0f};
	colors[ImGuiCol_TitleBgCollapsed] = ImVec4{0.15f, 0.1505f, 0.151f, 1.0f};

	// Docking
	colors[ImGuiCol_DockingPreview] = ImVec4(0.9f, 0.3f, 0.0f, 0.8f);
	colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
}
}  // namespace Rava