workspace "RavaEngine"
	architecture "x64"
	startproject "RavaEngineCore"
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

project "RavaEngineCore"
	location "RavaEngineCore"
	kind "ConsoleApp"
	language "C++"
	cppdialect "C++latest"
	staticruntime "off"

	debugdir "$(SolutionDir)"

	pchheader "ravapch.h"
	pchsource "%{prj.name}/src/ravapch.cpp"

	targetdir ("bin/" ..outputdir.. "/%{prj.name}")
	objdir ("bin-int/" ..outputdir.. "/%{prj.name}")

	files {
		"%{prj.name}/src/**.hpp",
		"%{prj.name}/src/**.cpp",
		"%{prj.name}/src/**.h",
		"%{prj.name}/src/**.c",
		"%{prj.name}/**.rc",
	}
	
	defines {
		"_CRT_SECURE_NO_WARNINGS",
	}

	includedirs {
		"%{prj.name}/src",
		"%{IncludeDir.Vulkan}",
		"Externals",
		"%{IncludeDir.GLFW}",
		"%{IncludeDir.spdlog}",
		"%{IncludeDir.PhysX}",
		"%{IncludeDir.glm}",
		"%{IncludeDir.ImGui}",
		"%{IncludeDir.ImGuizmo}",
	}
	
	libdirs {
		"%{LibDir.Vulkan}",
		"%{LibDir.PhysX}/%{cfg.buildcfg}",
	}

	links {
		"vulkan-1.lib",
		"GLFW",
		"ImGui",
		"ImGuizmo",
		"PhysX_64.lib",
		"PhysXCommon_64.lib",
		"PhysXCooking_64.lib",
		"PhysXFoundation_64.lib",
		"PhysXPvdSDK_static_64.lib",
		"PhysXExtensions_static_64.lib",
	}

	postbuildcommands {
		"call $(SolutionDir)CompileShaders.bat",
		"{COPY} ../%{LibDir.PhysX}/%{cfg.buildcfg}/*.dll \"../bin/" ..outputdir.. "/%{prj.name}/\"",
	}

	buildoptions {
		"/utf-8",
	}

	filter"system:windows"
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

group "Externals"
		include "Externals/ImGui.lua"
		include "Externals/ImGuizmo.lua"
		include "Externals/GLFW.lua"