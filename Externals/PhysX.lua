-- Builds PhysX from its source, with the same toolset and runtime as the engine.
-- The settings follow Externals/PhysX/physx/source/compiler/cmake, the CMake files of PhysX.
-- The submodule stays as it is: projects are made in PhysXProjects, and everything that is built goes to bin and bin-int.

local source = "PhysX/physx/source/"

-- folders inside "source", all of their .cpp files are compiled
local function SourceFolders(folders)
    for _, folder in ipairs(folders) do
        files {
            source .. folder .. "/*.h",
            source .. folder .. "/*.cpp",
        }
    end
end

local function IncludeFolders(folders)
    for _, folder in ipairs(folders) do
        includedirs { source .. folder }
    end
end

-- the collision code, most projects use its headers
local geomutilsFolders = {
    "geomutils/include",
    "geomutils/src",
    "geomutils/src/ccd",
    "geomutils/src/common",
    "geomutils/src/contact",
    "geomutils/src/convex",
    "geomutils/src/cooking",
    "geomutils/src/distance",
    "geomutils/src/gjk",
    "geomutils/src/hf",
    "geomutils/src/intersection",
    "geomutils/src/mesh",
    "geomutils/src/pcm",
    "geomutils/src/sweep",
}

local function PhysXProject(name, projectKind)
    project(name)
    kind(projectKind)
    language "C++"
    cppdialect "C++17"
    staticruntime "off"
    location "PhysXProjects"

    -- the names that PhysX gives them
    targetname(name .. (projectKind == "StaticLib" and "_static_64" or "_64"))
    targetdir("../bin/" ..outputdir.. "/PhysX")
    objdir("../bin-int/" ..outputdir.. "/%{prj.name}")

    characterset "MBCS"
    warnings "Off"
    rtti "Off"
    floatingpoint "Fast"
    flags { "MultiProcessorCompile", "NoBufferSecurityCheck" }

    defines {
        "WIN32",
        "WIN64",
        "_CRT_SECURE_NO_DEPRECATE",
        "_CRT_NONSTDC_NO_DEPRECATE",
        "_WINSOCK_DEPRECATED_NO_WARNINGS",
        "PX_PUBLIC_RELEASE=0",
    }

    includedirs { "PhysX/physx/include" }
    IncludeFolders { "common/include", "common/src", "common/src/windows" }

    filter "system:windows"
        systemversion "latest"

    filter "configurations:Debug"
        runtime "Debug"
        symbols "on"
        -- PVD is the PhysX Visual Debugger
        defines { "_DEBUG", "PX_DEBUG=1", "PX_CHECKED=1", "PX_NVTX=0", "PX_SUPPORT_PVD=1", "PX_SUPPORT_OMNI_PVD=1" }

    filter "configurations:Release"
        runtime "Release"
        optimize "Speed"
        defines { "NDEBUG", "PX_NVTX=0", "PX_SUPPORT_PVD=0", "PX_SUPPORT_OMNI_PVD=0" }

    filter {}
end

-- memory, threads and math, used by all the others
PhysXProject("PhysXFoundation", "SharedLib")
    defines { "PX_PHYSX_FOUNDATION_EXPORTS" }
    SourceFolders { "foundation", "foundation/windows" }
    files { source .. "compiler/windows/resource/PhysXFoundation.rc" }

-- collision detection
PhysXProject("PhysXCommon", "SharedLib")
    defines { "PX_PHYSX_COMMON_EXPORTS" }
    SourceFolders { "common/src", "common/src/windows" }
    SourceFolders(geomutilsFolders)
    files { source .. "compiler/windows/resource/PhysXCommon.rc" }
    IncludeFolders(geomutilsFolders)
    IncludeFolders { "physxgpu/include" }
    links { "PhysXFoundation" }

-- The simulation. PhysX's own build makes static libraries of LowLevel, LowLevelAABB, LowLevelDynamics, PhysXTask,
-- SceneQuery and SimulationController first, and puts them into this DLL. Here they are compiled directly into it.
PhysXProject("PhysX", "SharedLib")
    defines {
        "PX_PHYSX_FOUNDATION_EXPORTS",
        "PX_PHYSX_CORE_EXPORTS",
        "PX_PHYSX_GPU_SHARED_LIB_NAME=PhysXGpu_64.dll",
    }
    SourceFolders {
        "immediatemode/src",
        "physx/src",
        "physx/src/device",
        "physx/src/device/windows",
        "physx/src/gpu",
        "physx/src/omnipvd",
        "physx/src/windows",
        "physxmetadata/core/src",
        -- LowLevel
        "lowlevel/api/src",
        "lowlevel/common/src/pipeline",
        "lowlevel/software/src",
        -- LowLevelAABB
        "lowlevelaabb/src",
        -- LowLevelDynamics
        "lowleveldynamics/src",
        -- PhysXTask
        "task/src",
        -- SceneQuery
        "scenequery/src",
        -- SimulationController
        "simulationcontroller/src",
    }
    files { source .. "compiler/windows/resource/PhysX.rc" }
    IncludeFolders(geomutilsFolders)
    IncludeFolders {
        "immediatemode/include",
        "lowlevel/api/include",
        "lowlevel/common/include",
        "lowlevel/common/include/collision",
        "lowlevel/common/include/pipeline",
        "lowlevel/common/include/utils",
        "lowlevel/software/include",
        "lowlevelaabb/include",
        "lowlevelaabb/src",
        "lowleveldynamics/include",
        "lowleveldynamics/shared",
        "lowleveldynamics/src",
        "omnipvd",
        "physx/src",
        "physx/src/device",
        "physxgpu/include",
        "physxmetadata/core/include",
        "pvd/include",
        "scenequery/include",
        "simulationcontroller/include",
        "simulationcontroller/src",
    }
    includedirs { "PhysX/physx/pvdruntime/include" }
    links { "PhysXPvdSDK", "PhysXCommon", "PhysXFoundation" }

