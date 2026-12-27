#pragma once

#include "Rava/Core/Window.h"
#include "Rava/Core/EngineLayer.h"
#include "Rava/Vulkan/Context.h"
#include "Rava/Vulkan/Renderer.h"
#include "Rava/Scene/Scene.h"
#include "Rava/Core/Timestep.h"
#include "Rava/Physics/PhysicsSystem.h"
#include "Rava/UI/UISystem.h"

namespace Rava {
class Camera;
class Engine {
   public:
	static Engine* s_Instance;
	glm::vec4 clearColor = glm::vec4(0.1f, 0.1f, 0.1f, 0.0f);
	u16 frameLimit       = 144;
	Vulkan::OverlaySetting overlay;
	Vulkan::CanvasView canvasView;  // only with a layer, set it in every frame
	bool showUI = true;             // on top of the scene, a hidden UI cannot be clicked

   public:
	Engine();
	~Engine();

	NO_COPY(Engine)

	void Run();

	void LoadScene(Unique<Scene> scene);
	void AttachLayer(Unique<EngineLayer> layer);
	void Play();
	void Stop();  // also resets the scene to what it was before Play
	const std::string& GetPlayText() const { return m_playText; }  // the scene before Play, as text

	bool IsPlaying() const { return m_isPlaying; }
	float GetGamma() const { return m_gamma; }
	void SetGamma(float gamma) { m_gamma = gamma; }
	float GetExposure() const { return m_exposure; }
	void SetExposure(float exposure) { m_exposure = exposure; }
	float GetAspectRatio() const { return m_renderer.GetAspectRatio(); }
	void SetViewportSize(u32 width, u32 height) { m_renderer.SetViewportSize(width, height); }
	void SetCanvasImageSize(u32 width, u32 height) { m_renderer.SetCanvasImageSize(width, height); }
	// where the scene is in the window, only with a layer
	void SetViewportMouse(const glm::vec2& viewportPosition, bool isMouseOver) {
		m_viewportPosition    = viewportPosition;
		m_isMouseOverViewport = isMouseOver;
	}
	const UISystem& GetUISystem() const { return m_uiSystem; }
	const Window& GetWindow() const { return m_ravaWindow; }
	GLFWwindow* GetGLFWWindow() { return m_ravaWindow.GetGLFWwindow(); }
	u32 GetCurrentFrameIndex() { return m_renderer.GetFrameIndex(); }
	PhysicsSystem& GetPhysicsSystem() { return m_physicsSystem; }
	Scene* GetCurrentScene() { return m_currentScene.get(); }
	void SetMainCamera(const Camera& camera) { m_mainCamera = camera; }
	physx::PxScene* GetCurrentPxScene() { return m_currentScene->GetPxScene(); }

   private:
	Log m_logger;
	std::string m_title = "Rava Engine";
	Window m_ravaWindow{m_title};
	Unique<Vulkan::Context> m_context;  // destroyed after everything below that uses it
	Vulkan::Renderer m_renderer{&m_ravaWindow};
	PhysicsSystem m_physicsSystem;
	UISystem m_uiSystem;
	Unique<Scene> m_currentScene = nullptr;
	Unique<EngineLayer> m_layer  = nullptr;
	bool m_isPlaying             = true;
	std::string m_playText;

	glm::vec2 m_viewportPosition{0.0f};
	bool m_isMouseOverViewport = false;

	float m_gamma    = 2.0f;
	float m_exposure = 1.0f;

	Timestep m_timestep{0ms};
	std::chrono::steady_clock::time_point m_timeLastFrame;
	std::chrono::steady_clock::time_point m_fpsLastUpdateTime;
	float m_targetFrameTime = 0.1f;
	u32 m_frameCount        = 0;

	static constexpr float PHYSICS_TIMESTEP = 1.0f / 60.0f;
	static constexpr u32 MAX_PHYSICS_STEPS  = 5;  // per frame
	float m_accumulator                     = 0.0f;

	Camera m_mainCamera{};

   private:
	void UpdateTitleFPS(std::chrono::steady_clock::time_point newTime);
	void UpdateUI();
	void UpdatePhysics();
	void UpdateSceneAndEntities();
	void UpdateSceneCamera();
	void UpdateRigidBodyTransform();
};
}  // namespace Rava
