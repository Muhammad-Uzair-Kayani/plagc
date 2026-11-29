#pragma once
#include "Contracts/RenderSystem/PipelineDefinition.h"
#include <locale>
#include <sstream>
#include <string_view>
#include <tuple>

namespace plagc::detail
{
    inline bool UsesCinematicPass(const CinematicSettings& c)
    {
        return c.Saturation != 1.f || c.Contrast != 1.f || c.Brightness != 0.f ||
            c.Temperature != 0.f || c.Tint != 0.f || c.Vignette != 0.f ||
            c.FilmGrain != 0.f || c.ChromaticAberration != 0.f || c.LensDistortion != 0.f ||
            c.Sharpening != 0.f || (c.ColorLUT && c.LUTStrength != 0.f);
    }
    inline auto HDRPasses(const HDRSettings& s)
    {
        const auto& c = s.Cinematic;
        return std::tuple{s.SSAO.Enabled, s.SSR.Enabled, c.CameraMotionBlur, c.DepthOfField,
            s.Bloom.Enabled, s.AntiAliasing.Mode, UsesCinematicPass(c),
            c.GaussianBlurRadius != 0.f || c.RadialBlurStrength != 0.f};
    }
    inline void ReplaceInputs(std::string& script, std::string_view before, std::string_view after)
    {
        const std::string token = " " + std::string(before) + "\n";
        for (std::size_t pos = 0; (pos = script.find("            input ", pos)) != std::string::npos;) {
            const auto end = script.find('\n',pos);
            if (end == std::string::npos) break;
            if (end >= pos + token.size() - 1 && script.compare(end + 1 - token.size(), token.size(), token) == 0)
                script.replace(end + 2 - token.size(), before.size(), after);
            ++pos;
        }
    }
    inline void ReplaceTarget(std::string& script, const std::string& name, std::string once = {})
    {
        const std::string target = "    target " + name + "\n";
        for (auto index = script.find(target); index != std::string::npos; index = script.find(target,index+once.size())) {
            const auto end = script.find("\n    }\n", index);
            if (end == std::string::npos) throw std::runtime_error("Invalid HDR target block");
            script.replace(index, end + 7 - index, once);
            if (!once.empty()) return;
        }
    }
    inline void OmitTexture(std::string& script, const std::string& name)
    {
        const auto start = script.find("    texture " + name + " ");
        if (start == std::string::npos) throw std::runtime_error("Missing HDR texture " + name);
        script.erase(start, script.find('\n', start) + 1 - start);
    }
    inline void OmitEffect(std::string& script, const char* result, const char* source)
    {
        ReplaceTarget(script,result);
        OmitTexture(script,result);
        if (source) ReplaceInputs(script,result,source);
    }
    inline void ConfigureHDRPasses(std::string& script, const HDRSettings& settings, std::string_view smaaPasses)
    {
        const auto& c = settings.Cinematic;
        if (!settings.SSAO.Enabled) {
            OmitEffect(script,"hdrAOColor","hdrColor");
            OmitEffect(script,"aoFactor",nullptr);
        }
        const bool postSSR=script.find("    texture hdrSSRColor ")!=std::string::npos && settings.SSR.Enabled;
        if (!settings.SSR.Enabled) OmitEffect(script,"hdrSSRColor",settings.SSAO.Enabled ? "hdrAOColor" : "hdrColor");
        const char* scene = postSSR ? "hdrSSRColor" : settings.SSAO.Enabled ? "hdrAOColor" : "hdrColor";
        if (!c.CameraMotionBlur) OmitEffect(script,"hdrMotionColor",scene);
        if (!c.DepthOfField) OmitEffect(script,"hdrDOFColor",c.CameraMotionBlur ? "hdrMotionColor" : scene);
        if (!settings.Bloom.Enabled) {
            OmitEffect(script,"bloomA","hdrColor");
            OmitEffect(script,"bloomB",nullptr);
        }
        if (settings.AntiAliasing.Mode == AntiAliasingMode::None)
            OmitEffect(script,"aaColor","ldrColor");
        else if (settings.AntiAliasing.Mode == AntiAliasingMode::SMAA) {
            const auto ldr = script.find("    texture ldrColor ");
            const auto dimensions = script.find(" PFG_",ldr);
            if (ldr == std::string::npos || dimensions == std::string::npos)
                throw std::runtime_error("Missing HDR SMAA dimensions");
            const auto scaled = script.substr(ldr + 21, dimensions - ldr - 21);
            script.insert(ldr, "    texture smaaEdges " + scaled + " PFG_RG8_UNORM depth_pool 0 msaa 1\n"
                               "    texture smaaWeights " + scaled + " PFG_RGBA8_UNORM depth_pool 0 msaa 1\n");
            if (smaaPasses.empty()) throw std::runtime_error("Missing SMAA passes");
            ReplaceTarget(script,"aaColor",std::string(smaaPasses));
        }
        const char* aa = settings.AntiAliasing.Mode == AntiAliasingMode::None ? "ldrColor" : "aaColor";
        const bool blur = c.GaussianBlurRadius != 0.f || c.RadialBlurStrength != 0.f;
        if (!blur) OmitEffect(script,"blurColor",aa);
        if (!UsesCinematicPass(c)) OmitEffect(script,"cinematicColor",blur ? "blurColor" : aa);
    }
    inline bool UsesPBSPrepass(const PipelineConfig& c)
    { return c.DepthNormalPrepass || (c.HDR && c.HDR->SSR.Enabled && c.MSAASamples == 1); }

