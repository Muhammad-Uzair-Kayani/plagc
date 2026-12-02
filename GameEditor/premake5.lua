-- Client executable; creates plagc::Application and links the engine.
project "GameEditor"
    location (path.join(ROOT_DIR, "GameEditor"))
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++latest"

    targetdir (path.join(ROOT_DIR, "bin/%{cfg.buildcfg}/%{prj.name}"))
    objdir (path.join(ROOT_DIR, "bin-int/%{cfg.buildcfg}/%{prj.name}"))
    debugdir ("%{cfg.targetdir}")

    files {
        path.join(IMGUI_DIR, "backends/imgui_impl_glfw.cpp"),
        path.join(IMGUI_DIR, "backends/imgui_impl_glfw.h"),
        path.join(ROOT_DIR, "GameEditor/src/**.h"),
        path.join(ROOT_DIR, "GameEditor/src/**.hpp"),
        path.join(ROOT_DIR, "GameEditor/src/**.hxx"),
        path.join(ROOT_DIR, "GameEditor/src/**.inl"),
        path.join(ROOT_DIR, "GameEditor/src/**.c"),
        path.join(ROOT_DIR, "GameEditor/src/**.cc"),
        path.join(ROOT_DIR, "GameEditor/src/**.cpp"),
        path.join(ROOT_DIR, "GameEditor/src/**.cxx"),
        path.join(ROOT_DIR, "GameEditor/src/**.ixx")
    }

    includedirs {
        path.join(ROOT_DIR, "GameEditor/src"),
        path.join(ROOT_DIR, "plagc/header"),
        path.join(ROOT_DIR, "plagc/src"),
        IMGUI_DIR,
        path.join(IMGUI_DIR, "backends"),
        path.join(GLFW_DIR, "include"),
        path.join(SPDLOG_DIR, "include"),
        path.join(ENTT_DIR, "src")
    }

    useOgreHeaders()

    defines {
        "GLFW_INCLUDE_NONE",
        "SPDLOG_COMPILED_LIB",
        "SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE"
    }
    enablepch "Off"

    links {
        "plagc",
        "ImGui",
        "GLFW",
        "spdlog",
        "EnTT"
    }

    linkOgreVulkan()
    -- The shared media helper stages files under the current project target.
    copyOgreMediaToSandbox()

    filter "action:vs*"
        buildoptions { "/utf-8" }

    filter "system:windows"
        links { "user32", "gdi32", "shell32", "imm32" }

    -- Windows GUI subsystem only for Dist. Do NOT force mainCRTStartup.
    filter { "system:windows", "configurations:Dist" }
        kind "WindowedApp"

    -- Linux X11 dependencies for GLFW built as a static library.
    filter "system:linux"
        links { "X11", "Xrandr", "Xinerama", "Xcursor", "Xi", "pthread", "dl", "m" }

    filter {}
