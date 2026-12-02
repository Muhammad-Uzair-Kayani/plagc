#pragma once
#include "Command.h"
#include "AssetManager/RenderingValidation.h"
#include "AssetManager/AssetState.h"
#include "Contracts/RenderSystem/WorkspaceConfig.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include <stdexcept>

#include <optional>
#include <utility>

namespace plagc
{
    class CreateSceneCommand final : public Command
    {
    public:
        CreateSceneCommand(SceneHandle handle, std::string name, std::size_t workerThreads = 0, AssetStateRef state = {})
            : m_Handle(handle), m_Name(std::move(name)), m_WorkerThreads(workerThreads), m_Operation(std::move(state)) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context] { context.CreateScene(m_Handle, m_Name, m_WorkerThreads); });
        }

    private:
        SceneHandle m_Handle;
        std::string m_Name;
        std::size_t m_WorkerThreads;
        AssetOperation m_Operation;
    };

    class DestroySceneCommand final : public Command
    {
    public:
        explicit DestroySceneCommand(SceneHandle handle, AssetStateRef state = {})
            : m_Handle(handle), m_Operation(std::move(state), true) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context] { context.DestroyScene(m_Handle); });
        }

    private:
        SceneHandle m_Handle;
        AssetOperation m_Operation;
    };

    class SetActiveSceneCommand final : public Command
    {
    public:
        explicit SetActiveSceneCommand(SceneHandle handle) : m_Handle(handle) {}
        SetActiveSceneCommand(SceneHandle handle, std::string cameraName, WorkspaceConfig config = {})
            : m_Handle(handle), m_CameraName(std::move(cameraName)), m_Config(std::move(config)) {}

        SetActiveSceneCommand(SceneHandle handle, SceneCameraHandle camera, WorkspaceConfig config = {})
            : m_Handle(handle), m_Camera(camera), m_Config(std::move(config)) {}

        void Execute(RenderContext& context) override
        {
            if (m_Camera) context.SetActiveScene(m_Handle, *m_Camera, m_Config);
            else if (m_CameraName) context.SetActiveScene(m_Handle, *m_CameraName, m_Config);
            else context.SetActiveScene(m_Handle);
        }

    private:
        SceneHandle m_Handle;
        std::optional<std::string> m_CameraName;
        std::optional<SceneCameraHandle> m_Camera;
        WorkspaceConfig m_Config{};
    };
    class CreateSceneNodeCommand final : public Command
    {
    public:
        CreateSceneNodeCommand(SceneHandle scene, SceneNodeHandle handle, std::string name, SceneNodeHandle parent, AssetStateRef state = {})
            : m_Scene(scene), m_Handle(handle), m_Name(std::move(name)), m_Parent(parent), m_Operation(std::move(state)) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                context.GetSceneManager(m_Scene).CreateNode(m_Handle, m_Name, m_Parent);
            });
        }

    private:
        SceneHandle m_Scene;
        SceneNodeHandle m_Handle;
        std::string m_Name;
        SceneNodeHandle m_Parent;
        AssetOperation m_Operation;
    };

    class CreateSceneItemCommand final : public Command
    {
    public:
        CreateSceneItemCommand(SceneHandle scene, SceneItemHandle handle, std::string name, ResourceHandle mesh, SceneNodeHandle node, MaterialHandle material, bool castShadows, AssetStateRef state = {})
            : m_Scene(scene), m_Handle(handle), m_Name(std::move(name)), m_Mesh(mesh), m_Node(node), m_Material(material), m_CastShadows(castShadows), m_Operation(std::move(state)) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                auto& scene = context.GetSceneManager(m_Scene);
                auto* node = m_Node == InvalidSceneNode ? nullptr : scene.GetNode(m_Node);
                if (m_Node != InvalidSceneNode && !node) throw std::runtime_error("Invalid node handle");
                auto* mesh = ResourceManager::Get().GetMesh(m_Mesh);
                if (!mesh) throw std::runtime_error("Invalid mesh handle");
                auto* item = scene.CreateItem(m_Handle, m_Name, *mesh);
                try
                {
                    if (node) node->AttachItem(*item);
                    if (m_Material != InvalidMaterial)
                    {
                        auto* material = context.GetMaterialSystem().GetMaterial(m_Material);
                        if (!material) throw std::runtime_error("Invalid material handle");
                        item->SetMaterial(*material);
                    }
                    item->SetCastShadows(m_CastShadows);
                }
                catch (...) { scene.DestroyItem(m_Handle); throw; }
            });
        }

    private:
        SceneHandle m_Scene;
        SceneItemHandle m_Handle;
        std::string m_Name;
        ResourceHandle m_Mesh;
        SceneNodeHandle m_Node;
        MaterialHandle m_Material;
        bool m_CastShadows;
        AssetOperation m_Operation;
    };

    class CreateSceneMeshCommand final : public Command
    {
    public:
        CreateSceneMeshCommand(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item, std::string name, ResourceHandle mesh, MaterialHandle material, bool castShadows, AssetStateRef nodeState = {}, AssetStateRef itemState = {})
            : m_Scene(scene), m_Node(node), m_Item(item), m_Name(std::move(name)), m_Mesh(mesh), m_Material(material), m_CastShadows(castShadows), m_NodeOperation(std::move(nodeState)), m_ItemOperation(std::move(itemState)) {}

        void Execute(RenderContext& context) override
        {
            m_NodeOperation.Execute([this, &context]
            {
                m_ItemOperation.Execute([this, &context]
                {
                    auto& scene = context.GetSceneManager(m_Scene);
                    auto* mesh = ResourceManager::Get().GetMesh(m_Mesh);
                    if (!mesh) throw std::runtime_error("Invalid mesh handle");
                    auto* node = scene.CreateNode(m_Node, m_Name);
                    Item* item = nullptr;
                    try
                    {
                        item = scene.CreateItem(m_Item, m_Name, *mesh);
                        node->AttachItem(*item);
                        if (m_Material != InvalidMaterial)
                        {
                            auto* material = context.GetMaterialSystem().GetMaterial(m_Material);
                            if (!material) throw std::runtime_error("Invalid material handle");
                            item->SetMaterial(*material);
                        }
                        item->SetCastShadows(m_CastShadows);
                    }
                    catch (...)
                    {
                        if (item) scene.DestroyItem(m_Item);
                        scene.DestroyNode(m_Node);
                        throw;
                    }
                });
            });
        }
    private:
        SceneHandle m_Scene;
        SceneNodeHandle m_Node;
        SceneItemHandle m_Item;
        std::string m_Name;
        ResourceHandle m_Mesh;
        MaterialHandle m_Material;
        bool m_CastShadows;
        AssetOperation m_NodeOperation, m_ItemOperation;
    };

    template<class ObjectCommand>
    class AttachSceneComponentCommand final : public Command
    {
    public:
        template<class... Args>
        AttachSceneComponentCommand(SceneHandle scene, SceneNodeHandle node, const std::string& name,
            AssetStateRef nodeState, Args&&... args)
            : m_Scene(scene), m_Node(node), m_Name(name), m_CreateNode(bool(nodeState)),
              m_NodeOperation(std::move(nodeState)), m_Object(std::forward<Args>(args)...) {}

        void Execute(RenderContext& context) override
        {
            if (!m_CreateNode) { m_Object.Execute(context); return; }
            m_NodeOperation.Execute([&] {
                auto& scene = context.GetSceneManager(m_Scene);
                scene.CreateNode(m_Node, m_Name);
                try { m_Object.Execute(context); }
                catch (...) { scene.DestroyNode(m_Node); throw; }
            });
        }
    private:
        SceneHandle m_Scene;
        SceneNodeHandle m_Node;
        std::string m_Name;
        bool m_CreateNode;
        AssetOperation m_NodeOperation;
        ObjectCommand m_Object;
    };

    class CreateSceneCameraCommand final : public Command
    {
    public:
        CreateSceneCameraCommand(SceneHandle scene, SceneCameraHandle handle, std::string name, float fovYDegrees, float nearClip, float farClip, AssetStateRef state = {}, SceneNodeHandle node = InvalidSceneNode)
            : m_Scene(scene), m_Handle(handle), m_Name(std::move(name)), m_Fov(fovYDegrees), m_Near(nearClip), m_Far(farClip), m_Node(node), m_Operation(std::move(state)) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                auto& scene = context.GetSceneManager(m_Scene);
                RenderingValidation::Clip(m_Near,m_Far,true);
                if (!(m_Fov>0 && m_Fov<179)) throw std::invalid_argument("Invalid FOV");
                auto* camera = scene.CreateCamera(m_Handle, m_Name, m_Node);
                try
                {
                    camera->SetPerspective(m_Fov, 16.0f / 9.0f, m_Near, m_Far);
                    camera->SetAutoAspectRatio(true);
                }
                catch (...) { scene.DestroyCamera(m_Handle); throw; }
            });
        }

    private:
        SceneHandle m_Scene;
        SceneCameraHandle m_Handle;
        std::string m_Name;
        float m_Fov, m_Near, m_Far;
        SceneNodeHandle m_Node;
        AssetOperation m_Operation;
    };

    class CreateSceneLightCommand final : public Command
    {
    public:
        CreateSceneLightCommand(SceneHandle scene, SceneLightHandle handle, std::string name, LightType type, const LightColor& color, float power, float range, AssetStateRef state = {}, SceneNodeHandle node = InvalidSceneNode)
            : m_Scene(scene), m_Handle(handle), m_Name(std::move(name)), m_Type(type), m_Color(color), m_Power(power), m_Range(range), m_Node(node), m_Operation(std::move(state)) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                auto& scene = context.GetSceneManager(m_Scene);
                RenderingValidation::NonNegative({m_Color.R,m_Color.G,m_Color.B,m_Power});
                if (m_Type != LightType::Directional) RenderingValidation::Positive({m_Range});
                Light* light = nullptr;
                switch (m_Type)
                {
                case LightType::Point: light = scene.CreatePointLight(m_Handle, m_Name, m_Node); break;
                case LightType::Directional: light = scene.CreateDirectionalLight(m_Handle, m_Name, m_Node); break;
                case LightType::Spot: light = scene.CreateSpotLight(m_Handle, m_Name, m_Node); break;
                case LightType::Area: light = scene.CreateAreaLight(m_Handle, m_Name, m_Node); break;
                default: throw std::invalid_argument("Unsupported light type");
                }
                try
                {
                    light->SetDiffuseColor(m_Color);
                    light->SetSpecularColor(m_Color);
                    light->SetPowerScale(m_Power);
                    if (auto* positional = dynamic_cast<PositionalLight*>(light))
                        positional->SetAttenuation(m_Range, 1.0f, 0.0f, 0.0f);
                }
                catch (...) { scene.DestroyLight(m_Handle); throw; }
            });
        }

    private:
        SceneHandle m_Scene;
        SceneLightHandle m_Handle;
        std::string m_Name;
        LightType m_Type;
        LightColor m_Color;
        float m_Power, m_Range;
        SceneNodeHandle m_Node;
        AssetOperation m_Operation;
    };

    class DestroySceneNodeCommand final : public Command
    {
    public:
        DestroySceneNodeCommand(SceneHandle scene, SceneNodeHandle handle, AssetStateRef state = {}, AssetStateRef release = {})
            : m_Scene(scene), m_Handle(handle), m_State(std::move(state)), m_Operation(std::move(release), true) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                // A failed creation has no renderer object to destroy.
                if (!m_State || m_State->load(std::memory_order_acquire) == AssetState::Ready)
                    context.GetSceneManager(m_Scene).DestroyNode(m_Handle);
                if (m_State) m_State->store(AssetState::Unloaded, std::memory_order_release);
            });
        }

    private:
        SceneHandle m_Scene;
        SceneNodeHandle m_Handle;
        AssetStateRef m_State;
        AssetOperation m_Operation;
    };

    class DestroySceneItemCommand final : public Command
    {
    public:
        DestroySceneItemCommand(SceneHandle scene, SceneItemHandle handle, AssetStateRef state = {}, AssetStateRef release = {})
            : m_Scene(scene), m_Handle(handle), m_State(std::move(state)), m_Operation(std::move(release), true) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                // A failed creation has no renderer object to destroy.
                if (!m_State || m_State->load(std::memory_order_acquire) == AssetState::Ready)
                    context.GetSceneManager(m_Scene).DestroyItem(m_Handle);
                if (m_State) m_State->store(AssetState::Unloaded, std::memory_order_release);
            });
        }

    private:
        SceneHandle m_Scene;
        SceneItemHandle m_Handle;
        AssetStateRef m_State;
        AssetOperation m_Operation;
    };

    class DestroySceneCameraCommand final : public Command
    {
    public:
        DestroySceneCameraCommand(SceneHandle scene, SceneCameraHandle handle, AssetStateRef state = {}, AssetStateRef release = {})
            : m_Scene(scene), m_Handle(handle), m_State(std::move(state)), m_Operation(std::move(release), true) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                // A failed creation has no renderer object to destroy.
                if (!m_State || m_State->load(std::memory_order_acquire) == AssetState::Ready)
                    context.GetSceneManager(m_Scene).DestroyCamera(m_Handle);
                if (m_State) m_State->store(AssetState::Unloaded, std::memory_order_release);
            });
        }

    private:
        SceneHandle m_Scene;
        SceneCameraHandle m_Handle;
        AssetStateRef m_State;
        AssetOperation m_Operation;
    };

    class DestroySceneLightCommand final : public Command
    {
    public:
        DestroySceneLightCommand(SceneHandle scene, SceneLightHandle handle, AssetStateRef state = {}, AssetStateRef release = {}, std::optional<LightType> type = {})
            : m_Scene(scene), m_Handle(handle), m_State(std::move(state)), m_Type(type), m_Operation(std::move(release), true) {}

        void Execute(RenderContext& context) override
        {
            m_Operation.Execute([this, &context]
            {
                // A failed creation has no renderer object to destroy.
                if (!m_State || m_State->load(std::memory_order_acquire) == AssetState::Ready)
                {
                    auto& scene=context.GetSceneManager(m_Scene);
                    auto* light=scene.GetLight(m_Handle);
                    if (m_Type && (!light || light->GetType()!=*m_Type)) throw std::invalid_argument("Incorrect or stale light handle");
                    scene.DestroyLight(m_Handle);
                }
                if (m_State) m_State->store(AssetState::Unloaded, std::memory_order_release);
            });
        }

    private:
        SceneHandle m_Scene;
        SceneLightHandle m_Handle;
        AssetStateRef m_State;
        std::optional<LightType> m_Type;
        AssetOperation m_Operation;
    };

    class DestroySceneMeshCommand final : public Command
    {
    public:
        DestroySceneMeshCommand(SceneHandle scene, SceneItemHandle item, SceneNodeHandle node, AssetStateRef itemState = {}, AssetStateRef itemRelease = {}, AssetStateRef nodeState = {}, AssetStateRef nodeRelease = {})
            : m_Scene(scene), m_Item(item), m_Node(node), m_ItemState(std::move(itemState)), m_NodeState(std::move(nodeState)), m_ItemOperation(std::move(itemRelease), true), m_NodeOperation(std::move(nodeRelease), true) {}

        void Execute(RenderContext& context) override
        {
            m_ItemOperation.Execute([this, &context]
            {
                if (!m_ItemState || m_ItemState->load(std::memory_order_acquire) == AssetState::Ready)
                    context.GetSceneManager(m_Scene).DestroyItem(m_Item);
                if (m_ItemState) m_ItemState->store(AssetState::Unloaded, std::memory_order_release);
            });
            m_NodeOperation.Execute([this, &context]
            {
                if (!m_NodeState || m_NodeState->load(std::memory_order_acquire) == AssetState::Ready)
                    context.GetSceneManager(m_Scene).DestroyNode(m_Node);
                if (m_NodeState) m_NodeState->store(AssetState::Unloaded, std::memory_order_release);
            });
        }
    private:
        SceneHandle m_Scene;
        SceneItemHandle m_Item;
        SceneNodeHandle m_Node;
        AssetStateRef m_ItemState, m_NodeState;
        AssetOperation m_ItemOperation, m_NodeOperation;
    };

    class SetSceneNodeTransformCommand final : public Command
    {
    public:
        SetSceneNodeTransformCommand(SceneHandle scene, SceneNodeHandle node, const SceneVector3& position, const SceneVector3& scale, float w, float x, float y, float z)
            : m_Scene(scene), m_Node(node), m_Position(position), m_Scale(scale), m_W(w), m_X(x), m_Y(y), m_Z(z) {}

        void Execute(RenderContext& context) override
        {
            auto& scene = context.GetSceneManager(m_Scene);
            auto* node = scene.GetNode(m_Node);
            if (!node) throw std::runtime_error("Invalid node handle");
            node->SetPosition(m_Position.X, m_Position.Y, m_Position.Z);
            node->SetScale(m_Scale.X, m_Scale.Y, m_Scale.Z);
            node->SetOrientation(m_W, m_X, m_Y, m_Z);
        }

    private:
        SceneHandle m_Scene;
        SceneNodeHandle m_Node;
        SceneVector3 m_Position, m_Scale;
        float m_W, m_X, m_Y, m_Z;
    };

    class SetSceneCameraTransformCommand final : public Command
    {
    public:
        SetSceneCameraTransformCommand(SceneHandle scene, SceneCameraHandle camera, const CameraVector3& position, const CameraVector3& direction)
            : m_Scene(scene), m_Camera(camera), m_Position(position), m_Direction(direction) {}

        void Execute(RenderContext& context) override
        {
            auto& scene = context.GetSceneManager(m_Scene);
            auto* camera = scene.GetCamera(m_Camera);
            if (!camera) throw std::runtime_error("Unknown camera handle");
            camera->SetPosition(m_Position.X, m_Position.Y, m_Position.Z);
            camera->SetDirection(m_Direction.X, m_Direction.Y, m_Direction.Z);
        }

    private:
        SceneHandle m_Scene;
        SceneCameraHandle m_Camera;
        CameraVector3 m_Position, m_Direction;
    };

    class SetSceneLightTransformCommand final : public Command
    {
    public:
        SetSceneLightTransformCommand(SceneHandle scene, SceneLightHandle light, const LightVector3& position, const LightVector3& direction)
            : m_Scene(scene), m_Light(light), m_Position(position), m_Direction(direction) {}

        void Execute(RenderContext& context) override
        {
            auto& scene = context.GetSceneManager(m_Scene);
            auto* light = scene.GetLight(m_Light);
            if (!light) throw std::runtime_error("Unknown light handle");
            if (auto* positional = dynamic_cast<PositionalLight*>(light))
                positional->SetPosition(m_Position.X, m_Position.Y, m_Position.Z);
            if (auto* directional = dynamic_cast<DirectionalLight*>(light))
                directional->SetDirection(m_Direction.X, m_Direction.Y, m_Direction.Z);
            if (auto* spot = dynamic_cast<SpotLight*>(light))
                spot->SetDirection(m_Direction.X, m_Direction.Y, m_Direction.Z);
            if (auto* area = dynamic_cast<AreaLight*>(light)) area->SetDirection(m_Direction.X, m_Direction.Y, m_Direction.Z);
        }

    private:
        SceneHandle m_Scene;
        SceneLightHandle m_Light;
        LightVector3 m_Position, m_Direction;
    };

    class SetSceneItemMaterialCommand final : public Command
    {
    public:
        SetSceneItemMaterialCommand(SceneHandle scene, SceneItemHandle item, MaterialHandle material)
            : m_Scene(scene), m_Item(item), m_Material(material) {}

        void Execute(RenderContext& context) override
        {
            auto& scene = context.GetSceneManager(m_Scene);
            auto* item = scene.GetItem(m_Item);
            auto* material = context.GetMaterialSystem().GetMaterial(m_Material);
            if (!item || !material) throw std::runtime_error("Invalid item or material handle");
            item->SetMaterial(*material);
        }

    private:
        SceneHandle m_Scene;
        SceneItemHandle m_Item;
        MaterialHandle m_Material;
    };

    class SetSceneItemAttachmentCommand final : public Command
    {
    public:
        SetSceneItemAttachmentCommand(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item, bool attach)
            : m_Scene(scene), m_Node(node), m_Item(item), m_Attach(attach) {}
        void Execute(RenderContext& context) override
        {
            auto& scene = context.GetSceneManager(m_Scene);
            auto* node = scene.GetNode(m_Node);
            auto* item = scene.GetItem(m_Item);
            if (!node || !item) throw std::runtime_error("Invalid node or item handle");
            if (m_Attach) node->AttachItem(*item);
            else node->DetachItem(*item);
        }
    private:
        SceneHandle m_Scene;
        SceneNodeHandle m_Node;
        SceneItemHandle m_Item;
        bool m_Attach;
    };
}