    inline std::string ScaledDimensions(float scale)
    {
        std::ostringstream text;
        text.imbue(std::locale::classic());
        text.precision(9);
        text << scale;
        return "target_width_scaled "+text.str()+" target_height_scaled "+text.str();
    }

    inline void ConfigurePBSPasses(std::string& script,const PipelineConfig& config,const std::string& shadow)
    {
        const auto sceneStart=script.find("    target hdrColor\n");
        const auto sceneEnd=script.find("\n    }\n",sceneStart);
        if (sceneStart==std::string::npos || sceneEnd==std::string::npos)
            throw std::runtime_error("Missing HDR scene target");
        auto scene=script.substr(sceneStart,sceneEnd+7-sceneStart);
        const auto dimensions=ScaledDimensions(config.RenderScale);
        const bool prepass=UsesPBSPrepass(config);
        const bool ssr=config.HDR->SSR.Enabled && prepass;
        std::string textures;
        std::string passes;
        const std::string shadows=shadow.empty() ? "shadows off" : "shadows "+shadow+" first";
        if (prepass) {
            textures+=
                "    texture pbsNormals "+dimensions+" PFG_R10G10B10A2_UNORM depth_pool 0 msaa 1\n"
                "    texture pbsRoughness "+dimensions+" PFG_RG16_UNORM depth_pool 0 msaa 1\n"
                "    rtv pbsPrepass\n    {\n        colour pbsNormals pbsRoughness\n        depth hdrDepth\n    }\n";
            passes+="    target pbsPrepass\n    {\n        pass render_scene\n        {\n"
                "            identifier 8120\n            is_prepass on\n            overlays off\n"
                "            load\n            {\n                all clear\n                clear_colour 1 1 1 1\n            }\n"
                "            store\n            {\n                colour store\n                depth store\n                stencil dont_care\n            }\n"
                "            "+shadows+"\n        }\n    }\n";
            const auto loading=scene.find("all clear");
            scene.replace(loading,9,"colour clear\n                depth load");
            const auto scenePass=scene.find("pass render_scene\n        {\n");
            scene.insert(scenePass+28,"            use_prepass pbsNormals pbsRoughness hdrDepth\n");
        }
        if (ssr) {
            textures+="    texture pbsScene "+dimensions+" PFG_RGBA16_FLOAT msaa 1\n"
                "    rtv pbsScene\n    {\n        depth hdrDepth\n    }\n";
            auto light=scene;
            light.replace(light.find("target hdrColor"),15,"target pbsScene");
            light.insert(light.find("            use_prepass"),"            identifier 8121\n");
            passes+=light;
            const bool scaled=config.SSRResolutionScale!=1.f;
            const std::string trace=scaled ? "pbsSSRScaled" : "pbsSSR";
            textures+="    texture pbsSSR "+dimensions+" PFG_RGBA16_FLOAT depth_pool 0 msaa 1\n";
            if (scaled)
                textures+="    texture pbsSSRScaled "+ScaledDimensions(config.RenderScale*config.SSRResolutionScale)
                    +" PFG_RGBA16_FLOAT depth_pool 0 msaa 1\n";
            passes+="    target "+trace+"\n    {\n        pass render_quad\n        {\n"
                "            identifier 8109\n            material plagc/HDR/PBSSSR\n"
                "            input 0 pbsScene\n            input 1 hdrDepth\n"
                "            input 2 pbsNormals\n            input 3 pbsRoughness\n        }\n    }\n";
            if (scaled)
                passes+="    target pbsSSR\n    {\n        pass render_quad\n        {\n"
                    "            material plagc/HDR/Copy\n            input 0 pbsSSRScaled\n        }\n    }\n";
            const auto use=scene.find("use_prepass pbsNormals pbsRoughness hdrDepth");
            scene.insert(scene.find('\n',use)," pbsSSR");
        }
        passes+=scene;
        if (config.Refraction) {
            textures+="    texture refractionColor "+dimensions+" PFG_RGBA16_FLOAT depth_pool 0 msaa 1\n"
                "    texture refractionDepth "+dimensions+" PFG_R32_FLOAT depth_pool 0 msaa 1\n";
            passes+="    target refractionColor\n    {\n        pass render_quad\n        {\n"
                "            material plagc/HDR/Copy\n            input 0 hdrColor\n        }\n    }\n"
                "    target refractionDepth\n    {\n        pass render_quad\n        {\n"
                "            material plagc/HDR/History\n            input 0 hdrDepth\n        }\n    }\n"
                "    target hdrColor\n    {\n        pass render_scene\n        {\n"
                "            identifier 8122\n            use_refractions refractionDepth refractionColor\n"
                "            load\n            {\n                all load\n            }\n"
                "            store\n            {\n                colour store\n                depth store\n                stencil dont_care\n            }\n"
                "            "+shadows+"\n        }\n    }\n";
        }
        script.replace(sceneStart,sceneEnd+7-sceneStart,textures+passes);
        if (ssr) {
            const std::string samplingSource=config.HDR->SSAO.Enabled ? "hdrAOColor" : "hdrColor";
            OmitEffect(script,"hdrSSRColor",samplingSource.c_str());
        }
    }
}
