#include "ravapch.h"

#include "Rava/Core/Engine.h"
#include "Scenes/StartScene.h"

int main() {
	Rava::Engine engine{};
	engine.LoadScene(CreateStartScene());

	try {
		engine.Run();
	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
