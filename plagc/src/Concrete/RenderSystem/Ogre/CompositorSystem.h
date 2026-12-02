#pragma once
#include "Contracts/RenderSystem/CompositorSystem.h"
#include "Core/Core.h"
#include <unordered_map>
#include <unordered_set>
#include <chrono>
#include <OgreMatrix4.h>
#include <Compositor/OgreCompositorWorkspaceListener.h>
#include <OgreVector3.h>
#include <OgreQuaternion.h>
namespace Ogre { class CompositorManager2; class CompositorWorkspace; class SceneManager; class Camera; }
namespace plagc
{
    class OgreRendererBackend;
    class OgreSceneManager;
    class OgreMaterialSystem;
    class OgrePipelineDefinition final : public PipelineDefinition
    {
    public:
        const std::string& GetName() const noexcept override { return Name; }
        const PipelineConfig& GetConfig() const noexcept override { return Config; }
    private:
        friend class OgreCompositorSystem;
        std::string Name, NativeName, ShadowName, CinematicMaterial;
        PipelineConfig Config;
        bool OwnsDefinition = true;
        std::shared_ptr<void> LUTReference;
    };
    class OgreWorkspace final : public Workspace
    {
    public:
        PipelineHandle GetPipeline() const noexcept override { return Pipeline; }
        bool IsEnabled() const override;
        bool IsValid() const override;
        TextureHandle GetRenderTarget() const noexcept override { return Target; }
        ViewportSettings GetViewport() const noexcept override { return Viewport; }
    private:
        friend class OgreCompositorSystem;
        PipelineHandle Pipeline;
        std::uint64_t Identity = 0;
        TextureHandle Target;
        std::vector<TextureHandle> ExtraOutputs;
        ViewportSettings Viewport;
        OgreSceneManager* Scene = nullptr;
        Ogre::Camera* Camera = nullptr;
        Ogre::CompositorWorkspace* Native = nullptr;
        Owner<OgrePipelineDefinition> Variant;
        std::optional<HDRSettings> HDROverride;
        std::optional<WorkspaceSettings> SettingsOverride;
        std::chrono::steady_clock::time_point LastHDRFrame{};
        std::optional<Ogre::Matrix4> PreviousViewProjection;
        std::optional<Ogre::Matrix4> PreviousProjection;
        Ogre::Vector3 PreviousPosition = Ogre::Vector3::ZERO;
        Ogre::Quaternion PreviousOrientation = Ogre::Quaternion::IDENTITY;
        // Logical local slots; native indices depend on the effective pipeline's cascade count.
        std::unordered_map<unsigned,SceneLightHandle> StaticShadows;
    };
    class OgreCompositorSystem final : public CompositorSystem, private Ogre::CompositorWorkspaceListener
    {
    public:
        explicit OgreCompositorSystem(OgreRendererBackend& backend);
        ~OgreCompositorSystem() override;
        void CreatePipeline(PipelineHandle, const std::string&, const PipelineConfig&) override;
        void UpdatePipeline(PipelineHandle, const PipelineConfig&) override;
        void DestroyPipeline(PipelineHandle) override;
        const PipelineDefinition& GetPipeline(PipelineHandle) const override;
        void CreateWorkspace(WorkspaceHandle, PipelineHandle, SceneManager&, Camera&, bool, TextureHandle, ViewportSettings) override;
        void CreateWorkspaceWithOutputs(WorkspaceHandle,PipelineHandle,SceneManager&,Camera&,bool,TextureHandle,
            ViewportSettings,const std::vector<TextureHandle>&) override;
        void DestroyWorkspace(WorkspaceHandle) override;
        const Workspace& GetWorkspace(WorkspaceHandle) const override;
        void SetWorkspaceEnabled(WorkspaceHandle, bool) override;
        void SetActiveWorkspace(WorkspaceHandle) override;
        void SetWorkspacePipeline(WorkspaceHandle, PipelineHandle) override;
        void SetWorkspaceOrder(const std::vector<WorkspaceHandle>&) override;
        void SetWorkspaceExternalOutputs(WorkspaceHandle,const std::vector<TextureHandle>&) override;
        void FinishFrame() noexcept;
        void SetWorkspaceRenderTarget(WorkspaceHandle, TextureHandle) override;
        void ValidateReflectionConfiguration(const SceneManager&) const override;
        void SetViewport(WorkspaceHandle, ViewportSettings) override;
        void ApplyWorkspaceSettings(WorkspaceHandle, const std::optional<WorkspaceSettings>&) override;
        WorkspaceSettings GetWorkspaceSettings(WorkspaceHandle) const override;
        void SetHDRSettings(WorkspaceHandle, const std::optional<HDRSettings>&) override;
        HDRSettings GetHDRSettings(WorkspaceHandle) const override;
        void SetStaticShadow(WorkspaceHandle, SceneManager&, SceneLightHandle, LocalShadowSlot) override;
        void ClearStaticShadow(WorkspaceHandle, LocalShadowSlot) override;
        void InvalidateShadows(WorkspaceHandle) override;
        void ResetCameraHistory(WorkspaceHandle) override;
        bool HasStaticShadowLight(const OgreSceneManager&, SceneLightHandle) const;
        void SetWorkspaceBindings(WorkspaceHandle, SceneManager&, Camera&) override;
        bool HasScene(const OgreSceneManager&, bool excludeLegacy = false) const;
        bool HasCamera(const Ogre::Camera*, bool excludeLegacy = false) const;
        std::uint64_t GetWindowWorkspaceRevision() const noexcept { return m_WindowWorkspaceRevision; }
        bool HasEnabledWorkspaces() const;
        void ValidateEnabledWorkspaces();
        void PrepareReflectionFrame(OgreMaterialSystem&);
        void SetLegacyScene(SceneManager&, Camera&, const WorkspaceConfig&);
        void ClearLegacyScene();
        void Clear();
    private:
        std::uint64_t m_WindowWorkspaceRevision = 0;
        OgreWorkspace& RequireWorkspace(WorkspaceHandle) const;
        OgrePipelineDefinition& RequirePipeline(PipelineHandle) const;
        Owner<OgrePipelineDefinition> BuildDefinition(const std::string& name, const PipelineConfig& config, bool privateHDR = false);
        static std::size_t NativeShadowIndex(const OgrePipelineDefinition&, LocalShadowSlot);
        static void RestoreStaticShadows(const OgreWorkspace&, const OgrePipelineDefinition&, Ogre::CompositorWorkspace&);
        void BuildShadowNode(const std::string&, const ShadowSettings&);
        static void ApplyHDRParameters(Ogre::CompositorWorkspace&, const std::string& nodeName, const HDRSettings&, float deltaSeconds = 0.f, const Ogre::Matrix4* previousViewProjection = nullptr);
        void RemoveDefinition(const OgrePipelineDefinition&);
        Ogre::CompositorWorkspace* Instantiate(const OgrePipelineDefinition&, OgreSceneManager&, Ogre::Camera*, TextureHandle, ViewportSettings,
            const std::vector<TextureHandle>& extra = {}, std::optional<int> position = {});
        void RebuildWorkspaceOrder(const std::vector<WorkspaceHandle>&);
        std::vector<WorkspaceHandle> GetExecutionOrder() const;
        const OgrePipelineDefinition& EffectiveDefinition(const OgreWorkspace&) const;
        static void ValidateCompatibility(const OgrePipelineDefinition&, const OgrePipelineDefinition&);
        void ValidateSharedState(const OgrePipelineDefinition&, WorkspaceHandle exclude = {}) const;
        void ApplySharedState(const OgrePipelineDefinition&, OgreSceneManager&);
        void CreateWorkspaceInternal(WorkspaceHandle, PipelineHandle, SceneManager&, Camera&, bool, bool legacy, TextureHandle = {}, ViewportSettings = {}, const std::vector<TextureHandle>& outputs = {});
        void Replace(WorkspaceHandle, PipelineHandle, OgreSceneManager&, Ogre::Camera*, TextureHandle);
        void ValidateOutput(const OgrePipelineDefinition&, OgreSceneManager&, Ogre::Camera*, TextureHandle, ViewportSettings, WorkspaceHandle exclude = {}) const;
        void workspacePreUpdate(Ogre::CompositorWorkspace*) override;
        void workspacePosUpdate(Ogre::CompositorWorkspace*) override;
        void passEarlyPreExecute(Ogre::CompositorPass*) override;
        void PrepareHDRFrame(OgreWorkspace&);
        void ReconfigureWorkspace(WorkspaceHandle, const std::optional<WorkspaceSettings>&, const std::optional<HDRSettings>&);
        std::optional<Ogre::Real> m_SavedAspect;
        Ogre::Camera* m_AspectCamera = nullptr;
        OgreRendererBackend& m_Backend;
        Ogre::CompositorManager2* m_Compositor;
        std::unordered_map<std::uint64_t, Owner<OgrePipelineDefinition>> m_Pipelines;
        std::unordered_map<std::uint64_t, Owner<OgreWorkspace>> m_Workspaces;
        std::unordered_set<std::uint64_t> m_UsedPipelineHandles, m_UsedWorkspaceHandles;
        // The native offscreen-before-window insertion policy is the default.
        std::vector<WorkspaceHandle> m_CreationOrder;
        std::vector<WorkspaceHandle> m_ExplicitOrder;
        bool m_OrderDirty = false;
        WorkspaceHandle m_LegacyWorkspace;
        PipelineHandle m_LegacyPipeline;
    };
}
