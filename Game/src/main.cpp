#include "ravapch.h"

#include "Rava/Core/Engine.h"
#include "Rava/Core/FileUtils.h"
#include "Scenes/StartScene.h"

int main() {
	FindAssetsDirectory();
	RegisterTypes();

	try {
		Rava::Engine engine{};
		engine.LoadScene(CreateStartScene());
		engine.Run();
	} catch (const std::exception& e) {
		Rava::Log::GetEngineLogger()->critical("The game stopped: {0}", e.what());
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
