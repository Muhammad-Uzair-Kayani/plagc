#pragma once
#include "Contracts/RenderSystem/ReflectionSystem.h"
#include <sstream>
#include <locale>
#include <algorithm>

namespace plagc::detail
{
    // Internal generated Ogre compositor source. No native objects or global state.
    inline std::string BuildPccCaptureScript(const std::string& capture, const ReflectionSettings& s)
    {
        std::ostringstream script;
        script.imbue(std::locale::classic());
        script << "compositor_node " << capture << "_Node\n{\n in 0 probeTarget\n";
        // Do not capture manual PCC proxy geometry. Reserve the proxy visibility bit.
        const auto visibility = s.Mode == ReflectionMode::Manual ? (0x00FFFFFFu & ~s.ProxyVisibilityMask) : 0x00FFFFFFu;
        for (const char* face : {"+X", "-X", "+Y", "-Y", "+Z", "-Z"}) {
            script << " target probeTarget " << face << "\n {\n pass render_scene\n {\n"
                " load\n {\n all clear\n }\n store\n {\n colour store\n depth dont_care\n stencil dont_care\n }\n"
                " camera_cubemap_reorient yes\n overlays off\n shadows off\n"
                " visibility_mask 0x" << std::hex << visibility << std::dec << "\n rq_last "
                << (s.Mode==ReflectionMode::Manual ? std::min(200u,unsigned(s.ProxyRenderQueue)) : 200u) << "\n }\n }\n";
        }
        // Manual probes own their mip chain. Automatic PCC owns its own filtering/array path.
        if (s.Mode == ReflectionMode::Manual)
            script << " target probeTarget\n {\n pass generate_mipmaps\n {\n }\n }\n";
        script << "}\nworkspace " << capture << "\n{\n connect_external 0 " << capture << "_Node 0\n}\n";
        return script.str();
    }
}
