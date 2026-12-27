#include "ravapch.h"

#include <glm/gtx/euler_angles.hpp>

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

	m_frameTimer =
		CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);

	m_context = std::make_unique<Vulkan::Context>(&m_ravaWindow);
	m_renderer.Init();
}

Engine::~Engine() {
	if (m_frameTimer) {
		CloseHandle(m_frameTimer);
	}
}

void Engine::Run() {
	if (m_currentScene == nullptr) {
		LoadScene(std::make_unique<Scene>("Scene"));
	}

	m_timeLastFrame = std::chrono::high_resolution_clock::now();
	while (!m_ravaWindow.ShouldClose()) {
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
		m_renderer.UpdateAnimations(m_currentScene->GetRegistry());
		UpdateRigidBodyTransform();  // after the bones, because a collider can follow one
		m_audioSystem.Update(m_currentScene->GetRegistry(), m_mainCamera, m_isPlaying);
		m_renderer.RenderpassEntities(m_currentScene->GetRegistry(), m_mainCamera);
		m_renderer.RenderEntities(m_currentScene.get());
		m_renderer.RenderEnv(m_currentScene->GetRegistry());
		m_renderer.RenderOverlay(m_currentScene->GetRegistry(), overlay);
		m_renderer.RenderUI(m_currentScene->GetRegistry(), m_mainCamera, showUI);

		m_renderer.RenderpassGUI(canvasView);
		m_renderer.EndScene();

		m_frameCount++;
		UpdateTitleFPS(newTime);
		WaitForNextFrame();
		glfwPollEvents();
	}
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
}

void Engine::WaitForNextFrame() const {
	if (frameLimit == 0) {
		return;
	}
	using Clock          = std::chrono::steady_clock;
	const auto nextFrame = m_timeLastFrame + std::chrono::nanoseconds(1s) / frameLimit;

	// The timer can be a bit late, so do not sleep for the last part. A normal sleep can be 15 ms late.
	const auto sleepTime = std::chrono::duration_cast<std::chrono::nanoseconds>(nextFrame - Clock::now() - 1ms);
	if (m_frameTimer && sleepTime > 0ns) {
		LARGE_INTEGER time;
		time.QuadPart = -sleepTime.count() / 100;  // in units of 100 ns, negative from now on
		if (SetWaitableTimer(m_frameTimer, &time, 0, nullptr, nullptr, FALSE)) {
			WaitForSingleObject(m_frameTimer, INFINITE);
		}
	}
	while (Clock::now() < nextFrame) {
		std::this_thread::yield();
	}
}

void Engine::LoadScene(Unique<Scene> scene) {
	if (!scene) {
		return;  // it failed to load, keep the current one
	}
	if (m_currentScene && m_currentScene->m_isUpdating) {
		m_nextScene = std::move(scene);
	} else {
		ChangeScene(std::move(scene));
	}
}

void Engine::ChangeScene(Unique<Scene> scene) {
	if (m_currentScene) {
		vkDeviceWaitIdle(VKContext->GetLogicalDevice());
		m_physicsSystem.DisconnectPVD();
		m_currentScene->ClearScene();
		if (m_isPlaying && m_isPlaySceneInCode && !m_playScene) {
			m_playScene = std::move(m_currentScene);
		}
		m_currentScene.reset();
	}
	m_currentScene = std::move(scene);
	m_accumulator  = 0.0f;
	if (m_isPlaying) {
		m_audioSystem.FreeFinishedSE();  // the BGM can go on in the next scene
	} else {
		m_audioSystem.Reset();
	}
	ENGINE_INFO("Initializing {0}", m_currentScene->GetName());
	m_currentScene->CreatePhysXScene();
	RunSceneCode([this] { m_currentScene->Init(); });
	if (m_layer) {
		m_layer->SceneLoaded();
	}
}

// Everything of the game that can create or destroy entities or load a scene has to run in here.
// The entities and the scene are still in use while it runs, so they are removed after it.
void Engine::RunSceneCode(const std::function<void()>& code) {
	m_currentScene->m_isUpdating = true;
	code();
	m_currentScene->InitNewEntities();
	m_currentScene->m_isUpdating = false;

	m_currentScene->RemoveDestroyedEntities();
	if (m_nextScene) {
		ChangeScene(std::move(m_nextScene));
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
	m_playText          = SceneSerializer::ToText(*m_currentScene);
	m_playFilePath      = m_currentScene->GetFilePath();
	m_isPlaySceneInCode = TypeRegistry::GetSceneType(*m_currentScene).empty();
	if (!m_isPlaySceneInCode) {
		LoadScene(SceneSerializer::FromText(m_playText, m_playFilePath));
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

	if (!m_isPlaySceneInCode) {
		LoadScene(SceneSerializer::FromText(m_playText, m_playFilePath));
	} else if (m_playScene) {
		LoadScene(std::move(m_playScene));
	} else {
		// build the scene again from the beginning
		m_currentScene->ClearScene();
		auto scene = std::move(m_currentScene);
		LoadScene(std::move(scene));
	}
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
	RunSceneCode([&] {
		m_uiSystem.Update(
			m_currentScene->GetRegistry(),
			{extent.width, extent.height},
			Input::GetMousePosition() - m_viewportPosition,
			isMouseOver
		);
	});
}

void Engine::UpdatePhysics() {
	// After a long frame, drop the time that cannot be caught up instead of slowing down the next frames as well.
	m_accumulator = glm::min(m_accumulator + m_timestep, MAX_PHYSICS_STEPS * PHYSICS_TIMESTEP);

	while (m_accumulator >= PHYSICS_TIMESTEP) {
		m_accumulator -= PHYSICS_TIMESTEP;
		UpdateRigidBodyTransform();  // moves made since the last step, such as by the game or in its events
		RunSceneCode([this] { m_physicsSystem.Update(m_currentScene.get(), PHYSICS_TIMESTEP); });
	}
}

void Engine::UpdateSceneAndEntities() {
	RunSceneCode([this] {
		m_currentScene->Update();
		m_currentScene->UpdateEntities();
	});
}

void Engine::UpdateSceneCamera() {
	bool hasMainCamera   = false;
	const auto& registry = m_currentScene->GetRegistry();

	for (auto [entity, cam, transform] : m_currentScene->GetRegistry().view<Component::Camera, Component::Transform>().each()) {
		glm::vec3 position = transform.position + cam.offset.position;
		glm::vec3 rotation = transform.rotation + cam.offset.rotation;
		if (registry.all_of<Component::Parent>(entity)) {
			const auto world = Component::Transform::FromMatrix(
				Component::GetWorldMatrix(registry, entity) * cam.offset.GetTransform()
			);
			position = world.position;
			// the camera turns around the axes in this order
			glm::extractEulerAngleYXZ(glm::mat4_cast(world.GetQuaternion()), rotation.y, rotation.x, rotation.z);
		}
		cam.view.MoveCamera(position, rotation);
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
	const auto& registry = m_currentScene->GetRegistry();
	for (auto [entity, rigidBody] : m_currentScene->GetRegistry().view<Component::RigidBody>().each()) {
		rigidBody.SetMovedByParent(registry.all_of<Component::Parent>(entity));

		// Only move the actor when the Transform was changed by something other than physics.
		physx::PxTransform pose(rigidBody.GetPose(registry, entity));
		if (pose == rigidBody.syncedPose) {
			continue;
		}
		rigidBody.actor->setGlobalPose(pose);
		rigidBody.syncedPose = pose;
	}
}
}  // namespace Rava
