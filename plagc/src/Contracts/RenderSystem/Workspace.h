#pragma once
#include "AssetManager/CompositorHandle.h"
#include "AssetManager/ResourceHandle.h"
#include <cmath>
namespace plagc
{
    struct ViewportSettings {
        float Left=0, Top=0, Width=1, Height=1;
    };
    inline void ValidateViewport(const ViewportSettings& v) {
        for (auto x:{v.Left,v.Top,v.Width,v.Height}) if (!std::isfinite(x)) throw std::invalid_argument("Non-finite viewport");
        if (v.Left<0 || v.Top<0 || v.Width<=0 || v.Height<=0 || v.Left+v.Width>1 || v.Top+v.Height>1) throw std::invalid_argument("Invalid viewport bounds");
    }
    class Workspace
    {
    public:
        virtual ~Workspace() = default;
        virtual PipelineHandle GetPipeline() const noexcept = 0;
        virtual bool IsEnabled() const = 0;
        virtual bool IsValid() const = 0;
        virtual TextureHandle GetRenderTarget() const noexcept = 0; // empty = window
        virtual ViewportSettings GetViewport() const noexcept = 0;
    };
}
