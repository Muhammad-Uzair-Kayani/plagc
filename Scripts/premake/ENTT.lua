project "EnTT"
    location (path.join(ROOT_DIR, "Scripts/premake"))

    kind "StaticLib"
    language "C++"
    cppdialect "C++latest"

    targetname "entt"

    targetdir (path.join(ROOT_DIR, "bin/%{cfg.buildcfg}/%{prj.name}"))
    objdir (path.join(ROOT_DIR, "bin-int/%{cfg.buildcfg}/%{prj.name}"))

    files {
        path.join(ENTT_DIR, "src/**.hpp"),
        path.join(ENTT_DIR, "src/**.h"),
        path.join(ROOT_DIR, "Scripts/premake/src/EnTT.cpp")
    }

    includedirs {
        path.join(ENTT_DIR, "src")
    }

    enablepch "Off"

    filter "action:vs*"
        buildoptions { "/utf-8" }

    filter {}