#include "ravapch.h"

#include "Framework/RavaEngine.h"
#include "Framework/Resources/Texture.h"
#include "Framework/Camera.h"
#include "Framework/Entity.h"
#include "Framework/Components.h"

namespace Rava {
Engine* Engine::s_Instance = nullptr;
std::unique_ptr<Vulkan::Context> Engine::m_context;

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
			UpdatePhysics();
			UpdateSceneCamera();
			UpdateSceneAndEntities();
		}
		if (m_layer) {
			m_layer->Update();
		}

		m_renderer.BeginFrame();
		if (m_layer) {
			m_layer->Organize(m_currentScene.get());
		}
		UpdateRigidBodyTransform();
		m_renderer.UpdateAnimations(m_currentScene->GetRegistry());
		m_renderer.RenderpassEntities(m_currentScene->GetRegistry(), m_mainCamera);
		m_renderer.RenderEntities(m_currentScene.get());
		m_renderer.RenderEnv(m_currentScene->GetRegistry());

		m_renderer.RenderpassGUI();
		m_renderer.EndScene();

		m_frameCount++;
		UpdateTitleFPS(newTime);
		glfwPollEvents();
	}
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());
}

void Engine::LoadScene(Unique<Scene> scene) {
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
	for (auto& entity : m_currentScene->m_entities) {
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
	m_isPlaying = true;
	m_physicsSystem.Unpause();
}

void Engine::Stop() {
	m_isPlaying = false;
	m_physicsSystem.Pause();
	m_physicsSystem.DisconnectPVD();
	vkDeviceWaitIdle(VKContext->GetLogicalDevice());

	// load the scene again from the beginning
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
