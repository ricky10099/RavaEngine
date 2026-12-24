#include "ravapch.h"

#include "Rava/Core/RavaEngine.h"
#include "Editor.h"
#include "Scenes/StartScene.h"

int main() {
	Rava::Engine engine{};
	engine.AttachLayer(std::make_unique<Rava::Editor>(engine));
	engine.LoadScene(CreateStartScene());

	try {
		engine.Run();
	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
