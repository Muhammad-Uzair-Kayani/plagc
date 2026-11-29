#pragma once
#include "Command.h"
#include "AssetManager/AssetState.h"
#include "AssetManager/MaterialHandle.h"
#include "Contracts/RenderSystem/MaterialSystem.h"
#include "Contracts/RenderSystem/ResourceManager.h"
#include <type_traits>
namespace plagc
{
    template<typename H> using MaterialForHandle = std::conditional_t<std::is_same_v<H,PBSMaterialHandle>,PBSMaterial,UnlitMaterial>;
    template<typename H> constexpr MaterialType MaterialTypeForHandle = std::is_same_v<H,PBSMaterialHandle> ? MaterialType::PBS : MaterialType::Unlit;
    template<typename H> MaterialForHandle<H>& RequireTypedMaterial(RenderContext& ctx, H h)
    {
        static_assert(std::is_same_v<H,PBSMaterialHandle> || std::is_same_v<H,UnlitMaterialHandle>);
        auto* material = dynamic_cast<MaterialForHandle<H>*>(ctx.GetMaterialSystem().GetMaterial(h.Value));
        if (!material) throw std::invalid_argument("Material handle is stale or has incorrect type");
        return *material;
    }
    template<typename H> class CreateTypedMaterialCommand final : public Command
    {
    public:
        CreateTypedMaterialCommand(H h, std::string name, AssetStateRef state) : m_Handle(h), m_Name(std::move(name)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] { ctx.GetMaterialSystem().RegisterTypedMaterial(m_Handle.Value,MaterialTypeForHandle<H>,m_Name); }); }
    private:
        H m_Handle; std::string m_Name; AssetOperation m_Operation;
    };
    template<typename H> class CloneTypedMaterialCommand final : public Command
    {
    public:
        CloneTypedMaterialCommand(H source, H destination, std::string name, AssetStateRef state)
            : m_Source(source), m_Destination(destination), m_Name(std::move(name)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] {
            (void)RequireTypedMaterial(ctx,m_Source);
            if (ctx.GetMaterialSystem().CloneTypedMaterial(m_Source.Value,m_Destination.Value,MaterialTypeForHandle<H>,m_Name)!=m_Destination.Value)
                throw std::runtime_error("Material clone identity mismatch");
        }); }
    private:
        H m_Source, m_Destination; std::string m_Name; AssetOperation m_Operation;
    };
    template<typename H> class LoadTypedMaterialJSONCommand final : public Command
    {
    public:
        LoadTypedMaterialJSONCommand(H handle,std::string name,std::string file,std::string group,AssetStateRef state)
            : m_Handle(handle),m_Name(std::move(name)),m_File(std::move(file)),m_Group(std::move(group)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                const auto actual=ctx.GetMaterialSystem().LoadTypedMaterialJSON(m_Handle.Value,MaterialTypeForHandle<H>,m_Name,m_File,m_Group);
                if (actual!=m_Handle.Value) throw std::runtime_error("Material import identity mismatch");
            });
        }
    private:
        H m_Handle;
        std::string m_Name,m_File,m_Group;
        AssetOperation m_Operation;
    };
    template<typename H> class SaveTypedMaterialJSONCommand final : public Command
    {
    public:
        SaveTypedMaterialJSONCommand(H handle,std::string file,AssetStateRef state)
            : m_Handle(handle),m_File(std::move(file)),m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override
        {
            m_Operation.Execute([&] {
                (void)RequireTypedMaterial(ctx,m_Handle);
                ctx.GetMaterialSystem().SaveMaterialJSON(m_Handle.Value,m_File);
            });
        }
    private:
        H m_Handle;
        std::string m_File;
        AssetOperation m_Operation;
    };
    template<typename H> class DestroyTypedMaterialCommand final : public Command
    {
    public:
        DestroyTypedMaterialCommand(H h, AssetStateRef state) : m_Handle(h), m_Operation(std::move(state),true) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] { (void)RequireTypedMaterial(ctx,m_Handle); ctx.GetMaterialSystem().DestroyMaterial(m_Handle.Value); }); }
    private:
        H m_Handle; AssetOperation m_Operation;
    };
    template<typename H, typename F> class ConfigureTypedMaterialCommand final : public Command
    {
    public:
        ConfigureTypedMaterialCommand(H h, F operation, AssetStateRef state) : m_Handle(h), m_Function(std::move(operation)), m_Operation(std::move(state)) {}
        void Execute(RenderContext& ctx) override { m_Operation.Execute([&] { m_Function(RequireTypedMaterial(ctx,m_Handle)); }); }
    private:
        H m_Handle; F m_Function; AssetOperation m_Operation;
    };
    inline Texture& RequireMaterialTexture(ResourceHandle h)
    { auto* texture = ResourceManager::Get().GetTexture(h); if (!texture) throw std::invalid_argument("Invalid texture resource"); return *texture; }
}
