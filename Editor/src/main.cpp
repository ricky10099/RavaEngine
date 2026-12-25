#include "ravapch.h"

#include "Rava/Core/Engine.h"
#include "Rava/Core/FileUtils.h"
#include "Editor.h"
#include "Scenes/StartScene.h"

int main() {
	FindAssetsDirectory();
	RegisterTypes();

	try {
		Rava::Engine engine{};
		engine.AttachLayer(std::make_unique<Rava::Editor>(engine));
		engine.LoadScene(CreateStartScene());
		engine.Run();
	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
