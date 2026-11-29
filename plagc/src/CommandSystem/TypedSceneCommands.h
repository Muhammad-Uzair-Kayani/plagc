#pragma once
#include "Command.h"
#include "AssetManager/AssetState.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include <functional>
#include <stdexcept>
namespace plagc
{
    class ConfigureCameraCommand final : public Command
    {
    public:
        ConfigureCameraCommand(SceneHandle s, SceneCameraHandle h, std::function<void(Camera&)> fn, AssetStateRef state)
            : m_Scene(s), m_Handle(h), m_Fn(std::move(fn)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] {
            auto* camera = ctx.GetSceneManager(m_Scene).GetCamera(m_Handle);
            if (!camera) throw std::invalid_argument("Unknown or stale camera handle");
            m_Fn(*camera);
        }); }
    private:
        SceneHandle m_Scene; SceneCameraHandle m_Handle;
        std::function<void(Camera&)> m_Fn; AssetOperation m_Operation;
    };
    class ConfigureLightCommand final : public Command
    {
    public:
        ConfigureLightCommand(SceneHandle s, SceneLightHandle h, LightType type, std::function<void(Light&)> fn, AssetStateRef state)
            : m_Scene(s), m_Handle(h), m_Type(type), m_Fn(std::move(fn)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] {
            auto* light = ctx.GetSceneManager(m_Scene).GetLight(m_Handle);
            if (!light || light->GetType() != m_Type) throw std::invalid_argument("Stale or incorrect light handle");
            m_Fn(*light);
        }); }
    private:
        SceneHandle m_Scene; SceneLightHandle m_Handle; LightType m_Type;
        std::function<void(Light&)> m_Fn; AssetOperation m_Operation;
    };
    class ConfigureItemCommand final : public Command
    {
    public:
        ConfigureItemCommand(SceneHandle s, SceneItemHandle h, std::function<void(Item&,RenderContext&)> fn, AssetStateRef state)
            : m_Scene(s), m_Handle(h), m_Fn(std::move(fn)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] {
            auto* item=ctx.GetSceneManager(m_Scene).GetItem(m_Handle);
            if (!item) throw std::invalid_argument("Unknown item handle");
            m_Fn(*item,ctx);
        }); }
    private:
        SceneHandle m_Scene; SceneItemHandle m_Handle;
        std::function<void(Item&,RenderContext&)> m_Fn; AssetOperation m_Operation;
    };

}
