#pragma once
#include "AssetManager/CompositorHandle.h"
#include "Contracts/RenderSystem/WorkspaceConfig.h"
#include "HDRSettings.h"
#include <string>
#include <cmath>
#include <stdexcept>
#include <cstdint>
namespace plagc
{
    struct ScenePassSettings
    {
        // Empty values preserve Ogre's default pass behavior.
        std::optional<std::uint32_t> VisibilityMask, LightVisibilityMask;
        std::optional<std::uint8_t> FirstRenderQueue, LastRenderQueue; // last is exclusive
        std::optional<bool> EnableForwardPlus, IncludeOverlays;
        std::optional<float> LodBias;
        bool operator==(const ScenePassSettings&) const = default;
    };
    struct WorkspaceSettings
    {
        WorkspaceConfig Settings;
        float ClearR = 0.15f, ClearG = 0.25f, ClearB = 0.40f, ClearA = 1.0f;
        ScenePassSettings ScenePass;
    };
    struct PipelineConfig
    {
        WorkspaceConfig Settings;
        float ClearR = 0.15f, ClearG = 0.25f, ClearB = 0.40f, ClearA = 1.0f;
        ScenePassSettings ScenePass;
        // Optional preloaded, externally owned compositor workspace definition.
        // Its passes are not modified by PLAGC.
        std::string ScriptWorkspace;
        // Built-in HDR media (generated, exclusive full-viewport pipeline).
        std::optional<HDRSettings> HDR;
        // Structural scale, relative to the final output; HDR pipelines only.
        float RenderScale = 1.0f;
        // Structural scene sample count, independent of FXAA.
        std::uint32_t MSAASamples = 1;
        float AOResolutionScale = 0.5f; // relative to internal HDR resolution
        float SSRResolutionScale = 1.f;
        bool DepthNormalPrepass = false;
        bool Refraction = false; // PBS refractive objects use render queue 200 or later.
    };
    inline void ValidateWorkspaceSettings(const WorkspaceSettings& cfg)
    {
        for (float x : {cfg.ClearR,cfg.ClearG,cfg.ClearB,cfg.ClearA})
            if (!std::isfinite(x) || x < 0 || x > 1) throw std::invalid_argument("Invalid clear color");
        if (cfg.Settings.Shadows) ValidateShadowSettings(*cfg.Settings.Shadows);
        const auto& s = cfg.ScenePass;
        if (s.FirstRenderQueue.value_or(0) >= s.LastRenderQueue.value_or(255))
            throw std::invalid_argument("Empty or reversed render queue range");
        if (s.LodBias && (!std::isfinite(*s.LodBias) || *s.LodBias <= 0))
            throw std::invalid_argument("Invalid LOD bias");
    }
    inline WorkspaceSettings GetDefaultWorkspaceSettings(const PipelineConfig& c)
    { return {c.Settings,c.ClearR,c.ClearG,c.ClearB,c.ClearA,c.ScenePass}; }
    inline PipelineConfig MakeWorkspacePipelineConfig(const WorkspaceSettings& s)
    { return {s.Settings,s.ClearR,s.ClearG,s.ClearB,s.ClearA,s.ScenePass,{}}; }
    inline PipelineConfig MergeWorkspaceSettings(const PipelineConfig& base, const WorkspaceSettings& settings)
    {
        if (!base.ScriptWorkspace.empty()) throw std::invalid_argument("External script owns its configuration");
        auto result = base;
        result.Settings = settings.Settings;
        result.ClearR = settings.ClearR; result.ClearG = settings.ClearG;
        result.ClearB = settings.ClearB; result.ClearA = settings.ClearA;
        result.ScenePass = settings.ScenePass;
        return result;
    }
    inline void ValidateRenderScale(float scale)
    {
        if (!std::isfinite(scale) || scale < 0.5f || scale > 2.f)
            throw std::invalid_argument("Render scale must be between 0.5 and 2.0");
    }
    inline void ValidateMSAASamples(std::uint32_t samples)
    {
        if (samples != 1 && samples != 2 && samples != 4 && samples != 8)
            throw std::invalid_argument("MSAA samples must be 1, 2, 4 or 8");
    }
    inline void ValidatePipelineConfig(const PipelineConfig& cfg)
    {
        ValidateWorkspaceSettings(GetDefaultWorkspaceSettings(cfg));
        ValidateRenderScale(cfg.RenderScale);
        ValidateMSAASamples(cfg.MSAASamples);
        if (!std::isfinite(cfg.AOResolutionScale) || cfg.AOResolutionScale<0.25f || cfg.AOResolutionScale>1.f || (!cfg.HDR && cfg.AOResolutionScale!=0.5f))
            throw std::invalid_argument("AO resolution scale requires HDR and must be in [0.25,1]");
        if (!std::isfinite(cfg.SSRResolutionScale) || cfg.SSRResolutionScale < 0.25f || cfg.SSRResolutionScale > 1.f ||
            ((!cfg.HDR || cfg.MSAASamples != 1) && cfg.SSRResolutionScale != 1.f))
            throw std::invalid_argument("Independent SSR resolution requires single-sample HDR");
        if ((cfg.DepthNormalPrepass || cfg.Refraction) && (!cfg.HDR || cfg.MSAASamples != 1))
            throw std::invalid_argument("PBS prepass and refraction require single-sample HDR");
        if (cfg.Refraction && (cfg.ScenePass.FirstRenderQueue.value_or(0) >= 200 || cfg.ScenePass.LastRenderQueue.value_or(255) <= 200))
            throw std::invalid_argument("Refraction requires the scene pass range to include queue 200 and an opaque queue");
        if (!cfg.HDR && cfg.MSAASamples != 1)
            throw std::invalid_argument("MSAA requires built-in HDR");
        if (!cfg.HDR && cfg.RenderScale != 1.f)
            throw std::invalid_argument("Render scaling requires built-in HDR");
        if (cfg.HDR) {
            ValidateHDRSettings(*cfg.HDR);
            if (!cfg.ScriptWorkspace.empty())
                throw std::invalid_argument("Built-in HDR cannot be combined with an external script");
        }
        if (!cfg.ScriptWorkspace.empty()) {
            const WorkspaceSettings defaults;
            if (cfg.ScriptWorkspace.starts_with("plagc.") || cfg.ScenePass != ScenePassSettings{} ||
                cfg.ClearR!=defaults.ClearR || cfg.ClearG!=defaults.ClearG || cfg.ClearB!=defaults.ClearB || cfg.ClearA!=defaults.ClearA)
                throw std::invalid_argument("Script owns its passes and clear color; plagc. names are reserved");
        }
    }
    class PipelineDefinition
    {
    public:
        virtual ~PipelineDefinition() = default;
        virtual const std::string& GetName() const noexcept = 0;
        virtual const PipelineConfig& GetConfig() const noexcept = 0;
    };
}
