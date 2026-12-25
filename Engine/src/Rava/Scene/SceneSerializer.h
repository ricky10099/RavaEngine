#pragma once

#include "Rava/Scene/Scene.h"

namespace Rava {
// Saves scenes to files and loads them. Only SceneSerializer.cpp knows the file format, which is JSON.
class SceneSerializer {
   public:
	static bool Save(Scene& scene, const std::string& filePath);
	static bool SaveText(const std::string& text, const std::string& filePath);

	// The errors are in the log. These return nullptr when the scene could not be loaded.
	static Unique<Scene> Load(const std::string& filePath);
	static Unique<Scene> FromText(const std::string& text, const std::string& filePath);

	static std::string ToText(Scene& scene);
};
}  // namespace Rava
