-- plagc workspace. Dependencies are built with Premake (no vendor CMake).
ROOT_DIR = path.getabsolute(_SCRIPT_DIR)
THIRD_PARTY_DIR = path.join(ROOT_DIR, "third-party")
PLAGC_RENDER_MEDIA_DIR = path.join(ROOT_DIR, "plagc/rendering_media")

GLFW_DIR   = path.join(THIRD_PARTY_DIR, "glfw")
SPDLOG_DIR = path.join(THIRD_PARTY_DIR, "spdlog")
ENTT_DIR = path.join(THIRD_PARTY_DIR, "entt")

IMGUI_DIR = path.join(THIRD_PARTY_DIR, "imgui")

if not os.isfile(path.join(IMGUI_DIR, "imgui.h")) then
    error("Missing ImGui submodule. Run: git submodule update --init --recursive")
end
if not os.isfile(path.join(GLFW_DIR, "include/GLFW/glfw3.h")) then
    error("Missing GLFW submodule. Run: git submodule update --init --recursive")
end
if not os.isfile(path.join(SPDLOG_DIR, "include/spdlog/spdlog.h")) then
    error("Missing spdlog submodule. Run: git submodule update --init --recursive")
end
if not os.isfile(path.join(ENTT_DIR, "src/entt/entt.hpp")) then
    error("Missing EnTT submodule. Run: git submodule update --init --recursive")
end

workspace "plagc"
    location (ROOT_DIR)
    architecture "x86_64"
    configurations { "Debug", "Release", "Dist" }
    startproject "Sandbox"
    staticruntime "Off"

    -- Match the host selected by Premake. OGRE.lua configures the Windows Vulkan build.
    filter "system:windows"
        systemversion "latest"

    filter "configurations:Debug"
        defines { "_DEBUG" }
        runtime "Debug"
        symbols "On"
        optimize "Off"

    filter "configurations:Release"
        defines { "NDEBUG" }
        runtime "Release"
        optimize "Speed"

    filter "configurations:Dist"
        defines { "NDEBUG", "DIST" }
        runtime "Release"
        optimize "Speed"

    filter {}
group "Dependencies"

    include "Scripts/premake/GLFW.lua"
    include "Scripts/premake/SPDLOG.lua"
    include "Scripts/premake/ENTT.lua"
    include "Scripts/premake/IMGUI.lua"

    include "Scripts/premake/OGRE.lua"
    createOgreProjects()

group ""

include "plagc"
include "Sandbox"
include "GameEditor"
