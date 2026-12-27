#include "ravapch.h"

#include "Rava/Core/Engine.h"
#include "Rava/Core/Input.h"
#include "Rava/Resources/Texture.h"
#include "Rava/Scene/Camera.h"
#include "Rava/Scene/Entity.h"
#include "Rava/Scene/Components.h"
#include "Rava/Scene/SceneSerializer.h"
#include "Rava/Scene/TypeRegistry.h"

namespace Rava {
Engine* Engine::s_Instance = nullptr;

Engine::Engine() {
	if (s_Instance == nullptr) {
		s_Instance = this;
	} else {
		ENGINE_CRITICAL("Engine already running!");
	}

	m_context = std::make_unique<Vulkan::Context>(&m_ravaWindow);
	m_renderer.Init();
}

Engine::~Engine() {}

void Engine::Run() {
	if (m_currentScene == nullptr) {
		LoadScene(std::make_unique<Scene>("Scene"));
	}

	m_timeLastFrame = std::chrono::high_resolution_clock::now();
	while (!m_ravaWindow.ShouldClose()) {
		if (frameLimit != 0) {
			m_targetFrameTime = 1.0f / frameLimit;
		}
		auto newTime    = std::chrono::high_resolution_clock::now();
		m_timestep      = newTime - m_timeLastFrame;
		m_timeLastFrame = newTime;

		if (m_isPlaying) {
			UpdateUI();  // first, because a click can load another scene and the game should not get the same click
			UpdatePhysics();
			UpdateSceneCamera();
			UpdateSceneAndEntities();
		}
		if (m_layer) {
			m_layer->Update();
		}

		m_renderer.BeginFrame();
		if (m_layer) {
			canvasView = {};
			m_layer->Organize(m_currentScene.get());
		}
		UpdateRigidBodyTransform();
		m_renderer.UpdateAnimations(m_currentScene->GetRegistry());
		m_renderer.RenderpassEntities(m_currentScene->GetRegistry(), m_mainCamera);
		m_renderer.RenderEntities(m_currentScene.get());
		m_renderer.RenderEnv(m_currentScene->GetRegistry());
		m_renderer.RenderOverlay(m_currentScene->GetRegistry(), overlay);
		if (showUI) {
			m_renderer.RenderUI(m_currentScene->GetRegistry());
		}

		m_renderer.RenderpassGUI(canvasView);
		m_renderer.EndScene();

		m_frameCount++;
		UpdateTitleFPS(newTime);
		glfwPollEvents();
	}
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
}

void Engine::LoadScene(Unique<Scene> scene) {
	if (!scene) {
		return;  // it failed to load, keep the current one
	}
	if (m_currentScene) {
		vkDeviceWaitIdle(VKContext->GetLogicalDevice());
		m_physicsSystem.DisconnectPVD();
		m_currentScene->ClearScene();
		m_currentScene.reset();
	}
	m_currentScene = std::move(scene);
	m_accumulator  = 0.0f;
	ENGINE_INFO("Initializing {0}", m_currentScene->GetName());
	m_currentScene->CreatePhysXScene();
	m_currentScene->Init();
	// Init can create more entities
	for (size_t i = 0; i < m_currentScene->m_entities.size(); ++i) {
		Shared<Entity> entity = m_currentScene->m_entities[i];
		entity->Init();
	}
	if (m_layer) {
		m_layer->SceneLoaded();
	}
}

void Engine::AttachLayer(Unique<EngineLayer> layer) {
	m_layer = std::move(layer);
	m_renderer.AttachLayer(m_layer.get());

	// the layer decides when to play
	m_isPlaying = false;
	m_physicsSystem.Pause();
}

void Engine::Play() {
	// Load the scene from its text, so that Init sees what was changed in the editor.
	// A scene class that is not registered builds the scene in code, so it is only built again by Stop.
	m_playText.clear();
	if (!TypeRegistry::GetSceneType(*m_currentScene).empty()) {
		m_playText = SceneSerializer::ToText(*m_currentScene);
		LoadScene(SceneSerializer::FromText(m_playText, m_currentScene->GetFilePath()));
	}

	m_isPlaying = true;
	m_physicsSystem.Unpause();
}

void Engine::Stop() {
	m_isPlaying = false;
	m_uiSystem.Stop();
	m_physicsSystem.Pause();
	m_physicsSystem.DisconnectPVD();
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());

