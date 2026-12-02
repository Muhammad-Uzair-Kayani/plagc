#include <plagc.h>
#include "AssetManager/AreaLightFactory.h"
#include "AssetManager/CompositorFactory.h"
#include "AssetManager/DirectionalLightFactory.h"
#include "AssetManager/PBSMaterialFactory.h"
#include "AssetManager/PointLightFactory.h"
#include "AssetManager/RenderingConfiguration.h"
#include "AssetManager/ResourceFactory.h"
#include "AssetManager/SceneFactory.h"
#include "AssetManager/SpotLightFactory.h"
#include "AssetManager/TextureFactory.h"
#include "AssetManager/UnlitMaterialFactory.h"
#include "CameraController.h"
#include "EventSystem/WindowEvent.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using namespace plagc;
    namespace fs = std::filesystem;

    std::string Setting(const char* key, const char* fallback)
    {
        const char* value = std::getenv(key);
        return value && *value ? value : fallback;
    }

    constexpr std::array<std::string_view, 29> Cases{
        "forward", "forward3d", "hdr", "ao", "ssr", "fxaa", "smaa", "msaa",
        "cinematic", "scale", "refraction", "shadows", "esm", "area", "ltc",
        "planar", "pcc-auto", "pcc-manual", "radiosity", "volume", "vct",
        "vct-field", "raster", "vct-raster", "split", "rtt", "script-outputs", "materials", "resources"
    };

    class SandboxApp final : public Application
    {
    public:
        SandboxApp()
        {
            if (std::find(Cases.begin(), Cases.end(), m_Case) == Cases.end())
                throw std::invalid_argument("Unknown PLAGC_RENDER_TEST case: " + m_Case);

            CLIENT_INFO("Rendering test: {}", m_Case);
            auto& resources = ResourceFactory::Get();
            resources.InitializeMaterialSystem("Media");
            resources.AddResourceLocation("Media/packs/DebugPack", "Sandbox.Meshes");
            m_Mesh = resources.CreateMesh("Cube_d.mesh", "Sandbox.Meshes");
            Watch("debug cube mesh", [this] { return ResourceFactory::Get().GetResourceState(m_Mesh); });
            if (UsesHDR() || NeedsFixtures())
                resources.AddResourceLocation("rendering_media/HDR", "PLAGC_HDR");

            CreateScene();
            if (NeedsFixtures()) RegisterFixtures();
            if (UsesVoxelMedia()) RegisterComputeMedia();
            if (Is("ltc")) AddOgreLocation("2.0/scripts/materials/Common", "Sandbox.Ltc");
            if (Is("esm")) {
                AddOgreLocation("2.0/scripts/materials/Common","Sandbox.Esm");
                AddOgreLocation("2.0/scripts/materials/Common/GLSL","Sandbox.Esm");
                AddOgreLocation("Compute/Tools/Any","Sandbox.Esm");
                InitialiseTestMedia("Sandbox.Esm");
            }

            ConfigureLighting();
            ConfigureFeature();
            CreateWorkspaces();

            m_LastUpdate = std::chrono::steady_clock::now();
        }

    private:
        bool Is(std::string_view name) const { return m_Case == name; }
        bool NeedsFixtures() const { return Is("script-outputs") || Is("raster") || Is("vct-raster"); }
        bool UsesVoxelMedia() const { return Is("vct") || Is("vct-field") || Is("raster") || Is("vct-raster"); }
        bool UsesHDR() const
        {
            return Is("hdr") || Is("ao") || Is("ssr") || Is("fxaa") || Is("smaa") ||
                Is("msaa") || Is("cinematic") || Is("scale") || Is("refraction") ||
                Is("split") || Is("rtt") || Is("raster") || Is("vct-raster");
        }

        void Watch(const char* label, std::function<AssetState()> state, AssetState expected=AssetState::Ready)
        {
            m_Checks.push_back({label, std::move(state), expected});
        }

        void Watch(const char* label, AssetStateRef ticket)
        {
            Watch(label, [ticket=std::move(ticket)] { return ticket->load(); });
        }

        void TrackItem(const char* label, SceneHandle scene, SceneItemHandle item)
        {
            Watch(label, [=] { return SceneFactory::Get().GetItemState(scene,item); });
        }

        void TrackWorkspace(const char* label, WorkspaceHandle workspace)
        {
            Watch(label, [=] { return CompositorFactory::Get().GetWorkspaceState(workspace); });
        }

        void TrackTexture(const char* label, TextureHandle texture)
        {
            Watch(label, [=] { return TextureFactory::Get().GetState(texture); });
        }

        void AddOgreLocation(const char* relative, const char* group)
        {
            const auto directory = m_OgreTestMedia / relative;
            if (!fs::is_directory(directory))
                throw std::runtime_error("Missing Ogre test media directory: " + directory.string());
            ResourceFactory::Get().AddResourceLocation(directory.string(), group);
        }

        void RegisterFixtures()
        {
            auto& resources=ResourceFactory::Get();
            resources.AddResourceLocation("rendering_media/SandboxTests", "Sandbox.Fixtures");
            if (Is("raster") || Is("vct-raster"))
                TrackTexture("HDR capture shaders",TextureFactory::Get().CreateLookupTexture(
                    "PLAGC_LUTIdentity.png","PLAGC_HDR"));
            if (Is("raster") || Is("vct-raster"))
                resources.AddResourceLocation("rendering_media/SandboxTests/Raster", "Sandbox.Fixtures");
            InitialiseTestMedia("Sandbox.Fixtures");
        }

        void RegisterComputeMedia()
        {
            for (const auto* dir : {"Compute/Tools","Compute/Tools/Any","Compute/Tools/GLSL",
                "Compute/Algorithms/IrradianceFields","VCT","Hlms/Pbs/Any"})
                AddOgreLocation(dir, "Sandbox.Compute");
            InitialiseTestMedia("Sandbox.Compute");
        }

        void InitialiseTestMedia(const char* group)
        {
            // File-backed loads initialize their Ogre resource group and parse its scripts.
            ResourceFactory::Get().AddResourceLocation("rendering_media/SandboxTests/Probe",group);
            TrackTexture(group,TextureFactory::Get().CreateLookupTexture("FixtureProbe.png",group));
        }

        SceneMeshHandles Place(SceneHandle scene, const char* name, MaterialHandle material,
            SceneVector3 position, SceneVector3 scale, bool shadows=true)
        {
            auto& scenes=SceneFactory::Get();
            const auto object=scenes.CreateMeshItem(scene,name,m_Mesh,material,shadows);
            scenes.SetNodeTransform(scene,object.Node,position,scale,1,0,0,0);
            TrackItem(name,scene,object.Item);
            return object;
        }

        PBSMaterialHandle Surface(const char* name, MaterialColor color, float roughness, float metalness)
        {
            auto& pbs=PBSMaterialFactory::Get();
            const auto material=pbs.CreateMaterial(name);
            Watch(name,[=] { return PBSMaterialFactory::Get().GetState(material); });
            Watch("PBS color",pbs.SetColor(material,color));
            Watch("PBS roughness",pbs.SetRoughness(material,roughness));
            Watch("PBS metalness",pbs.SetMetalness(material,metalness));
            return material;
        }

        void CreateScene()
        {
            auto& scenes=SceneFactory::Get();
            m_Scene=scenes.CreateScene("Sandbox.Rendering",11);
            Watch("main scene",[this] { return SceneFactory::Get().GetSceneState(m_Scene); });
            m_Camera=scenes.CreateCamera(m_Scene,"MainCamera",60,0.1f,80);
            Watch("main camera",[this] { return SceneFactory::Get().GetCameraState(m_Scene,m_Camera); });
            m_CameraController.Initialize(m_Scene,m_Camera,{0,3.4f,10},{0,-3.2f,-10});

            const auto floor=Surface("Sandbox.Floor",{0.36f,0.42f,0.51f,1},0.18f,Is("ssr")?0.65f:0.1f);
            m_Metal=Surface("Sandbox.Metal",{0.78f,0.65f,0.32f,1},0.15f,0.9f);
            const auto wall=Surface("Sandbox.Wall",{0.22f,0.32f,0.45f,1},0.75f,0);
            const auto marker=Surface("Sandbox.Emissive",{0.25f,0.65f,0.9f,1},0.4f,0);
            Watch("emissive PBS",PBSMaterialFactory::Get().SetEmissiveColor(marker,{2,4,7,1}));
            m_Floor=Place(m_Scene,"Floor",floor.AsMaterial(),{0,-1.3f,0},{6,0.25f,6});
            m_Wall=Place(m_Scene,"BackWall",wall.AsMaterial(),{0,1,-4.5f},{6,2,0.25f});
            m_Orbit=Place(m_Scene,"OrbitMetal",m_Metal.AsMaterial(),{2.5f,0,0},{0.65f,0.65f,0.65f},!Is("shadows"));
            Place(m_Scene,"EmissiveBar",marker.AsMaterial(),{-2,1.5f,-2.9f},{0.4f,1.2f,0.4f});
            Place(m_Scene,"ForegroundReference",wall.AsMaterial(),{-2.7f,-0.4f,3.4f},{0.4f,0.6f,0.4f});
        }

        void AddSun(SceneHandle scene, const char* name)
        {
            auto& sun=DirectionalLightFactory::Get();
            const auto light=sun.CreateLight(scene,name,{1,0.94f,0.85f},3.0f);
            Watch("directional light",[=] { return DirectionalLightFactory::Get().GetState(light); });
            Watch("sun direction",sun.SetDirection(light,-0.5f,-1,-0.5f));
            Watch("sun shadow",sun.SetCastShadows(light,true));
        }

        void ConfigureLighting()
        {
            auto& config=RenderingConfiguration::Get();
            ForwardLightingSettings forward;
            if (Is("forward3d")) {
                forward.Mode=ForwardLightingMode::Forward3D;
                forward.Width=4;
                forward.Height=4;
                forward.DepthSlices=4;
            }
            Watch("forward lighting",config.SetForwardLighting(m_Scene,forward));
            ViewAmbient(m_Scene);
            AddSun(m_Scene,"Sun");

            auto& points=PointLightFactory::Get();
            m_Point=points.CreateLight(m_Scene,"Point",{1,0.25f,0.1f},2,14);
            Watch("point position",points.SetPosition(m_Point,2.6f,2.4f,2));
            Watch("point shadows",points.SetCastShadows(m_Point,Is("shadows")));

            auto& spots=SpotLightFactory::Get();
            m_Spot=spots.CreateLight(m_Scene,"Spot",{0.20f,0.45f,1},3,18);
            Watch("spot position",spots.SetPosition(m_Spot,-3,3,1));
            Watch("spot direction",spots.SetDirection(m_Spot,0.4f,-0.9f,-0.3f));
            Watch("spot cone",spots.SetSpotlightRange(m_Spot,22,40,1));
            Watch("spot shadows",spots.SetCastShadows(m_Spot,Is("shadows")));

            if (Is("area") || Is("ltc")) {
                Watch("area-light capacity",config.SetAreaLightShading({4,static_cast<std::uint16_t>(Is("ltc")?4:0)}));
                auto& areas=AreaLightFactory::Get();
                m_Area=areas.CreateLight(m_Scene,"Area",{0.2f,0.8f,1},5,15);
                Watch("area position",areas.SetPosition(m_Area,-2,3,1));
                Watch("area direction",areas.SetDirection(m_Area,0,-1,0.1f));
                Watch("area dimensions",areas.SetSize(m_Area,3,1));
                Watch("area mode",areas.SetMode(m_Area,Is("ltc")?AreaLightMode::LTC:AreaLightMode::Approximate));
                if (Is("area")) {
                    ResourceFactory::Get().AddResourceLocation("rendering_media/HDR","Sandbox.AreaMask");
                    const auto mask=TextureFactory::Get().CreateTexture("PLAGC_LUT16.png","Sandbox.AreaMask",TextureUsage::Linear);
                    Watch("area texture mask",areas.SetTexture(m_Area,mask));
                }
            }
        }

        void ViewAmbient(SceneHandle scene)
        {
            AmbientLightProperties ambient;
            ambient.UpperColor={0.16f,0.17f,0.21f};
            ambient.LowerColor={0.07f,0.055f,0.04f};
            Watch("hemisphere ambient",RenderingConfiguration::Get().SetAmbientLight(scene,ambient));
        }

        void ConfigureFeature()
        {
            auto& config=RenderingConfiguration::Get();
            auto& pbs=PBSMaterialFactory::Get();
            if (Is("refraction")) {
                auto glass=Surface("Sandbox.Glass",{0.35f,0.62f,0.73f,1},0.15f,0);
                Watch("PBS refraction",pbs.SetRefraction(glass,0.30f,0.2f));
                const auto item=Place(m_Scene,"RefractiveBlock",glass.AsMaterial(),{0,0.2f,2.2f},{0.8f,1.0f,0.45f},false);
                Watch("refraction queue",SceneFactory::Get().SetItemRenderQueueGroup(m_Scene,item.Item,200));
            }
            if (Is("planar")) {
                Watch("planar capture configuration",config.ConfigurePlanarReflections(m_Scene,{256,1,30}));
                PlanarReflectionSettings plane;
                plane.Center={0,0.3f,-2.6f};
                plane.HalfWidth=1.4f;
                plane.HalfHeight=1.0f;
                m_Plane=config.CreatePlanarReflection(m_Scene,"MirrorPlane",plane);
                Watch("planar reflection actor",[this] { return RenderingConfiguration::Get().GetPlanarReflectionState(m_Plane); });
                const auto mirror=Place(m_Scene,"PlanarMirror",m_Metal.AsMaterial(),{0,0.3f,-2.65f},{1.4f,1,0.05f},false);
                Watch("PBS planar receiver",config.SetPlanarReceiver(m_Scene,mirror.Item,0));
            }
            if (Is("pcc-auto") || Is("pcc-manual")) {
                ReflectionSettings settings;
                settings.Resolution=64;
                settings.MaxProbes=1;
                settings.Mode=Is("pcc-manual")?ReflectionMode::Manual:ReflectionMode::Automatic;
                Watch("PCC configuration",config.ConfigureReflections(m_Scene,settings));
                ReflectionProbeSettings probe;
                probe.Position={0,0.2f,0};
                probe.InfluenceHalfSize={5,5,5};
                probe.CaptureHalfSize={6,5,6};
                m_Probe=config.CreateReflectionProbe(m_Scene,"CenterProbe",probe);
                Watch("PCC probe",[this] { return RenderingConfiguration::Get().GetReflectionProbeState(m_Probe); });
                if (Is("pcc-manual")) Watch("manual probe assignment",config.AssignMaterialReflectionProbe(m_Metal,m_Probe));
            }
            if (Is("radiosity")) Watch("instant radiosity",config.BuildInstantRadiosity(m_Scene));
            if (Is("volume")) Watch("irradiance volume",config.BuildIrradianceVolume(m_Scene));
            if (UsesVoxelMedia()) {
                IrradianceFieldSettings field;
                field.ProbesX=field.ProbesY=field.ProbesZ=2;
                field.ProbesPerFrame=2;
                field.Origin={-3,-1,-3};
                field.Size={6,5,6};
                if (Is("raster") || Is("vct-raster")) field.RasterWorkspace="Sandbox.IrradianceCapture";
                if (Is("raster")) Watch("raster irradiance field",config.BuildRasterIrradianceField(m_Scene,field));
                else {
                    VoxelConeTracingSettings voxel;
                    voxel.Items={m_Floor.Item,m_Wall.Item};
                    voxel.Resolution=32;
                    if (!Is("vct")) voxel.Field=field;
                    Watch("voxel GI build",config.BuildVoxelConeTracing(m_Scene,voxel));
                }
            }
            if (Is("materials")) ConfigureMaterialSamples();
            if (Is("resources")) ConfigureResourceSamples();
        }

        void ConfigureMaterialSamples()
        {
            auto& pbs=PBSMaterialFactory::Get();
            auto& unlit=UnlitMaterialFactory::Get();
            const auto clone=pbs.CloneMaterial(m_Metal,"Sandbox.PBSClone");
            Watch("PBS clone",[=] { return PBSMaterialFactory::Get().GetState(clone); });
            Watch("PBS clear coat",pbs.SetClearCoat(clone,0.7f,0.28f));
            AlphaTestSettings alpha;
            alpha.Compare=MaterialCompare::Greater;
            alpha.Coverage=AlphaToCoverage::MSAAOnly;
            Watch("PBS alpha state",pbs.SetAlphaTest(clone,alpha));
            Place(m_Scene,"PBSClone",clone.AsMaterial(),{-2.2f,0,0},{0.6f,0.6f,0.6f});
            m_Unlit=unlit.CreateMaterial("Sandbox.Unlit");
            Watch("unlit color",unlit.SetColor(m_Unlit,{0.22f,0.74f,0.88f,1}));
            m_MaterialSample=Place(m_Scene,"UnlitSample",m_Unlit.AsMaterial(),{0,0,0},{0.6f,0.6f,0.6f},false);
        }

        void ConfigureResourceSamples()
        {
            auto& resources=ResourceFactory::Get();
            auto& textures=TextureFactory::Get();
            auto& pbs=PBSMaterialFactory::Get();
            resources.AddResourceLocation("rendering_media/SandboxTests/Textures","Sandbox.Textures");
            m_Checker=textures.CreateTexture("Checker.png","Sandbox.Textures");
            m_Cube=textures.CreateCubemap("ColorCube.dds","Sandbox.Textures");
            m_Array=textures.CreateTextureArray("ColorArray.dds","Sandbox.Textures");
            TrackTexture("pooled texture",m_Checker);
            TrackTexture("cubemap texture",m_Cube);
            TrackTexture("texture array",m_Array);
            Watch("cubemap material binding",pbs.SetTexture(m_Metal,MaterialTexture::Reflection,m_Cube));
            Watch("pooled material binding",pbs.SetTexture(m_Metal,MaterialTexture::BaseColor,m_Checker));
        }

        PipelineConfig MakePipeline()
        {
            PipelineConfig pipeline;
            pipeline.ClearR=0.025f;
            pipeline.ClearG=0.035f;
            pipeline.ClearB=0.055f;
            pipeline.Settings.Shadows=ShadowSettings{};
            auto& shadows=*pipeline.Settings.Shadows;
            shadows.DirectionalResolution=512;
            shadows.PssmSplits=2;
            shadows.MaxPointLights=Is("shadows")?1:0;
            shadows.MaxSpotLights=Is("shadows")?1:0;
            shadows.SpotResolution=256;
            shadows.PointResolution=256;
            shadows.DirectionalExtrusionDistance=50;
            if (Is("esm")) shadows.Filter=ShadowFilter::ESM;

            if (!UsesHDR()) return pipeline;
            pipeline.HDR.emplace();
            auto& hdr=*pipeline.HDR;
            hdr.Bloom.Enabled=Is("hdr") || Is("cinematic");
            hdr.Exposure=Is("hdr")?ExposureMode::Automatic:ExposureMode::Manual;
            hdr.TemporalAdaptation=Is("hdr");
            hdr.SSAO.Enabled=Is("ao") || Is("msaa");
            hdr.SSR.Enabled=Is("ssr") || Is("msaa");
            pipeline.DepthNormalPrepass=Is("ao") || Is("ssr");
            pipeline.Refraction=Is("refraction");
            if (Is("ssr")) pipeline.SSRResolutionScale=0.5f;
            if (Is("fxaa")) hdr.AntiAliasing.Mode=AntiAliasingMode::FXAA;
            if (Is("smaa") || Is("msaa")) hdr.AntiAliasing.Mode=AntiAliasingMode::SMAA;
            if (Is("msaa")) pipeline.MSAASamples=4;
            if (Is("scale")) {
                pipeline.RenderScale=0.65f;
                hdr.Upscaling=SpatialUpscalingMode::SharpenedBicubic;
            }
            if (Is("cinematic")) {
                hdr.Cinematic.DepthOfField=true;
                hdr.Cinematic.FocusDistance=9;
                hdr.Cinematic.FocalRange=2.5f;
                hdr.Cinematic.CameraMotionBlur=true;
                hdr.Cinematic.CameraCutDistance=2;
                hdr.Cinematic.CameraCutAngleDegrees=15;
                hdr.Cinematic.Vignette=0.4f;
                hdr.Cinematic.FilmGrain=0.08f;
                hdr.Cinematic.Saturation=0.8f;
                hdr.Cinematic.ChromaticAberration=0.5f;
                hdr.Cinematic.LensDistortion=0.04f;
                hdr.Cinematic.GaussianBlurRadius=0.5f;
                hdr.Cinematic.RadialBlurStrength=0.025f;
                hdr.Cinematic.ColorLUT=TextureFactory::Get().CreateLookupTexture("PLAGC_LUT16.png","PLAGC_HDR");
                TrackTexture("cinematic LUT",hdr.Cinematic.ColorLUT);
            }
            return pipeline;
        }

        void CreateWorkspaces()
        {
            auto& compositor=CompositorFactory::Get();
            auto& scenes=SceneFactory::Get();
            auto& textures=TextureFactory::Get();

            if (Is("script-outputs")) {
                PipelineConfig script;
                script.ScriptWorkspace="Sandbox.ExternalOutputs";
                m_Pipeline=compositor.CreatePipelineDefinition("Sandbox.Pipeline",script);
                const auto primary=textures.CreateRenderTexture("Sandbox.OutputA",{256,256});
                const auto auxiliary=textures.CreateRenderTexture("Sandbox.OutputB",{256,256});
                TrackTexture("primary external channel",primary);
                TrackTexture("secondary external channel",auxiliary);
                m_Workspace=compositor.CreateWorkspaceWithOutputs(m_Pipeline,m_Scene,m_Camera,primary,{auxiliary},true);
                TrackWorkspace("scripted workspace with two external channels",m_Workspace);
                CLIENT_INFO("This case renders to two textures. Inspect them in a graphics capture.");
                return;
            }

            m_PipelineSettings=MakePipeline();
            m_Pipeline=compositor.CreatePipelineDefinition("Sandbox.Pipeline",m_PipelineSettings);
            Watch("pipeline definition",[this] { return CompositorFactory::Get().GetPipelineState(m_Pipeline); });
            const ViewportSettings viewport=Is("split")?ViewportSettings{0,0,0.5f,1}:ViewportSettings{};
            m_Workspace=compositor.CreateWorkspace(m_Pipeline,m_Scene,m_Camera,true,{},viewport);
            TrackWorkspace("main workspace",m_Workspace);

            if (Is("split") || Is("rtt")) {
                const auto second=scenes.CreateScene("Sandbox.Second",1);
                ViewAmbient(second);
                AddSun(second,"SecondSun");
                const auto marker=Surface("Sandbox.SecondMarker",{0.23f,0.82f,0.35f,1},0.34f,0);
                Place(second,"SecondCube",marker.AsMaterial(),{0,0,0},{1.1f,1.1f,1.1f});
                const auto camera=scenes.CreateCamera(second,"SecondCamera",45,0.1f,40);
                scenes.SetCameraTransform(second,camera,{3,2,5},{-3,-2,-5});
                if (Is("split")) {
                    m_Secondary=compositor.CreateWorkspace(m_Pipeline,second,camera,true,{},ViewportSettings{0.5f,0,0.5f,1});
                    auto alternate=*m_PipelineSettings.HDR;
                    alternate.ExposureEV=-1.0f;
                    alternate.Cinematic.Temperature=0.35f;
                    Watch("right viewport HDR override",compositor.SetHDRSettings(m_Secondary,alternate));
                } else {
                    const auto target=textures.CreateRenderTexture("Sandbox.Offscreen",{512,512});
                    TrackTexture("offscreen target",target);
                    m_Secondary=compositor.CreateWorkspace(m_Pipeline,second,camera,true,target);
                    auto& unlit=UnlitMaterialFactory::Get();
                    const auto screen=unlit.CreateMaterial("Sandbox.OffscreenScreen");
                    Watch("display render target",unlit.SetTextureLayer(screen,0,target));
                    Place(m_Scene,"OffscreenScreen",screen.AsMaterial(),{2.4f,0.5f,-2.8f},{1.4f,1,0.05f},false);
                }
                TrackWorkspace("secondary workspace",m_Secondary);
                Watch("explicit workspace ordering",compositor.SetWorkspaceOrder({m_Secondary,m_Workspace}));
            }
        }

        void OnUpdate() override
        {
            const auto now=std::chrono::steady_clock::now();
            const float dt=std::clamp(std::chrono::duration<float>(now-m_LastUpdate).count(),0.f,0.1f);
            m_LastUpdate=now;
            if (Is("script-outputs")) {
                PollChecks(now);
                return;
            }

            if (Is("cinematic")) {
                m_CameraTime+=dt;
                const float x=2.6f*std::sin(m_CameraTime);
                SceneFactory::Get().SetCameraTransform(m_Scene,m_Camera,{x,3.4f,10},{-x,-3.2f,-10});
            } else m_CameraController.OnUpdate(dt);

            m_OrbitAngle+=dt*0.65f;
            SceneFactory::Get().SetNodeTransform(m_Scene,m_Orbit.Node,
                {2.5f*std::cos(m_OrbitAngle),0,2.5f*std::sin(m_OrbitAngle)},
                {0.65f,0.65f,0.65f},1,0,0,0);
            PollChecks(now);
        }

        void PollChecks(std::chrono::steady_clock::time_point now)
        {
            if (!m_Checks.empty()) {
                std::erase_if(m_Checks,[&](const Check& check) {
                    const auto state=check.State();
                    if (state==check.Expected) {
                        CLIENT_INFO("READY [{}] {}",m_Case,check.Label);
                        return true;
                    }
                    if (state==AssetState::Failed || now-m_PhaseStart>std::chrono::seconds(30))
                        throw std::runtime_error(m_Case+": "+check.Label+" failed or timed out. Check the render-command error in the log.");
                    return false;
                });
                if (!m_Checks.empty()) return;
                m_NextStep=now+std::chrono::seconds(3);
            }
            if (m_Done || now<m_NextStep) return;
            m_PhaseStart=now;
            RunNextStep();
        }

        void RunNextStep()
        {
            auto& compositor=CompositorFactory::Get();
            auto& config=RenderingConfiguration::Get();
            if (m_Step++ == 0) {
                if (Is("shadows")) {
                    Watch("bind static point shadow",compositor.SetStaticShadow(m_Workspace,m_Point));
                    Watch("bind static spot shadow",compositor.SetStaticShadow(m_Workspace,m_Spot));
                } else if (Is("ssr") || Is("ao") || Is("smaa") || Is("fxaa") || Is("hdr") || Is("cinematic")) {
                    auto hdr=*m_PipelineSettings.HDR;
                    hdr.SSAO.Enabled=false;
                    hdr.SSR.Enabled=false;
                    hdr.Bloom.Enabled=false;
                    hdr.TemporalAdaptation=false;
                    hdr.Exposure=ExposureMode::Manual;
                    hdr.AntiAliasing.Mode=AntiAliasingMode::None;
                    hdr.Cinematic=CinematicSettings{};
                    Watch("disable effects at runtime",compositor.SetHDRSettings(m_Workspace,hdr));
                } else if (Is("msaa")) {
                    Watch("rebuild without MSAA",compositor.SetMSAA(m_Pipeline,1));
                } else if (Is("scale")) {
                    Watch("supersampling rebuild",compositor.SetRenderScale(m_Pipeline,1.25f));
                } else if (Is("pcc-auto") || Is("pcc-manual")) {
                    Watch("request PCC recapture",config.UpdateReflectionProbe(m_Probe));
                } else if (Is("vct") || Is("vct-field") || Is("vct-raster")) {
                    Watch("update voxel lighting",config.UpdateVoxelLighting(m_Scene));
                } else if (Is("raster")) {
                    Watch("invalidate raster field",config.InvalidateIrradianceField(m_Scene));
                } else if (Is("materials")) {
                    fs::create_directories("RenderingTestOutput");
                    Watch("export PBS material",PBSMaterialFactory::Get().SaveMaterialJSON(m_Metal,"RenderingTestOutput/PBS.json"));
                    Watch("export unlit material",UnlitMaterialFactory::Get().SaveMaterialJSON(m_Unlit,"RenderingTestOutput/Unlit.json"));
                } else if (Is("resources")) {
                    Watch("detach pooled base color",PBSMaterialFactory::Get().RemoveTexture(m_Metal,MaterialTexture::BaseColor));
                    Watch("detach reflection cubemap",PBSMaterialFactory::Get().RemoveTexture(m_Metal,MaterialTexture::Reflection));
                } else m_Done=true;
            } else if (m_Step == 2) {
                if (Is("shadows")) {
                    Watch("invalidate static shadows",compositor.InvalidateShadows(m_Workspace));
                } else if (Is("ssr") || Is("ao") || Is("smaa") || Is("fxaa") || Is("hdr") || Is("cinematic")) {
                    Watch("restore pipeline defaults",compositor.ResetHDRSettings(m_Workspace));
                    if (Is("cinematic")) Watch("reset camera history",compositor.ResetCameraHistory(m_Workspace));
                } else if (Is("msaa")) {
                    Watch("restore 4x MSAA",compositor.SetMSAA(m_Pipeline,4));
                } else if (Is("scale")) {
                    Watch("restore reduced resolution",compositor.SetRenderScale(m_Pipeline,0.65f));
                } else if (Is("raster") || Is("vct-field") || Is("vct-raster")) {
                    Watch("manual field update",config.UpdateIrradianceField(m_Scene,2));
                } else if (Is("resources")) {
                    for (const auto texture:{m_Checker,m_Cube,m_Array}) {
                        TextureFactory::Get().ReleaseTexture(texture);
                        Watch("texture reclamation",[=] { return TextureFactory::Get().GetState(texture); },AssetState::Unloaded);
                    }
                } else if (Is("materials")) {
                    ResourceFactory::Get().AddResourceLocation("RenderingTestOutput","Sandbox.MaterialRoundTrip");
                    const auto pbs=PBSMaterialFactory::Get().LoadMaterialJSON("Sandbox.PBSReloaded","PBS.json","Sandbox.MaterialRoundTrip");
                    const auto unlit=UnlitMaterialFactory::Get().LoadMaterialJSON("Sandbox.UnlitReloaded","Unlit.json","Sandbox.MaterialRoundTrip");
                    Watch("reload PBS",[=] { return PBSMaterialFactory::Get().GetState(pbs); });
                    Watch("reload unlit",[=] { return UnlitMaterialFactory::Get().GetState(unlit); });
                    SceneFactory::Get().SetMaterial(m_Scene,m_Orbit.Item,pbs);
                    SceneFactory::Get().SetMaterial(m_Scene,m_MaterialSample.Item,unlit);
                } else m_Done=true;
            } else m_Done=true;

            if (m_Done) {
                CLIENT_INFO("Rendering commands passed for {}. Inspect the frame for visual correctness.",m_Case);
                if (Setting("PLAGC_RENDER_AUTOCLOSE","0")=="1") {
                    Owner<Event> close=MakeUnique<WindowCloseRequestEvent>();
                    m_EventBus->PushEvent(std::move(close));
                }
            }
        }

        struct Check {
            const char* Label;
            std::function<AssetState()> State;
            AssetState Expected;
        };
        const std::string m_Case=Setting("PLAGC_RENDER_TEST","hdr");
        const fs::path m_OgreTestMedia=Setting("PLAGC_OGRE_TEST_MEDIA","Media");
        std::vector<Check> m_Checks;
        std::chrono::steady_clock::time_point m_PhaseStart=std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point m_LastUpdate{},m_NextStep{};
        SceneHandle m_Scene;
        SceneCameraHandle m_Camera;
        ResourceHandle m_Mesh=InvalidResource;
        SceneMeshHandles m_Floor,m_Wall,m_Orbit,m_MaterialSample;
        PBSMaterialHandle m_Metal;
        UnlitMaterialHandle m_Unlit;
        PointLightHandle m_Point;
        SpotLightHandle m_Spot;
        AreaLightHandle m_Area;
        TextureHandle m_Checker,m_Cube,m_Array;
        ReflectionProbeHandle m_Probe;
        PlanarReflectionHandle m_Plane;
        PipelineConfig m_PipelineSettings;
        PipelineHandle m_Pipeline;
        WorkspaceHandle m_Workspace,m_Secondary;
        CameraController m_CameraController;
        float m_OrbitAngle=0,m_CameraTime=0;
        int m_Step=0;
        bool m_Done=false;
    };
}

Owner<plagc::Application> plagc::CreateApplication()
{
    return MakeUnique<SandboxApp>();
}
