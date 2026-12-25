#pragma once

#include "Rava/Scene/Scene.h"

// The first scene of the game, used by both Game and Editor.
Unique<Rava::Scene> CreateStartScene();

// Every scene and entity class that is used in a scene file has to be registered here.
void RegisterTypes();