	if (!m_playText.empty()) {
		LoadScene(SceneSerializer::FromText(m_playText, m_currentScene->GetFilePath()));
		return;
	}

	// build the scene again from the beginning
	m_currentScene->ClearScene();
	auto scene = std::move(m_currentScene);
	LoadScene(std::move(scene));
}

void Engine::UpdateTitleFPS(std::chrono::steady_clock::time_point newTime) {
	float elapsedTime = std::chrono::duration<float>(newTime - m_fpsLastUpdateTime).count();
	if (elapsedTime >= 1.0f) {
		int fps = static_cast<int>(m_frameCount / elapsedTime);

		// Update window title with FPS
		std::string windowTitle = m_title + " - FPS: " + std::to_string(fps);
		glfwSetWindowTitle(GetGLFWWindow(), windowTitle.c_str());

		// Reset counters
		m_frameCount        = 0;
		m_fpsLastUpdateTime = newTime;
	}
}

void Engine::UpdateUI() {
	bool isMouseOver = m_isMouseOverViewport;
	if (!m_layer) {
		isMouseOver = glfwGetWindowAttrib(GetGLFWWindow(), GLFW_HOVERED) == GLFW_TRUE;
	}
	// the mouse has no place on the screen while the cursor is hidden and locked, such as for looking around
	isMouseOver &= glfwGetInputMode(GetGLFWWindow(), GLFW_CURSOR) != GLFW_CURSOR_DISABLED;
	isMouseOver &= showUI;

	const VkExtent2D extent = m_renderer.GetSceneExtent();
	m_uiSystem.Update(
		m_currentScene->GetRegistry(),
		{extent.width, extent.height},
		Input::GetMousePosition() - m_viewportPosition,
		isMouseOver
	);
}

void Engine::UpdatePhysics() {
	UpdateRigidBodyTransform();  // moves made since the last frame, such as in input callbacks

	// After a long frame, drop the time that cannot be caught up instead of slowing down the next frames as well.
	m_accumulator = glm::min(m_accumulator + m_timestep, MAX_PHYSICS_STEPS * PHYSICS_TIMESTEP);

	while (m_accumulator >= PHYSICS_TIMESTEP) {
		m_physicsSystem.Update(m_currentScene.get(), PHYSICS_TIMESTEP);
		m_accumulator -= PHYSICS_TIMESTEP;
	}
}

void Engine::UpdateSceneAndEntities() {
	m_currentScene->Update();
	for (auto& entity : m_currentScene->GetAllEntities()) {
		entity->Update();
	}
}

void Engine::UpdateSceneCamera() {
	bool hasMainCamera = false;

	for (auto [entity, cam, transform] : m_currentScene->GetRegistry().view<Component::Camera, Component::Transform>().each()) {
		cam.view.MoveCamera(transform.position + cam.offset.position, transform.rotation + cam.offset.rotation);
		if (!cam.fixedAspect) {
			cam.view.SetAspectRatio(m_renderer.GetAspectRatio());
		}
		cam.view.RecalculateProjection();
		if (cam.mainCamera) {
			m_mainCamera  = cam.view;
			hasMainCamera = true;
		}
	}

	if (!hasMainCamera) {
		m_mainCamera = {};
		m_mainCamera.SetAspectRatio(m_renderer.GetAspectRatio());
		m_mainCamera.RecalculateProjection();
	}
}

void Engine::UpdateRigidBodyTransform() {
	for (auto [entity, rigidBody, transform] :
		 m_currentScene->GetRegistry().view<Component::RigidBody, Component::Transform>().each()) {
		// Only move the actor when the Transform was changed by something other than physics.
		physx::PxTransform pose(rigidBody.GetPose(transform));
		if (pose == rigidBody.syncedPose) {
			continue;
		}
		rigidBody.actor->setGlobalPose(pose);
		rigidBody.syncedPose = pose;
	}
}
}  // namespace Rava
