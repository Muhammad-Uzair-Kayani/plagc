-- Client executable; creates plagc::Application and links the engine.
project "Sandbox"
    location (path.join(ROOT_DIR, "Sandbox"))
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++latest"

    targetdir (path.join(ROOT_DIR, "bin/%{cfg.buildcfg}/%{prj.name}"))
    objdir (path.join(ROOT_DIR, "bin-int/%{cfg.buildcfg}/%{prj.name}"))
    debugdir ("%{cfg.targetdir}")

    files {
        path.join(ROOT_DIR, "Sandbox/src/**.h"),
        path.join(ROOT_DIR, "Sandbox/src/**.hpp"),
        path.join(ROOT_DIR, "Sandbox/src/**.hxx"),
        path.join(ROOT_DIR, "Sandbox/src/**.inl"),
        path.join(ROOT_DIR, "Sandbox/src/**.c"),
        path.join(ROOT_DIR, "Sandbox/src/**.cc"),
        path.join(ROOT_DIR, "Sandbox/src/**.cpp"),
        path.join(ROOT_DIR, "Sandbox/src/**.cxx"),
        path.join(ROOT_DIR, "Sandbox/src/**.ixx")
    }

    includedirs {
    	path.join(ROOT_DIR, "Sandbox/src"),
    	path.join(ROOT_DIR, "plagc/header"),
    	path.join(ROOT_DIR, "plagc/src"),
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
    "GLFW",
    "spdlog",
    "EnTT"
    }

    linkOgreVulkan()
    copyOgreMediaToSandbox()

    -- Sandbox starts in its output directory. Match the relative path used
    -- when registering the PLAGC_HDR resource group.
    postbuildcommands {
        '{COPYDIR} "' .. PLAGC_HDR_MEDIA_DIR .. '" "%{cfg.targetdir}/rendering_media/HDR"',
        '{COPYDIR} "' .. path.join(ROOT_DIR, "rendering_media/SandboxTests") ..
        '" "%{cfg.targetdir}/rendering_media/SandboxTests"'
    }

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
