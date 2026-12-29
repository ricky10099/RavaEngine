workspace "RavaEngine"
	architecture "x64"
	startproject "Editor"
	toolset "v145"

	configurations{
		"Debug",
		"Release",
	}

outputdir = "%{cfg.buildcfg}"

IncludeDir = {}
IncludeDir["Vulkan"]	= "Externals/Vulkan/include"
IncludeDir["GLFW"]		= "Externals/GLFW/include"
IncludeDir["spdlog"]	= "Externals/spdlog/include"
IncludeDir["PhysX"]		= "Externals/PhysX/include"
IncludeDir["glm"]		= "Externals/glm"
IncludeDir["ImGui"]		= "Externals/ImGui"
IncludeDir["ImGuizmo"]		= "Externals/ImGuizmo"

LibDir = {}
LibDir["Vulkan"]	= "Externals/Vulkan/lib"
LibDir["PhysX"]		= "Externals/PhysX/lib"

-- settings shared by Engine, Editor and Game
function RavaProject(name, projectKind)
	project(name)
	location(name)
	kind(projectKind)
	language "C++"
	cppdialect "C++latest"
	staticruntime "off"

	debugdir "$(SolutionDir)"

	-- every project compiles its own copy of the precompiled header
	pchheader "ravapch.h"
	pchsource "Engine/src/ravapch.cpp"

	targetdir ("bin/" ..outputdir.. "/%{prj.name}")
	objdir ("bin-int/" ..outputdir.. "/%{prj.name}")

	files {
		"%{prj.name}/src/**.hpp",
		"%{prj.name}/src/**.cpp",
		"%{prj.name}/src/**.h",
		"%{prj.name}/src/**.c",
		"%{prj.name}/**.rc",
		"Engine/src/ravapch.cpp",
	}

	defines {
		"_CRT_SECURE_NO_WARNINGS",
	}

	includedirs {
		"%{prj.name}/src",
		"Engine/src",
		"%{IncludeDir.Vulkan}",
		"Externals",
		"%{IncludeDir.GLFW}",
		"%{IncludeDir.spdlog}",
		"%{IncludeDir.PhysX}",
		"%{IncludeDir.glm}",
	}

	buildoptions {
		"/utf-8",
	}

	filter "system:windows"
		systemversion "latest"

		defines {
			"GLFW_INCLUDE_NONE",
		}

	filter "configurations:Debug"
		defines "RAVA_DEBUG"
		runtime "Debug"
		symbols "on"

	filter "configurations:Release"
		defines {"RAVA_RELEASE", "NDEBUG"}
		runtime "Release"
		optimize "on"

	filter {}
end

-- an exe that uses the engine
function RavaApp(name)
	RavaProject(name, "ConsoleApp")

	libdirs {
		"%{LibDir.Vulkan}",
		"%{LibDir.PhysX}/%{cfg.buildcfg}",
	}

	links {
		"Engine",
		"vulkan-1.lib",
		"GLFW",
		"PhysX_64.lib",
		"PhysXCommon_64.lib",
		"PhysXCooking_64.lib",
		"PhysXFoundation_64.lib",
		"PhysXPvdSDK_static_64.lib",
		"PhysXExtensions_static_64.lib",
	}

	postbuildcommands {
		"{COPY} ../%{LibDir.PhysX}/%{cfg.buildcfg}/*.dll \"../bin/" ..outputdir.. "/%{prj.name}/\"",
	}
end

RavaProject("Engine", "StaticLib")
	files {
		"Engine/Shaders/**.glsl",
	}

	-- compile a shader when it is changed
	filter "files:**.glsl"
		buildmessage "%{file.name}"
		buildcommands {
			'call "$(SolutionDir)CompileShaders.bat" "%{file.abspath}"',
			"if errorlevel 1 exit 1",
		}
		buildinputs {
			"Engine/src/Rava/Vulkan/GPUSharedDefines.h",
			"CompileShaders.bat",
		}
		buildoutputs {
			"Assets/Shaders/%{file.basename}.spv",
		}
	filter {}

-- the game without editor
RavaApp("Game")

-- the editor, with the scenes of the game
RavaApp("Editor")
	-- no console, the messages are in the Log panel
	kind "WindowedApp"
	entrypoint "mainCRTStartup"

	files {
		"Game/src/**.cpp",
		"Game/src/**.h",
	}

	removefiles {
		"Game/src/main.cpp",
	}

	includedirs {
		"Game/src",
		"%{IncludeDir.ImGui}",
		"%{IncludeDir.ImGuizmo}",
	}

	links {
		"ImGui",
		"ImGuizmo",
	}

group "Externals"
		include "Externals/ImGui.lua"
		include "Externals/ImGuizmo.lua"
		include "Externals/GLFW.lua"
