#include "ravapch.h"

#include "Framework/RavaEngine.h"
#include "Framework/Log.h"
#include "Framework/Editor.h"
#include "GameScenes/ExampleScene/ExampleScene.h"
#include "GameScenes/GameScene/GameScene.h"

int main() {
	Rava::Engine engine{};
	engine.AttachLayer(std::make_unique<Rava::Editor>(engine));
	engine.LoadScene(std::make_unique<GameScene>());

	try {
		engine.Run();
	} catch (const std::exception& e) {
		std::cerr << e.what() << '\n';
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}