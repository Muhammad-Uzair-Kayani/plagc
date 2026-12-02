project "ImGui"
    location (path.join(ROOT_DIR, "Scripts/premake"))
    kind "StaticLib"
    language "C++"
    cppdialect "C++latest"

    targetdir (path.join(ROOT_DIR, "bin/%{cfg.buildcfg}/%{prj.name}"))
    objdir (path.join(ROOT_DIR, "bin-int/%{cfg.buildcfg}/%{prj.name}"))

    files {
        path.join(IMGUI_DIR, "*.h"),
        path.join(IMGUI_DIR, "imgui.cpp"),
        path.join(IMGUI_DIR, "imgui_draw.cpp"),
        path.join(IMGUI_DIR, "imgui_tables.cpp"),
        path.join(IMGUI_DIR, "imgui_widgets.cpp"),
        path.join(IMGUI_DIR, "imgui_demo.cpp")
    }

    includedirs { IMGUI_DIR }
    enablepch "Off"

    filter "action:vs*"
        buildoptions { "/utf-8" }

    filter {}