-- makes the collider of a mesh
PhysXProject("PhysXCooking", "SharedLib")
    defines {
        "PX_COOKING",
        "PX_PHYSX_FOUNDATION_EXPORTS",
        "PX_PHYSX_COMMON_EXPORTS",
        "PX_PHYSX_CORE_EXPORTS",
        "PX_PHYSX_COOKING_EXPORTS",
        "PX_PHYSX_LOADER_EXPORTS",
    }
    SourceFolders { "physxcooking/src", "physxcooking/src/windows" }
    files { source .. "compiler/windows/resource/PhysXCooking.rc" }
    IncludeFolders { "geomutils/include", "geomutils/src", "geomutils/src/mesh" }
    links { "PhysXCommon", "PhysXFoundation" }

-- helpers such as PxRigidActorExt and PxDefaultCpuDispatcher, there is no DLL of it
PhysXProject("PhysXExtensions", "StaticLib")
    SourceFolders {
        "physxextensions/src",
        "physxextensions/src/omnipvd",
        "physxextensions/src/serialization",
        "physxextensions/src/serialization/Binary",
        "physxextensions/src/serialization/File",
        "physxextensions/src/serialization/Xml",
        "physxextensions/src/tet",
        "physxmetadata/extensions/src",
    }
    -- only for the GPU version of PhysX
    removefiles {
        source .. "physxextensions/src/ExtParticleExt.cpp",
        source .. "physxextensions/src/ExtParticleClothCooker.cpp",
    }
    IncludeFolders {
        "geomutils/include",
        "geomutils/src",
        "geomutils/src/intersection",
        "geomutils/src/mesh",
        "physx/src",
        "physxextensions/src",
        "physxextensions/src/serialization/Binary",
        "physxextensions/src/serialization/File",
        "physxextensions/src/serialization/Xml",
        "physxmetadata/core/include",
        "physxmetadata/extensions/include",
        "pvd/include",
        "scenequery/include",
    }

-- the connection to the PhysX Visual Debugger, there is no DLL of it
PhysXProject("PhysXPvdSDK", "StaticLib")
    defines { "PX_PHYSX_STATIC_LIB" }
    SourceFolders { "pvd/src" }
    IncludeFolders { "pvd/include", "filebuf/include" }

-- ---------------------------------------- Not used yet ----------------------------------------
-- To use one, remove the -- in front of it and add its name to the links of RavaApp in premake5.lua.

-- PhysXProject("PhysXCharacterKinematic", "StaticLib")  -- the character controller
--     SourceFolders { "physxcharacterkinematic/src" }
--     IncludeFolders { "geomutils/include" }

-- PhysXProject("PhysXVehicle", "StaticLib")  -- vehicles, the old version
--     defines { "PX_PHYSX_STATIC_LIB" }
--     SourceFolders { "physxvehicle/src", "physxvehicle/src/physxmetadata/src" }
--     IncludeFolders {
--         "physxextensions/src/serialization/Xml",
--         "physxmetadata/core/include",
--         "physxmetadata/extensions/include",
--         "physxvehicle/src",
--         "physxvehicle/src/physxmetadata/include",
--         "pvd/include",
--     }

-- PhysXProject("PhysXVehicle2", "StaticLib")  -- vehicles, the new version
--     defines { "PX_PHYSX_STATIC_LIB" }
--     SourceFolders {
--         "physxvehicle2/src/commands",
--         "physxvehicle2/src/drivetrain",
--         "physxvehicle2/src/physxActor",
--         "physxvehicle2/src/physxConstraints",
--         "physxvehicle2/src/physxRoadGeometry",
--         "physxvehicle2/src/pvd",
--         "physxvehicle2/src/rigidBody",
--         "physxvehicle2/src/steering",
--         "physxvehicle2/src/suspension",
--         "physxvehicle2/src/tire",
--         "physxvehicle2/src/wheel",
--     }
--     includedirs { "PhysX/physx/pvdruntime/include" }
