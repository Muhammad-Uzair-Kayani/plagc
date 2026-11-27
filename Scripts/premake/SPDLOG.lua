project "spdlog"
    location (path.join(ROOT_DIR, "Scripts/premake"))

    kind "StaticLib"
    language "C++"
    cppdialect "C++latest"

    targetname "spdlog"

    targetdir (path.join(ROOT_DIR, "bin/%{cfg.buildcfg}/%{prj.name}"))
    objdir (path.join(ROOT_DIR, "bin-int/%{cfg.buildcfg}/%{prj.name}"))

    files {
        path.join(SPDLOG_DIR, "include/**.h"),
        path.join(SPDLOG_DIR, "src/**.cpp")
    }

    includedirs {
        path.join(SPDLOG_DIR, "include")
    }

    defines {
        "SPDLOG_COMPILED_LIB"
    }

    enablepch "Off"

    filter "action:vs*"
        buildoptions { "/utf-8" }

    filter "system:windows"
        defines { "_CRT_SECURE_NO_WARNINGS" }

    filter "system:linux"
        buildoptions { "-pthread" }

    filter {}