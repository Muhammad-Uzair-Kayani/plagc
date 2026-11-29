# PLAGC rendering API

**Client factories, render commands, renderer contracts, and Ogre-Next**

This reference follows PLAGC commit `9c9470c` and Ogre-Next 3.0 at `75643c3`. The examples use the Sandbox layout with the staged rendering fixtures. Call paths are traced from C++ source. The visual examples show object and pass relationships as diagrams.

## How to read the reference

- **Client API** is the function an application calls. Its parameters are PLAGC types from `AssetManager` and `Contracts/RenderSystem`.
- **Command** is the queue entry. A recipe can submit several entries. A reused handle or a status read may submit zero.
- **PLAGC renderer contract** names the backend-neutral method reached by `Command::Execute(RenderContext&)`. `RenderContext` resolves the resident scene, material system, compositor, or backend. Resource commands access `ResourceManager::Get()`.
- **Native Ogre work** lists the Ogre objects and calls that implement the contract. In the tables, native types use Ogre names without the `Ogre::` prefix. PLAGC wrappers have names such as `OgreSceneManager` and `OgrePBSMaterial`.

See [recording and execution](#recording-and-execution), [visual examples](#visual-examples), [factory reference](#factory-reference), and [public signatures](#public-signatures).

## Recording and execution

**Command submission and native dispatch**

```mermaid
flowchart LR
    C["Client factory<br/>Validate and reserve handle"]
    Q["RenderFrame<br/>Queue allocated Command"]
    X["Command::Execute<br/>Resolve via RenderContext"]
    R["PLAGC contract<br/>Scene, materials, compositor"]
    N["Ogre wrapper<br/>Native object and API"]
    C -->|submit| Q
    Q -->|drain| X
    X -->|dispatch| R
    R -->|backend| N
    classDef client fill:#e7eef9,stroke:#365987,color:#14243a;
    class C client;
    classDef queue fill:#fff2de,stroke:#926837,color:#14243a;
    class Q,X queue;
    classDef contract fill:#e3f2ee,stroke:#267166,color:#14243a;
    class R contract;
    classDef native fill:#eee9f9,stroke:#655090,color:#14243a;
    class N native;
```

A factory returns a handle or ticket to the client while the command waits in the frame.

`Application::Initialize()` creates the render backend and wires the client factories to the writable `RenderFrame`. Client code normally uses a factory's static `Get()`. Its public `Initialize`, `SetWriteFrame`, and `Shutdown` methods manage frame binding or request state and post no render command. Application startup handles these calls. Include the individual `AssetManager` headers named in the factory reference alongside the application's normal PLAGC headers.

In the main loop, application update, window and events lead into `World::OnUpdate()` and `OgreRenderer::OnUpdate()`. The renderer drains the queue, resolves and executes each command, and returns it to `CommandAllocator`. It validates and prepares enabled workspaces before `OgreRendererBackend::RenderFrame()` calls `Ogre::Root::renderOneFrame()`. The current `PingPongBuffer` supplies the **same RenderFrame** for read and write. Submission is deferred, with the default consumer running in the application loop.

The renderer creates `Ogre::Root`, installs the Vulkan plugin, selects its render system, and creates an Ogre render window against the GLFW Win32 window. The source backend for this revision selects Vulkan. [Application loop](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Core/Application.cpp#L130-L154) · [RenderFrame](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/PingPong/RenderFrame.cpp) · [Renderer dispatch](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/OgreRenderer.cpp#L151-L174) · [Ogre backend](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/RendererBackend.cpp#L19-L84)

### Objects, handles, and operation tickets

| Client value | Meaning | How to check it |
|---|---|---|
| `MeshHandle`, `TextureHandle` | Typed wrapper for a resource identity. `AsResource()` bridges generic APIs. | Read the typed factory's `GetState(handle)`. |
| `PBSMaterialHandle`, `UnlitMaterialHandle` | Typed datablock identity. `AsMaterial()` lets scene APIs consume it. | Read the typed material factory's `GetState(handle)`. |
| `CameraHandle` and typed light handles | Scene identity plus object identity. `GetScene()`, `AsSceneCamera()`, or `AsSceneLight()` expose the corresponding contract handles. | Read the typed factory or scene-scoped state API. |
| `SceneHandle`, `SceneNodeHandle`, `SceneItemHandle` | Identity used by scene creation and composition. Nodes and items have separate lifetimes. | Read the matching `SceneFactory` state query. |
| `PipelineHandle`, `WorkspaceHandle` | A reusable graph definition and an individual graph instance. | Read `CompositorFactory::GetPipelineState` or `GetWorkspaceState`. |
| `AssetStateRef` | Shared atomic status of one submitted operation. | Read `ticket->load()` in a later update. |

**Asset requests and release outcomes**

```mermaid
flowchart LR
    U["Unloaded"]
    R["Requested"]
    L["Loading"]
    Y["Ready"]
    F["Failed"]
    P["ReleaseRequested"]
    U -->|create| R
    R -->|execute| L
    L -->|success| Y
    L -->|error| F
    Y -->|request release| P
    P -->|released| U
    P -->|release failed| Y
    classDef neutral fill:#eef1f5,stroke:#60708a,color:#14243a;
    class U neutral;
    classDef client fill:#e7eef9,stroke:#365987,color:#14243a;
    class R client;
    classDef queue fill:#fff2de,stroke:#926837,color:#14243a;
    class L,P queue;
    classDef contract fill:#e3f2ee,stroke:#267166,color:#14243a;
    class Y contract;
    classDef warning fill:#f9e8e8,stroke:#a45256,color:#14243a;
    class F warning;
```

Creation or a tracked setter records its command outcome. Release waits for native consumers to detach.

`Requested` means the client accepted a request. `Ready` means the command completed its work. For an operation ticket, this generally means the settings or graph were applied. Displayed pixels and offscreen outputs are produced during later native rendering. Keep a ticket for setters where the outcome matters and allow the application loop to drain the frame before polling. A command error appears in the core renderer log. A client request can also throw synchronously when input, ownership, or queue allocation is invalid.

A failed release normally restores `Ready` so it can be retried once references are cleared. Destroying a pending command during shutdown sets the operation to `Failed` or restores the release state. For compatibility setters that return `void`, read the renderer log for execution-time failures. [AssetState and AssetOperation](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AssetState.h) · [Command allocator](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CommandAllocator.h)

### ECS versus renderer state

The entity helpers create ECS components and call the appropriate factory. `World::OnUpdate()` has an empty body in this revision. To move a visible item, send `SceneFactory::SetNodeTransform` with its node handle. To move a camera or light, use the matching factory setter or explicit scene transform command. `World::SetParent` writes an ECS `ParentComponent`. Use `SceneFactory::CreateNode(..., parent)` for a native node hierarchy. [ECS implementation](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/ECS/World.cpp)

## Visual examples

### A lit object from factory calls

Assume application startup has initialized the factory frame bindings. The example uses Sandbox media. `Cube_d.mesh` is staged from Ogre's debug pack.

```cpp
using namespace plagc;
auto& resources = ResourceFactory::Get();
auto& scenes = SceneFactory::Get();
auto& cameras = CameraFactory::Get();
auto& pbs = PBSMaterialFactory::Get();

resources.InitializeMaterialSystem("Media");
resources.AddResourceLocation("Media/packs/DebugPack", "DemoMeshes");
auto scene = scenes.CreateScene("Demo.Scene", 1);
auto mesh = MeshFactory::Get().CreateMesh("Cube_d.mesh", "DemoMeshes");

auto steel = pbs.CreateMaterial("Demo.Steel");
pbs.SetColor(steel, {0.80f, 0.84f, 0.90f, 1.0f});
pbs.SetMetalness(steel, 0.9f);
auto roughness = pbs.SetRoughness(steel, 0.22f);

auto cube = scenes.CreateMeshItem(scene, "Cube", mesh.AsResource(), steel.AsMaterial());
scenes.SetNodeTransform(scene, cube.Node, {0, 0, 0}, {1, 1, 1}, 1, 0, 0, 0);

auto camera = cameras.CreateCamera(scene, "Main");
cameras.SetPosition(camera, 2, 2, 6);
cameras.LookAt(camera, 0, 0, 0);
auto& lights = DirectionalLightFactory::Get();
auto sun = lights.CreateLight(scene, "Sun", {1, 1, 1}, 3.0f);
lights.SetDirection(sun, -0.5f, -1, -0.5f);
scenes.SetActiveScene(scene, camera.AsSceneCamera(), WorkspaceConfig{});
```

**An asset becomes a scene instance**

```mermaid
flowchart LR
    M["MeshHandle<br/>Cube_d.mesh"]
    P["PBSMaterialHandle<br/>Demo.Steel"]
    C["CreateSceneMeshCommand"]
    N["SceneNode<br/>position · scale · rotation"]
    I["Ogre::Item<br/>mesh plus PBS datablock"]
    M -->|mesh identity| C
    P -->|material identity| C
    C -->|create transform| N
    N -->|attachObject| I
    C -->|createItem / setDatablock| I
    classDef client fill:#e7eef9,stroke:#365987,color:#14243a;
    class M,P client;
    classDef queue fill:#fff2de,stroke:#926837,color:#14243a;
    class C queue;
    classDef contract fill:#e3f2ee,stroke:#267166,color:#14243a;
    class N contract;
    classDef native fill:#eee9f9,stroke:#655090,color:#14243a;
    class I native;
```

The node owns the spatial relationship. The item is a drawable instance of shared mesh data.

`CreateMeshItem` posts one command that resolves the mesh, creates a node and item, attaches the item, and assigns the PBS datablock. `SetNodeTransform` sends the identity quaternion in W, X, Y, Z order. The camera-taking `SetActiveScene` overload installs a window workspace. A scene-only call selects the scene handle for lookups.

For movement, post a new transform in each application update that changes the object. `CreateMeshItem` returns `Node` and `Item`. Keep `Node` for transforms and `Item` for material, visibility and queue edits. [Sandbox object placement](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/Sandbox/src/Sandbox.cpp#L152-L159) · [Scene commands](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h)

### Pipeline settings, HDR and reflection inputs

Use this block in place of the first example’s final `SetActiveScene` call. It uses the same scene and typed camera with an explicitly managed workspace. Register the HDR media before creating the definition.

```cpp
resources.AddResourceLocation("rendering_media/HDR", "PLAGC_HDR");
auto& compositor = CompositorFactory::Get();
PipelineConfig hdr;
hdr.HDR = HDRSettings{};
hdr.DepthNormalPrepass = true;
hdr.SSRResolutionScale = 0.5f;
auto pipeline = compositor.CreatePipelineDefinition("Demo.HDR", hdr);
auto window = compositor.CreateWorkspace(pipeline, camera, true);

SSRSettings ssr;
ssr.Enabled = true;
ssr.Intensity = 0.30f;
auto ssrChange = compositor.SetSSRSettings(window, ssr);
```

**Selected features in an HDR frame**

```mermaid
flowchart LR
    S["Scene passes<br/>color and depth"]
    P["Optional PBS prepass<br/>normals and roughness"]
    E["HDR effects<br/>AO · SSR · bloom · exposure"]
    T["Present<br/>tone map and AA path"]
    S -->|scene inputs| E
    P -->|material-aware SSR| E
    E -->|graded output| T
    classDef contract fill:#e3f2ee,stroke:#267166,color:#14243a;
    class S contract;
    classDef queue fill:#fff2de,stroke:#926837,color:#14243a;
    class P,E queue;
    classDef native fill:#eee9f9,stroke:#655090,color:#14243a;
    class T native;
```

The generated graph varies with the pipeline and enabled effects. This diagram shows inputs and outputs.

A pipeline owns the reusable configuration for its graph. A workspace binds a scene, camera, output and viewport to it. `SetSSRSettings` reads the workspace's effective HDR settings and writes a new SSR sub-object. Ogre receives shader constants when the existing graph fits the new settings. A change to the pass set or LUT causes a private workspace reconfiguration. Per-workspace exposure and history live with the workspace. Structural settings such as render scale and MSAA change the pipeline definition and can rebuild all dependent workspaces.

For material-aware SSR, use `DepthNormalPrepass` with single-sample HDR. The simpler SSR path uses depth. Refraction requires `Refraction = true`, single-sample HDR, and queue 200 or higher on the refractive item. It reads the copy of the opaque scene. [Pipeline validation](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Contracts/RenderSystem/PipelineDefinition.h) · [Generated HDR graph](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/HDRCompositorScript.h) · [Workspace HDR implementation](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/CompositorSystem.cpp#L807-L826)

### Render a second camera onto an in-scene screen

Assume two initialized scenes and cameras, an existing managed window workspace, a generated pipeline handle and a display item in the main scene. The producer writes a texture. The viewer samples it in the next workspace operation within the same frame.

```cpp
auto monitor = TextureFactory::Get().CreateRenderTexture("Demo.Feed", {512, 512});
auto feed = compositor.CreateWorkspace(pipeline, secondaryCamera, true, monitor);

auto& unlit = UnlitMaterialFactory::Get();
auto display = unlit.CreateMaterial("Demo.Monitor");
auto bound = unlit.SetTextureLayer(display, 0, monitor);
scenes.SetMaterial(mainScene, displayItem, display);
auto ordered = compositor.SetWorkspaceOrder({feed, window});
```

**Two workspaces share a render texture**

```mermaid
flowchart LR
    A["Second scene<br/>and camera"]
    B["Producer workspace<br/>render to texture"]
    T["512 × 512<br/>TextureHandle"]
    U["Unlit layer 0<br/>on display item"]
    W["Main workspace<br/>window output"]
    A -->|draw| B
    B -->|write first| T
    T -->|sample| U
    U -->|draw next| W
    classDef client fill:#e7eef9,stroke:#365987,color:#14243a;
    class A client;
    classDef contract fill:#e3f2ee,stroke:#267166,color:#14243a;
    class B,U contract;
    classDef queue fill:#fff2de,stroke:#926837,color:#14243a;
    class T queue;
    classDef native fill:#eee9f9,stroke:#655090,color:#14243a;
    class W native;
```

For the same-frame feed, place the producer before the workspace that draws the display item.

Order the producer before its consumer. The workspace holds a reference to the render target and the Unlit datablock binds it as layer 0. For teardown, detach the material texture, destroy the producing workspace, then release the texture after the relevant operations complete. For split-screen, use two generated HDR workspaces targeting the window with disjoint rectangles such as `{0,0,0.5f,1}` and `{0.5f,0,0.5f,1}`. `SetActiveWorkspace` is exclusive. `SetWorkspaceEnabled` supports simultaneous compatible outputs. External scripted workspaces require exclusive activation and full viewports. [Sandbox split-screen and RTT](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/Sandbox/src/Sandbox.cpp#L404-L449) · [Workspace implementation](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/CompositorSystem.cpp)

### Planar mirrors and cubemap probes

A planar actor defines the physical plane. Its tracked receiver is a PBS sub-item that samples the reflected view. PCC uses a cubemap probe and boxes to correct the reflection's apparent position. Choose the setup for the surface or volume being represented.

**Planar and cubemap reflection inputs**

```mermaid
flowchart LR
    A["Planar actor<br/>plane and half-extents"]
    B["Mirrored scene pass<br/>PlanarReflections"]
    C["Tracked PBS sub-item<br/>mirror surface"]
    D["PCC probe<br/>position and boxes"]
    E["Six cubemap faces<br/>manual mip generation"]
    F["PBS probe shading<br/>manual or clustered"]
    A -->|mirror view| B
    B -->|sample| C
    D -->|capture| E
    E -->|sample| F
    classDef client fill:#e7eef9,stroke:#365987,color:#14243a;
    class A,D client;
    classDef contract fill:#e3f2ee,stroke:#267166,color:#14243a;
    class B,E contract;
    classDef native fill:#eee9f9,stroke:#655090,color:#14243a;
    class C,F native;
```

The planar receiver consumes a camera-dependent mirrored view. A PCC probe samples a captured volume.

The snippet assumes `mirrorItem` is a scene item with a PBS datablock on sub-item zero.

```cpp
auto& rendering = RenderingConfiguration::Get();
auto capture = rendering.ConfigurePlanarReflections(scene, {256, 1, 30});
PlanarReflectionSettings plane;
plane.Center = {0, 0.3f, -2.6f};
plane.HalfWidth = 1.4f;
plane.HalfHeight = 1.0f;
auto actor = rendering.CreatePlanarReflection(scene, "Demo.Mirror", plane);
auto tracked = rendering.SetPlanarReceiver(scene, mirrorItem, 0);
```

For automatic PCC, configure `ForwardLightingMode::ForwardClustered` with nonzero `ProbesPerCell`, then configure reflections and create probes. Manual PCC additionally supports per-PBS assignments through `AssignMaterialReflectionProbe`. A probe update marks the native probe dirty for the frame lifecycle. A generated PCC definition contains six face captures and adds a mip-generation pass for manual mode. For both systems, the compositor callbacks bind scene effects to PBS before drawing. Simultaneous cameras for a single PCC-configured scene are restricted. [Sandbox mirror and probe branches](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/Sandbox/src/Sandbox.cpp#L263-L287) · [Native reflection system](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/ReflectionSystem.cpp) · [PCC script generator](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/PccCaptureScript.h)

### Choose and update scene lighting

**Indirect lighting paths into PBS**

```mermaid
flowchart LR
    D["Scene geometry<br/>and direct lights"]
    I["Instant Radiosity<br/>virtual point lights"]
    V["Irradiance volume<br/>radiosity texture"]
    X["Voxel cone tracing<br/>optional probe field"]
    F["Raster irradiance field<br/>workspace probe captures"]
    H["PBS scene shading"]
    D -->|traces| I
    I -->|bake option| V
    D -->|voxelize| X
    D -->|rasterize| F
    I -->|VPLs| H
    V -->|texture| H
    X -->|voxels / field| H
    F -->|field| H
    classDef client fill:#e7eef9,stroke:#365987,color:#14243a;
    class D client;
    classDef queue fill:#fff2de,stroke:#926837,color:#14243a;
    class I,V queue;
    classDef contract fill:#e3f2ee,stroke:#267166,color:#14243a;
    class X,F contract;
    classDef native fill:#eee9f9,stroke:#655090,color:#14243a;
    class H native;
```

PLAGC installs one GI mode per scene. VCT can carry an optional irradiance field.

Start with direct lights and ambient hemisphere settings. Instant Radiosity traces virtual point lights through Forward+. The irradiance volume converts radiosity samples into a texture. Voxel cone tracing builds geometry voxels and injects light. The raster irradiance field captures an array of probes through a preloaded workspace. VCT can include a voxel-lit or raster field through its `Field` setting. Each build replaces the scene's current GI mode. The optional field is part of the selected VCT solution.

This example uses the node-and-item pairs `floor` and `wall` from `CreateMeshItem`.

```cpp
auto& rendering = RenderingConfiguration::Get();

VoxelConeTracingSettings voxels;
voxels.Items = {floor.Item, wall.Item};
voxels.Resolution = 32;

IrradianceFieldSettings field;
field.ProbesX = field.ProbesY = field.ProbesZ = 2;
field.ProbesPerFrame = 2;
field.Origin = {-3, -1, -3};
field.Size = {6, 5, 6};
voxels.Field = field;

auto built = rendering.BuildVoxelConeTracing(scene, voxels);
```

Use `UpdateVoxelLighting` for changing illumination over the existing voxelized geometry. Request `RebuildGlobalIllumination` when the selected solution needs to rebuild from its saved settings. An irradiance field advances with explicit updates or its `ProbesPerFrame` budget while the scene renders. These GPU paths require the corresponding Ogre compute shaders to be staged. [Sandbox GI cases](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/Sandbox/src/Sandbox.cpp#L288-L304) · [Ogre GI implementation](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/GlobalIlluminationSystem.cpp)

### Read a real run

Sandbox selects a runnable case via `PLAGC_RENDER_TEST`, such as `forward`, `hdr`, `planar`, `pcc-auto`, `rtt`, `split`, `resources`, or `vct-field`. Case checks poll operation and asset states. Inspect the visible result or use a GPU capture for offscreen outputs. [Sandbox case guide](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/Sandbox/RENDERING_TESTS.md) · [Sandbox source](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/Sandbox/src/Sandbox.cpp)

## Factory reference

Each row identifies the client entry point, the queued command, the renderer contract and the native work.

### Resources and loading

The resource layer owns mesh and texture loading. File-backed requests are keyed by kind, name and group. The factory verifies that a repeated texture request agrees on type and usage. PLAGC records retired native handles to prevent stale requests from being reused.

[ResourceCommand.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h) · [ResourceManager.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/ResourceManager.cpp)

#### Generic, named resources and material recipes

[ResourceFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`InitializeMaterialSystem`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L32) | [`InitializeMaterialSystemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L14) | `RenderContext::InitializeMaterialSystem` → `Renderer::InitializeMaterialSystem` | OgreRenderer creates OgreMaterialSystem · `ArchiveManager::load`, `HlmsManager::registerHlms` | Queues startup of PBS and Unlit HLMS from the supplied media root. Queue this before creating scenes or materials. |
| [`AddResourceLocation`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L35) | [`AddResourceLocationCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L12) | `ResourceManager::AddResourceLocation` | `ResourceGroupManager::createResourceGroup` and addResourceLocation | Registers a filesystem archive in a named group. Loading can initialize the group later. The recursive flag controls archive search. |
| [`CreateMesh`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L37) | [`LoadMeshCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L30) | `ResourceManager::LoadMesh` | `ResourceGroupManager::initialiseResourceGroup` as needed · `MeshManager::load` | Returns a generic handle for a mesh asset. A live request for the same mesh and group reuses its handle. |
| [`CreateTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L38) | [`LoadTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L49) | `ResourceManager::LoadTexture` | `TextureGpuManager::createTexture` · `TextureGpu::scheduleTransitionTo`(Resident), waitForData | Loads a file into a private Ogre alias, validates the native kind, and records usage. Pooled 2D enables automatic batching. ColorSRGB requests sRGB decode and Normal selects the normal-map filter. |
| [`ReleaseResource`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L41) | [`ReleaseResourceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L81), when live | `ResourceManager::ReleaseResource` | `TextureGpuManager::destroyTexture` or `MeshManager::remove`, after guards | Retires the handle after successful release. A live workspace or native listener can block texture release. A mesh with additional native owners is rejected. |
| [`GetResourceState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L43) | None | None | None | Reads the factory request state. Unknown handle returns Unloaded. |
#### Typed mesh façade

[MeshFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/MeshFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreateMesh`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/MeshFactory.h#L16) | [`LoadMeshCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L30), via ResourceFactory | `ResourceManager::LoadMesh` | `MeshManager::load` | Returns MeshHandle for an existing mesh file. Typed façade uses the same mesh cache and handles as ResourceFactory. |
| [`ReleaseMesh`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/MeshFactory.h#L17) | [`ReleaseResourceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L81), typed as mesh | `ResourceManager::GetMesh`, ReleaseResource | `MeshManager::remove`, after native reference-count guard | Releases a live mesh handle after its items and other native owners are gone. |
| [`GetState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/MeshFactory.h#L18) | None | None | None | Reads a mesh request state through ResourceFactory with mesh type checking. |
#### Typed texture façade

[TextureFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreateTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h#L16) | [`LoadTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L49), via ResourceFactory | `ResourceManager::LoadTexture` | `TextureGpuManager::createTexture` with Type2D and AutomaticBatching | Regular surface texture. Default usage is ColorSRGB. |
| [`CreateCubemap`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h#L17) | [`LoadTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L49), via ResourceFactory | `ResourceManager::LoadTexture` | `TextureGpuManager::createTexture` with TypeCube | Six-face texture. Linear usage is the default. Suitable for a PBS reflection slot when manual probe binding is absent. |
| [`CreateTextureArray`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h#L18) | [`LoadTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L49), via ResourceFactory | `ResourceManager::LoadTexture` | `TextureGpuManager::createTexture` with Type2DArray | Standalone array. The media must decode to a native array. The Sandbox fixture uses Ogre OITD. |
| [`CreateLookupTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h#L19) | [`LoadTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L49), via ResourceFactory | `ResourceManager::LoadTexture` | `TextureGpuManager::createTexture` with Type2D · `TextureGpu::getPixelFormat` | Standalone linear lookup texture validated for LUT consumers. |
| [`CreateRenderTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h#L20) | [`CreateRenderTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L70), via ResourceFactory | `ResourceManager::CreateRenderTexture` | `TextureGpuManager::createTexture` with RenderToTexture · `TextureGpu::setResolution`, setPixelFormat, setNumMipmaps, scheduleTransitionTo, waitForData | Allocates a resident 2D render target with one mip level. Validates dimensions, format, and device texture limits. |
| [`ReleaseTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h#L21) | [`ReleaseResourceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/ResourceCommand.h#L81), typed as texture | `ResourceManager::GetTexture`, ReleaseResource | `TextureGpuManager::destroyTexture`, after reference and listener guards | Releases a live owned texture once its framebuffer, shader and material consumers have detached. |
| [`GetState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h#L22) | None | None | None | Reads the typed texture request state through ResourceFactory. |
### Materials

PBS is Ogre’s physically based shading provider. Unlit is useful for flat color and screens. A datablock collects material settings and render state. In the tables H is a material handle type and F is the captured callable. Typed setters use `MaterialSystem::GetMaterial` and check the contract type before calling F.

[MaterialCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h) · [TypedMaterialCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h) · [MaterialSystem.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/MaterialSystem.cpp) · [Material.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/Material.cpp)

#### Generic, named resources and material recipes

[ResourceFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreateMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L39) | [`CreateMaterialCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L28) | `MaterialSystem::RegisterMaterial` | `Hlms::createDatablock` on the PBS or Unlit provider | Requests a generic MaterialHandle. PBS starts with metallic workflow, roughness 0.5 and metalness 0. Unlit initializes a white color. |
| [`DestroyMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L42) | [`DestroyMaterialCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L47), when live | `MaterialSystem::DestroyMaterial` | `HlmsDatablock::getLinkedRenderables` · `Hlms::destroyDatablock` | Destroys an unreferenced material. Detach it from items and clear applicable reflection-probe assignments first. |
| [`GetMaterialState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L44) | None | None | None | Reads the generic material registry state. |
| [`SetMaterialColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L46) | [`SetMaterialColorCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L64) | `MaterialSystem::GetMaterial` → `Material::SetColor` | PBS setDiffuse or Unlit setUseColour and setColour | Sets the base color. PBS takes RGB. Unlit takes RGBA and enables color. |
| [`SetMaterialTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L48) | [`SetMaterialTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L83) | `MaterialSystem::GetMaterial` → `Material::SetTexture` · `ResourceManager::GetTexture` for handle overload | `HlmsPbsDatablock::setTexture` / `HlmsPbsBaseTextureDatablock::setTexture` · corresponding Unlit texture calls | Binds by filename or existing resource handle. Unlit generic materials accept the BaseColor slot, mapped to layer 0. |
| [`SetMaterialRoughness`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L49) | [`SetMaterialRoughnessCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L113) | `MaterialSystem::GetMaterial` → `Material::SetRoughness` | `HlmsPbsDatablock::setRoughness` | Controls PBS highlight spread. Native range is (0, 1]. |
| [`SetMaterialMetalness`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L50) | [`SetMaterialMetalnessCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L132) | `MaterialSystem::GetMaterial` → `Material::SetMetalness` | `HlmsPbsDatablock::setMetalness` | Controls metallic response in metallic workflow. Range is [0, 1]. |
| [`SetMaterialReceiveShadows`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L51) | [`SetMaterialReceiveShadowsCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L151) | `MaterialSystem::GetMaterial` → `Material::SetReceiveShadows` | `HlmsPbsDatablock::setReceiveShadows` | Controls whether a PBS surface receives shadows. |
| [`CreatePBRMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L54) | [`CreateMaterialCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L28) → zero to three [`SetMaterialTextureCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L83) → [`SetMaterialRoughnessCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L113) → [`SetMaterialMetalnessCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L132) | `MaterialSystem::RegisterMaterial` → `Material::SetTexture` / SetRoughness / SetMetalness | `Hlms::createDatablock` · `HlmsPbsDatablock::setTexture`, setRoughness, setMetalness | PBS recipe for optional base color, normal and roughness maps. Creation and setters are independent commands. Read the renderer log for setter failures. |
| [`CreateUnlitMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h#L63) | [`CreateMaterialCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L28) → [`SetMaterialColorCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/MaterialCommands.h#L64) | `MaterialSystem::RegisterMaterial` → `Material::SetColor` | `Hlms::createDatablock` · `HlmsUnlitDatablock::setUseColour` and setColour | Generic handle for a flat Unlit color. |
#### Typed material lifecycle and persistence

[PBSMaterialFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h) · [UnlitMaterialFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreateMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L20) | [`CreateTypedMaterialCommand<H>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L19) | `MaterialSystem::RegisterTypedMaterial` | `Hlms::createDatablock` | Reserves a typed handle for a PBS or Unlit datablock. H is the corresponding handle type. |
| [`CloneMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L23) | [`CloneTypedMaterialCommand<H>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L27) | `MaterialSystem::GetMaterial` → CloneTypedMaterial | `HlmsDatablock::clone` | Allocates a fresh typed handle and copies the native datablock under a new name. Clear a manual PBS probe binding first. |
| [`LoadMaterialJSON`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L21) | [`LoadTypedMaterialJSONCommand<H>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L40) | `MaterialSystem::LoadTypedMaterialJSON` | `ResourceGroupManager::openResource` · `HlmsJson::loadMaterials` | Loads one material from the matching PBS or Unlit section of native HLMS JSON. PLAGC retains state-block definitions and assigns the requested name. |
| [`SaveMaterialJSON`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L22) | [`SaveTypedMaterialJSONCommand<H>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L57) | `MaterialSystem::GetMaterial` → SaveMaterialJSON | `HlmsJson::saveMaterial` | Serializes the native datablock to the specified file. Wait for the operation ticket before consuming the file. |
| [`DestroyMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L24) | [`DestroyTypedMaterialCommand<H>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L74) | `MaterialSystem::GetMaterial` → DestroyMaterial | `HlmsDatablock::getLinkedRenderables` · `Hlms::destroyDatablock` | Validates type and references before removing the datablock and handle. |
| [`GetState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L25) | None | None | None | Reads the corresponding factory's typed lifetime state. This registry is separate from generic ResourceFactory material requests. |
#### Physically based material edits

[PBSMaterialFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`SetColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L26) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetColor` | `HlmsPbsDatablock::setDiffuse` | Sets base RGB reflectance. |
| [`SetRoughness`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L27) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetRoughness` | `HlmsPbsDatablock::setRoughness` | Tunes surface roughness in (0, 1]. |
| [`SetMetalness`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L28) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetMetalness` | `HlmsPbsDatablock::setMetalness` | Sets [0, 1] metalness in metallic workflow. |
| [`SetReceiveShadows`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L29) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetReceiveShadows` | `HlmsPbsDatablock::setReceiveShadows` | Toggles shadow reception. |
| [`SetBRDF`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L30) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetBRDF` | `HlmsPbsDatablock::setBrdf` | Selects Default, CookTorrance or BlinnPhong. Active clear coat requires Default. |
| [`SetDetailBlend`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L31) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetDetailBlend` | `HlmsPbsDatablock::setDetailMapBlendMode` | Sets the blend mode of a PBS detail layer. |
| [`SetWorkflow`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L32) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetWorkflow` | `HlmsPbsDatablock::setWorkflow` | Chooses metallic, specular or specular-as-Fresnel interpretation of inputs. |
| [`SetSpecularColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L33) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetSpecularColor` | `HlmsPbsDatablock::setSpecular` | Sets specular RGB. |
| [`SetEmissiveColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L34) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetEmissiveColor` | `HlmsPbsDatablock::setEmissive` | Sets self-emission RGB. Bright output can feed HDR bloom. |
| [`SetNormalMapStrength`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L35) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetNormalMapStrength` | `HlmsPbsDatablock::setNormalMapWeight` | Scales normal-map influence. |
| [`SetClearCoat`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L36) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetClearCoat` | `HlmsPbsDatablock::setClearCoatRoughness` and setClearCoat, when supported | Controls a second specular lobe. Positive weight requires the native feature and the Default BRDF. |
| [`SetRefraction`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L37) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetRefraction` | `HlmsPbsDatablock::setRefractionStrength`, setTransparency(Refractive) | Selects refractive shading. A single-sample HDR pipeline with refraction enabled and an item queue of 200 or later supplies the opaque background. |
| [`SetTransparency`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L38) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetTransparency` | `HlmsPbsDatablock::setTransparency` | Opaque, Transparent or Fade. Opaque uses native None and forces opacity 1. |
| [`SetTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L40) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `ResourceManager::GetTexture` → `PBSMaterial::SetTexture` | `HlmsPbsBaseTextureDatablock::setTexture` | Resolves the resource handle. Surface slots require pooled 2D or 2D arrays. Reflection needs a cubemap and no manual probe. TextureHandle overload first checks the requested kind. |
| [`SetRasterSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L41) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetRasterSettings` | `HlmsDatablock::setMacroblock` | Maps depth test/write and comparison, culling, polygon mode and depth bias. |
| [`SetBlend`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L42) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetBlend` | `HlmsDatablock::setBlendblock` | Selects draw blending. |
| [`SetAlphaTest`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L43) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetAlphaTest` | `HlmsDatablock::setAlphaTest`, setAlphaTestThreshold, setBlendblock · setAlphaHashing where available | Sets cutout compare and threshold, caster-only behavior, and coverage or hashing capabilities. |
| [`SetFresnel`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L44) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetFresnel` | `HlmsPbsDatablock::setFresnel` | Sets specular Fresnel RGB and the separate-channel flag. Requires a specular workflow. |
| [`SetTwoSidedLighting`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L45) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetTwoSidedLighting` | `HlmsPbsDatablock::setTwoSidedLighting` | Controls shading on both faces, independently of raster culling. |
| [`SetEmissiveAsLightmap`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L46) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetEmissiveAsLightmap` | `HlmsPbsDatablock::setUseEmissiveAsLightmap` | Alters how PBS interprets emissive input. |
| [`SetDetailMapSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L47) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetDetailMapSettings` | `HlmsPbsDatablock::setDetailMapWeight`, setDetailNormalWeight, setDetailMapOffsetScale | Sets detail amount, detail-normal amount and UV offset/scale. |
| [`RemoveTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L48) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::RemoveTexture` | `HlmsPbsBaseTextureDatablock::setTexture` with nullptr | Removes a binding. Clear an assigned probe before unbinding its reflection slot. |
| [`SetTextureUVSource`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L49) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetTextureUVSource` | `HlmsPbsDatablock::setTextureUvSource` | Selects UV stream 0–7 for a non-reflection slot. |
| [`SetSampler`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h#L50) | [`ConfigureTypedMaterialCommand<PBSMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `PBSMaterial::SetSampler` | `HlmsPbsBaseTextureDatablock::setSamplerblock` | Sets addressing, filtering and anisotropy for the indicated slot. |
#### Unlit material edits

[UnlitMaterialFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`SetColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L26) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetColor` | `HlmsUnlitDatablock::setUseColour`, setColour | Enables and sets RGBA color. |
| [`SetLayerBlend`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L27) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetLayerBlend` | `HlmsUnlitDatablock::setBlendMode` | Selects how a texture layer combines with preceding layers. |
| [`SetUseColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L28) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetUseColor` | `HlmsUnlitDatablock::setUseColour` | Enables or disables color contribution. |
| [`SetTextureLayer`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L30) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `ResourceManager::GetTexture` → `UnlitMaterial::SetTextureLayer` | `HlmsUnlitBaseTextureDatablock::setTexture` | Binds a ready resource to layer 0–15. Overloads accept ResourceHandle or TextureHandle. |
| [`SetRasterSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L31) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetRasterSettings` | `HlmsDatablock::setMacroblock` | Configures culling, depth and polygon state. |
| [`SetBlend`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L32) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetBlend` | `HlmsDatablock::setBlendblock` | Configures framebuffer blending. |
| [`SetAlphaTest`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L33) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetAlphaTest` | `HlmsDatablock::setAlphaTest`, setAlphaTestThreshold, setBlendblock · setAlphaHashing where available | Sets cutout, threshold and alpha coverage settings. |
| [`RemoveTextureLayer`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L34) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::RemoveTextureLayer` | `HlmsUnlitBaseTextureDatablock::setTexture` with nullptr | Clears a texture layer binding. |
| [`SetLayerUVSource`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L35) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetLayerUVSource` | `HlmsUnlitDatablock::setTextureUvSource` | Selects UV stream 0–7 for one layer. |
| [`SetLayerUVTransform`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L36) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetLayerUVTransform` | `HlmsUnlitDatablock::setEnableAnimationMatrix`, setAnimationMatrix | Applies the layer's UV scale and translation matrix. |
| [`SetLayerSampler`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h#L37) | [`ConfigureTypedMaterialCommand<UnlitMaterialHandle, F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedMaterialCommands.h#L82) | `UnlitMaterial::SetLayerSampler` | `HlmsUnlitBaseTextureDatablock::setSamplerblock` | Applies a per-layer sampler. |
### Scenes, nodes and items

The scene manager owns scene objects. The node supplies spatial state, and the item instances a mesh. CreateMeshItem sets up a node and item with separate status and rolls them back if setup fails. ConfigureItemCommand resolves the item inside the requested scene before running its edit.

[SceneCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h) · [TypedSceneCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h) · [OgreRenderer.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/OgreRenderer.cpp) · [SceneManager.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/SceneManager.cpp) · [SceneNode.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/SceneNode.cpp) · [Item.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/Item.cpp)

#### Scene lifecycle, hierarchy and drawable instances

[SceneFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreateScene`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L37) | [`CreateSceneCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L14) | `RenderContext::CreateScene` → `Renderer::CreateScene` | `Root::createSceneManager` | Creates a renderer-owned scene with its own node, item, camera and light registries. Initialize the material system first. |
| [`DestroyScene`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L38) | [`DestroySceneCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L32) | `RenderContext::DestroyScene` → `Renderer::DestroyScene` | `Root::destroySceneManager` when the wrapper is erased | Drops a scene, its native objects and owned effects. Explicit workspace references must be removed first. |
| [`SetActiveScene`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L81) | [`SetActiveSceneCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L48) | `RenderContext::SetActiveScene` → `Renderer::SetActiveScene` or SetScene | Camera overloads eventually call `CompositorManager2::addWorkspace` through SetLegacyScene | Scene-only overload selects a scene handle. Name and camera-handle overloads resolve the camera and create the legacy window workspace from WorkspaceConfig. |
| [`GetSceneState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L41) | None | None | None | Reads the scene request state. |
| [`CreateNode`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L43) | [`CreateSceneNodeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L71) | `SceneManager::CreateNode` | `SceneManager::getRootSceneNode` · `SceneNode::createChildSceneNode` | Creates a transform node under the root or a supplied parent in the same scene. |
| [`CreateItem`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L72) | [`CreateSceneItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L93) | `ResourceManager::GetMesh` → `SceneManager::CreateItem` · optional `SceneNode::AttachItem` and `Item::SetMaterial` · `Item::SetCastShadows` | `SceneManager::createItem` · `SceneNode::attachObject` · `Item::setDatablock`, setCastShadows | Creates a mesh instance. The MeshHandle overload unwraps the same resource ID. A standalone item needs attachment for normal scene rendering. |
| [`CreateMeshItem`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L46) | [`CreateSceneMeshCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L135) | `ResourceManager::GetMesh` → `SceneManager::CreateNode` and CreateItem → `SceneNode::AttachItem` → `Item::SetMaterial` and SetCastShadows | `SceneNode::createChildSceneNode` · `SceneManager::createItem` · `SceneNode::attachObject` · `Item::setDatablock`, setCastShadows | One command for a paired node and item, with both handles returned. It rolls back native objects if setup fails. |
| [`CreateCamera`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L47) | [`CreateSceneCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L184) | `SceneManager::CreateCamera` → `Camera::SetPerspective` and SetAutoAspectRatio | `SceneManager::createCamera` · `Camera::setProjectionType`, setFOVy, setNearClipDistance, setFarClipDistance, setAutoAspectRatio | Creates a camera with an initial perspective in degrees and auto aspect. |
| [`CreatePointLight`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L48), [`CreateDirectionalLight`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L49), [`CreateSpotLight`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L50) | [`CreateSceneLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L215) | `SceneManager::CreatePointLight` / CreateDirectionalLight / CreateSpotLight · `Light::SetDiffuseColor`, SetSpecularColor, SetPowerScale · `PositionalLight::SetAttenuation` when applicable | `SceneManager::createLight` · `SceneNode::attachObject` · `Light::setType`, setDiffuseColour, setSpecularColour, setPowerScale, setAttenuation | Creates a light of the requested type with a private transform node. Positional variants initialize attenuation with the supplied range. |
| [`DestroyNode`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L52) | [`DestroySceneNodeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L259) | `SceneManager::DestroyNode` | `SceneManager::destroySceneNode` | Removes a node after its child nodes and attached objects are gone. |
| [`DestroyItem`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L53) | [`DestroySceneItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L283) | `SceneManager::DestroyItem` | `SceneManager::destroyItem` | Removes a mesh instance. The wrapper checks GI dependencies and detaches tracked planar receivers. |
| [`DestroyMesh`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L54) | [`DestroySceneMeshCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L361) | `SceneManager::DestroyItem` then DestroyNode | `SceneManager::destroyItem` then destroySceneNode | Tears down an item and its node, without releasing their shared mesh resource. |
| [`DestroyCamera`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L55) | [`DestroySceneCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L307) | `SceneManager::DestroyCamera` | `SceneManager::destroyCamera` | Removes a camera after workspace references have been released. |
| [`DestroyLight`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L56) | [`DestroySceneLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L331) | `SceneManager::DestroyLight` | `SceneManager::destroyLight` and destroySceneNode | Removes a light and its transform. Clear static shadow bindings first. |
| [`SetNodeTransform`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L58) | [`SetSceneNodeTransformCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L390) | `SceneManager::GetNode` → `SceneNode::SetPosition`, SetScale, SetOrientation | `SceneNode::setPosition`, setScale, setOrientation | Applies position, scale and normalized quaternion in W, X, Y, Z order. |
| [`SetCameraTransform`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L59) | [`SetSceneCameraTransformCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L413) | `SceneManager::GetCamera` → `Camera::SetPosition`, SetDirection | `Camera::setPosition`, setDirection | Updates position and view direction in one command. |
| [`SetLightTransform`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L60) | [`SetSceneLightTransformCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L434) | `SceneManager::GetLight` → `PositionalLight::SetPosition` and type-specific SetDirection | `SceneNode::setPosition` · `Light::setDirection` | Updates position for point, spot and area lights and direction for directional, spot and area lights. |
| [`SetMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L63) | [`SetSceneItemMaterialCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L460) | `SceneManager::GetItem` + `MaterialSystem::GetMaterial` → `Item::SetMaterial` | `Item::setDatablock` | Rebinds the item as a whole. PBSMaterialHandle and UnlitMaterialHandle overloads unwrap the material handle. |
| [`SetSubMaterial`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L64) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `MaterialSystem::GetMaterial` → `Item::SetSubMaterial` | `Item::getSubItem` · `SubItem::setDatablock` | Replaces the datablock on one sub-item by index. |
| [`SetItemCastShadows`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L65) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `Item::SetCastShadows` | `Item::setCastShadows` | Toggles shadow casting by the mesh instance. |
| [`SetItemVisible`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L66) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `Item::SetVisible` | `Item::setVisible` | Toggles scene visibility. |
| [`SetItemVisibilityFlags`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L67) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `Item::SetVisibilityFlags` | `Item::setVisibilityFlags` | Sets bits evaluated against scene pass visibility masks. |
| [`SetItemLightMask`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L68) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `Item::SetLightMask` | `Item::setLightMask` | Sets the renderable's light mask. Effective filtering depends on Ogre and pipeline configuration. |
| [`SetItemRenderQueueGroup`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L69) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `Item::SetRenderQueueGroup` | `Item::setRenderQueueGroup` | Selects the render queue. Queue 200 or later is used for the refraction pass. |
| [`SetItemRenderQueueSubGroup`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L70) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `Item::SetRenderQueueSubGroup` | `SubItem::setRenderQueueSubGroup` on each sub-item | Sets finer queue ordering within the group. |
| [`SetItemRenderingDistance`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L71) | [`ConfigureItemCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L37) | `Item::SetRenderingDistance` | `Item::setRenderingDistance` | Sets the distance-culling limit. |
| [`AttachItem`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L75), [`DetachItem`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L76) | [`SetSceneItemAttachmentCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L481) | `SceneManager::GetNode` and GetItem → `SceneNode::AttachItem` / DetachItem | `SceneNode::attachObject` / detachObject | Connects or disconnects an item and its transform node within one scene. |
| [`GetNodeState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L77), [`GetItemState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L78), [`GetCameraState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L79), [`GetLightState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h#L80) | None | None | None | Reads scene-scoped request state. Unknown or stale objects report Unloaded. |
### Cameras and lights

ConfigureCameraCommand resolves `SceneManager::GetCamera`. ConfigureLightCommand resolves `SceneManager::GetLight` and checks LightType before calling the captured operation. The exact types that offer the operation are listed in each table.

[SceneCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h) · [TypedSceneCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h) · [Camera.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/Camera.cpp) · [Light.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/Light.cpp)

#### Typed camera operations

[CameraFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreateCamera`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L19) | [`CreateSceneCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L184), via SceneFactory | `SceneManager::CreateCamera` → `Camera::SetPerspective` and SetAutoAspectRatio | `SceneManager::createCamera` · `Camera::setProjectionType`, setFOVy, setNearClipDistance, setFarClipDistance, setAutoAspectRatio | Returns CameraHandle carrying its scene and camera ID. Defaults are 60 degrees, 0.1 near and 1000 far. |
| [`DestroyCamera`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L20) | [`DestroySceneCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L307), via SceneFactory | `SceneManager::DestroyCamera` | `SceneManager::destroyCamera` | Tears down the scene camera after workspace release. |
| [`GetState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L21) | None | None | None | Looks up the camera request using the typed handle's scene and camera IDs. |
| [`SetPosition`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L22) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::SetPosition` | `Camera::setPosition` | Sets world-space position. |
| [`Move`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L23) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::Move` | `Camera::move` | Translates along world axes. |
| [`MoveRelative`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L24) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::MoveRelative` | `Camera::moveRelative` | Translates along the camera's local axes. |
| [`LookAt`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L25) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::LookAt` | `Camera::lookAt` | Aims at a world-space point. |
| [`SetDirection`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L26) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::SetDirection` | `Camera::setDirection` | Aims along a direction vector. |
| [`Yaw`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L27) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::Yaw` | `Camera::yaw` | Converts degrees to radians and rotates about yaw. |
| [`Pitch`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L28) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::Pitch` | `Camera::pitch` | Converts degrees to radians and rotates about pitch. |
| [`SetPerspective`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L29) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::SetPerspective` | `Camera::setProjectionType`, setAutoAspectRatio, setFOVy, setAspectRatio, setNearClipDistance, setFarClipDistance | Sets perspective fields and disables auto aspect for the explicitly specified aspect. |
| [`SetOrthographic`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L30) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::SetOrthographic` | `Camera::setProjectionType`, setAutoAspectRatio, setOrthoWindow, setNearClipDistance, setFarClipDistance | Sets an orthographic projection and size. |
| [`SetAspectRatio`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L31) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::SetAspectRatio` | `Camera::setAutoAspectRatio`, setAspectRatio | Uses a manual width-to-height ratio. |
| [`SetAutoAspectRatio`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h#L32) | [`ConfigureCameraCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L9) | `Camera::SetAutoAspectRatio` | `Camera::setAutoAspectRatio` | Enables automatic aspect shaping. Managed workspaces can adjust aspect for each viewport while drawing. |
#### Operations shared by all four light factories

[DirectionalLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h) · [PointLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PointLightFactory.h) · [SpotLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SpotLightFactory.h) · [AreaLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreateLight`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L19) | [`CreateSceneLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L215), via SceneFactory | `SceneManager::CreateDirectionalLight` / CreatePointLight / CreateSpotLight / CreateAreaLight → light color, power and attenuation methods | `SceneManager::createLight` · `SceneNode::createChildSceneNode`, attachObject · `Light::setType`, setDiffuseColour, setSpecularColour, setPowerScale, setAttenuation | Returns a typed light handle that includes its scene. Area starts in Approximate mode and disables shadow maps. |
| [`DestroyLight`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L20) | [`DestroySceneLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/SceneCommands.h#L331), typed via SceneFactory | `SceneManager::GetLight` → DestroyLight | `SceneManager::destroyLight` and destroySceneNode | Checks light type and releases its private node. A workspace's static shadow slot can block destruction. |
| [`GetState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L21) | None | None | None | Reads scene and type-checked lifetime state. |
| [`SetDiffuseColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L22) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetDiffuseColor` | `Light::setDiffuseColour` | Sets direct diffuse RGB. |
| [`SetSpecularColor`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L23) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetSpecularColor` | `Light::setSpecularColour` | Sets specular RGB. |
| [`SetPowerScale`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L24) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetPowerScale` | `Light::setPowerScale` | Changes light intensity. |
| [`SetVisible`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L25) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetVisible` | `Light::setVisible` | Toggles the light's contribution through visibility. |
| [`SetCastShadows`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L26) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetCastShadows` | `Light::setCastShadows` | Controls shadow eligibility. Area lights reject true. |
| [`SetLightMask`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L27) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetLightMask` | `Light::setLightMask` | Sets mask bits for light/renderable filtering. |
| [`SetVisibilityFlags`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L28) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetVisibilityFlags` | `Light::setVisibilityFlags` | Sets visibility flags for pass masking. |
| [`SetShadowSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L29) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `Light::SetShadowSettings` | `Light::setShadowFarDistance`, setShadowNearClipDistance, setShadowFarClipDistance | Sets per-light shadow range and clip overrides. Workspace settings still control allocation and filtering. |
#### Positional light operations

[PointLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PointLightFactory.h) · [SpotLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SpotLightFactory.h) · [AreaLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`SetPosition`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PointLightFactory.h#L30) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `PositionalLight::SetPosition` | `SceneNode::setPosition` | Moves the light through its native transform node. |
| [`SetAttenuation`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PointLightFactory.h#L31) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `PositionalLight::SetAttenuation` | `Light::setAttenuation` | Sets range and constant, linear, quadratic falloff coefficients. |
| [`SetAttenuationByRadius`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PointLightFactory.h#L32) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `PositionalLight::SetAttenuationByRadius` | `Light::setAttenuationBasedOnRadius` | Lets Ogre derive attenuation from radius and a threshold in (0, 1). |
#### Directed light operations

[DirectionalLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h) · [SpotLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SpotLightFactory.h) · [AreaLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`SetDirection`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h#L30) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | DirectionalLight / SpotLight / `AreaLight::SetDirection` | `Light::setDirection` | Validates and normalizes the supplied direction. |
#### Spot cone

[SpotLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SpotLightFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`SetSpotlightRange`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SpotLightFactory.h#L34) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `SpotLight::SetSpotlightRange` | `Light::setSpotlightRange` | Sets inner and outer cone angles in degrees plus falloff. |
#### Rectangular emitter

[AreaLightFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`SetSize`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h#L35) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `AreaLight::SetSize` | `Light::setRectSize` | Sets rectangular emitter width and height. |
| [`SetDoubleSided`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h#L36) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `AreaLight::SetDoubleSided` | `Light::setDoubleSided` | Allows both faces to emit. |
| [`SetMode`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h#L37) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `AreaLight::SetMode` | `HlmsPbs::loadLtcMatrix` when needed · `Light::setType`, setCastShadows | Switches between Approximate and LTC. Clear the texture mask before selecting LTC. |
| [`SetTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h#L38) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `ResourceManager::GetTexture` → `AreaLight::SetTexture` | `HlmsPbs::setAreaLightMasks` · `Light::setTexture` | Binds a mask to an approximate area light, checking native batching and the shared mask pool. |
| [`ClearTexture`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h#L39) | [`ConfigureLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/TypedSceneCommands.h#L23) | `AreaLight::SetTexture`(nullptr) | `Light::setTexture`(nullptr) · `HlmsPbs::setAreaLightMasks` when the shared pool is no longer referenced | Detaches the mask and releases its shared pool binding as appropriate. |
### Pipelines, workspaces and post-processing

CompositorSystem is the renderer contract. Its Ogre implementation owns generated definitions and workspace instances. Basic and HDR workspaces can coexist when outputs are compatible. Scripted definitions supply their own passes and support external channels under exclusive activation. For generated graphs with shadows, OgreCompositorSystem builds a shadow node with `ShadowNodeHelper::createShadowNodeWithSettings`. During workspace updates it applies HLMS filtering and `SceneManager::setShadowDirectionalLightExtrusionDistance`.

[CompositorCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h) · [CompositorSystem.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/CompositorSystem.cpp) · [HDRCompositorScript.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/HDRCompositorScript.h)

#### Pass graphs, instances and output controls

[CompositorFactory.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`CreatePipelineDefinition`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L23) | [`CreatePipelineCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L12) | `CompositorSystem::CreatePipeline` | `CompositorManager2::addNodeDefinition` and addWorkspaceDefinition, or `ScriptCompilerManager::parseScript` · external mode looks up an existing definition | Creates configuration for a reusable pass graph. Basic graphs are generated through native definitions. HDR graphs are generated and parsed. ScriptWorkspace borrows an existing definition. |
| [`UpdatePipelineDefinition`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L24) | [`UpdatePipelineCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L22) | `CompositorSystem::UpdatePipeline` | CompositorManager2 definition and workspace creation/removal · `CompositorWorkspace::setEnabled` | Rebuilds a pipeline and prepares replacements for dependent workspaces before swapping them. |
| [`DestroyPipelineDefinition`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L25) | [`DestroyPipelineCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L31) | `CompositorSystem::DestroyPipeline` | `CompositorManager2::removeWorkspaceDefinition`, removeNodeDefinition and removeShadowNodeDefinition for owned definitions | Removes the definition after its workspaces are destroyed. Borrowed script definitions remain under Ogre resource management. |
| [`CreateWorkspace`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L27) | [`CreateWorkspaceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L40) | `SceneManager::GetCamera` → `CompositorSystem::CreateWorkspace` | `CompositorManager2::addWorkspace` · `CompositorWorkspace::setViewportModifier`, addListener, setEnabled | Binds a scene and camera to the window or a render texture, default disabled. CameraHandle overload extracts both IDs. |
| [`CreateWorkspaceWithOutputs`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L28) | [`CreateWorkspaceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L40), external channels | `SceneManager::GetCamera` → `CompositorSystem::CreateWorkspaceWithOutputs` | `CompositorManager2::addWorkspace` with CompositorChannelVec | Binds a primary render texture and additional channels to a loaded script that declares the corresponding external connections. |
| [`DestroyWorkspace`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L30) | [`DestroyWorkspaceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L60) | `CompositorSystem::DestroyWorkspace` | `CompositorManager2::removeWorkspace` | Removes the instance, releases its output references, and disposes of owned variants. |
| [`GetPipelineState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L31), [`GetWorkspaceState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L32) | None | None | None | Reads the respective factory lifetime status. |
| [`SetActiveWorkspace`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L33) | [`ConfigureWorkspaceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L70) (Activate) | `CompositorSystem::SetActiveWorkspace` | `CompositorWorkspace::setEnabled` on managed workspaces | Activates one workspace exclusively and disables the rest. |
| [`SetWorkspaceEnabled`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L34) | [`ConfigureWorkspaceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L70) (Enable) | `CompositorSystem::SetWorkspaceEnabled` | `CompositorWorkspace::setEnabled` | Toggles one workspace after checking compatibility with other enabled workspaces. |
| [`SetWorkspaceOrder`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L35) | [`WorkspaceOrderCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L103) | `CompositorSystem::SetWorkspaceOrder` | `CompositorManager2::addWorkspace` at ordered positions, removeWorkspace · `CompositorWorkspace::setEnabled` | Changes execution order. Unlisted workspaces are appended in the engine's fallback order. Place a producer before a workspace sampling its output. |
| [`SetWorkspaceExternalOutputs`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L36) | [`WorkspaceExternalOutputsCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L114) | `CompositorSystem::SetWorkspaceExternalOutputs` | `CompositorManager2::addWorkspace` with a new channel vector, removeWorkspace | Recreates a scripted workspace with new external outputs and adjusts references to the render textures. |
| [`SetWorkspaceRenderTarget`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L37) | [`WorkspaceOutputCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L96) | `CompositorSystem::SetWorkspaceRenderTarget` | `CompositorManager2::addWorkspace`, removeWorkspace | Rebinds the primary target. Empty TextureHandle selects the render window. |
| [`SetViewport`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L38) | [`WorkspaceViewportCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L126) | `CompositorSystem::SetViewport` | `CompositorWorkspace::setViewportModifier`, setViewportModifierMask | Sets the normalized left, top, width, and height. Shared output requires disjoint HDR viewports. |
| [`ApplyWorkspaceSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L39), [`ResetWorkspaceSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L40) | [`WorkspaceSettingsCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L133) | `CompositorSystem::ApplyWorkspaceSettings`, with settings or nullopt | `CompositorManager2::addWorkspace`, removeWorkspace and per-variant definition operations | Applies or removes workspace-local clear, scene-pass and shadow settings for a generated pipeline. |
| [`SetStaticShadow`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L42) | [`WorkspaceShadowCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L144) (Bind) | `CompositorSystem::SetStaticShadow` | `CompositorWorkspace::findShadowNode` · `CompositorShadowNode::setLightFixedToShadowMap`, setStaticShadowMapDirty | Pins a same-scene point or spot light to its configured local shadow slot. The light must cast shadows. |
| [`ClearStaticShadow`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L43) | [`WorkspaceShadowCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L144) (Clear) | `CompositorSystem::ClearStaticShadow` | `CompositorShadowNode::setLightFixedToShadowMap` with nullptr | Removes the fixed light from its slot, permitting teardown. |
| [`InvalidateShadows`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L44) | [`WorkspaceShadowCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L144) (Invalidate) | `CompositorSystem::InvalidateShadows` | `CompositorShadowNode::setStaticShadowMapDirty` | Marks managed static shadow maps for regeneration. |
| [`ResetCameraHistory`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L45) | [`WorkspaceShadowCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L144) (ResetHistory) | `CompositorSystem::ResetCameraHistory` | None during the command. A later workspace callback reads Camera matrices. | Clears the workspace's saved projection and view-projection to prevent stale motion blur. |
| [`SetHDRSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L46), [`ResetHDRSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L47) | [`WorkspaceHDRCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L162) | `CompositorSystem::SetHDRSettings`, with settings or nullopt | `GpuProgramParameters::setNamedConstant`, or definition/workspace replacement if the pass set or LUT changes | Applies an override to an HDR workspace or returns to pipeline defaults. |
| [`SetSSAOSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L48) | [`WorkspaceSSAOCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L173) | `CompositorSystem::GetHDRSettings` → SetHDRSettings | Shader named constants, or the generated HDR graph changes | Sets screen-space ambient occlusion. Resolution scale lives in PipelineConfig. |
| [`SetSSRSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L49) | [`WorkspaceSSRCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L187) | `CompositorSystem::GetHDRSettings` → SetHDRSettings | Shader named constants, or the generated HDR graph changes | Sets screen-space reflections. A configured PBS depth/normal prepass supplies material-aware input. |
| [`SetAntiAliasing`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L50) | [`WorkspaceAACommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L201) | `CompositorSystem::GetHDRSettings` → SetHDRSettings | HDR compositor shader passes for FXAA or SMAA | Selects post-process anti-aliasing. Scene sample count is a separate pipeline setting. |
| [`SetCinematicSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L51) | [`WorkspaceCinematicCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L215) | `CompositorSystem::GetHDRSettings` → SetHDRSettings | `GpuProgramParameters::setNamedConstant` · `TextureUnitState::_setTexturePtr` for a supplied LUT | Applies motion blur, depth of field, grading and lens effects through the workspace's settings and pass selection. |
| [`SetRenderScale`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L52) | [`PipelineRenderScaleCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L229) | `CompositorSystem::GetPipeline` → UpdatePipeline when changed | Rebuilds native definitions and affected workspaces with new internal texture dimensions | Sets HDR scene resolution relative to the final output, 0.5–2.0. |
| [`SetMSAA`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L53) | [`PipelineMSAACommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L245) | `CompositorSystem::GetPipeline` → UpdatePipeline when changed | Rebuilds native HDR multisample surfaces and resolves | Sets scene samples to 1, 2, 4 or 8 subject to device and pipeline constraints. |
| [`SetWorkspacePipeline`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L54) | [`ConfigureWorkspaceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L70) (Pipeline) | `CompositorSystem::SetWorkspacePipeline` | `CompositorManager2::addWorkspace`, removeWorkspace | Reinstantiates the workspace using another pipeline. |
| [`SetWorkspaceBindings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h#L56) | [`ConfigureWorkspaceCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L70) (Bindings) | `SceneManager::GetCamera` → `CompositorSystem::SetWorkspaceBindings` | `CompositorManager2::addWorkspace`, removeWorkspace | Rebinds only with a camera from the requested scene. The typed overload supplies both IDs. |
### Lighting configuration, GI and reflections

RenderingConfiguration is the factory-style façade for the backend, scene lighting, GI and reflections. GI and reflection commands resolve their scene before selecting the system. The planar command carries a callable F against ReflectionSystem.

[RenderingConfigurationCommands.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h) · [GlobalIlluminationSystem.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/GlobalIlluminationSystem.cpp) · [ReflectionSystem.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/ReflectionSystem.cpp) · [MaterialSystem.cpp](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/Concrete/RenderSystem/Ogre/MaterialSystem.cpp)

#### Scene and backend rendering settings

[RenderingConfiguration.h](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h)

| Client API | Command emitted | PLAGC renderer contract | Native Ogre work | Client-visible purpose |
| --- | --- | --- | --- | --- |
| [`SetForwardLighting`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L19) | [`SetForwardLightingCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L18) | `SceneManager::SetForwardLighting` | `SceneManager::setForward3D` and setForwardClustered · `ForwardPlusBase::setEnableVpls` when restoring GI state | Selects Disabled, Forward3D or ForwardClustered, configuring light and probe budgets as applicable. |
| [`SetAmbientLight`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L20) | [`SetAmbientLightCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L27) | `SceneManager::SetAmbientLight` | `SceneManager::setAmbientLight` | Sets upper/lower hemisphere colors, normalized hemisphere direction and environment scale. |
| [`SetVSync`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L21) | [`SetVSyncCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/CompositorCommands.h#L261) | `RendererBackend::SetVSync` | `Window::setVSync` | Changes vertical synchronization on the native render window with interval 1. |
| [`SetAreaLightShading`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L22) | [`SetAreaLightShadingCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L9) | `MaterialSystem::SetAreaLightShading` | `HlmsPbs::setAreaLightForwardSettings` | Sets global PBS budgets for approximate and LTC area-light shading. |
| [`BuildInstantRadiosity`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L23) | [`GlobalIlluminationCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L37) (Build) | `GlobalIlluminationSystem::BuildInstantRadiosity` | `SceneManager::updateSceneGraph` · `InstantRadiosity::build` · `ForwardPlusBase::setEnableVpls` | Traces virtual point lights. Requires Forward+ and replaces the scene's existing GI solution after a successful build. |
| [`BuildIrradianceVolume`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L24) | [`BuildIrradianceVolumeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L61) | `GlobalIlluminationSystem::BuildIrradianceVolume` | `InstantRadiosity::build`, suggestIrradianceVolumeParameters, fillIrradianceVolume · `IrradianceVolume::createIrradianceVolumeTexture`, setPowerScale | Bakes a volume texture from radiosity samples and bounds the allocation. |
| [`BuildVoxelConeTracing`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L25) | [`BuildVoxelConeTracingCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L71) | `SceneManager::GetItem` → `GlobalIlluminationSystem::BuildVoxelConeTracing` | `VctVoxelizer::setResolution`, addItem, setRegionToVoxelize, build · `VctLighting::update` | Voxelizes selected attached scene items and injects light. GPU compute required. Optional field uses voxels or raster capture if a raster workspace is named. |
| [`UpdateVoxelLighting`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L26) | [`UpdateVoxelLightingCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L88) | `GlobalIlluminationSystem::UpdateVoxelLighting` | `SceneManager::updateSceneGraph` · `VctLighting::update` · `IrradianceField::reset` if present | Refreshes lighting for existing voxels. Rebuild GI to replace voxelized geometry. |
| [`BuildRasterIrradianceField`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L27) | [`RasterIrradianceFieldCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L97), with settings | `GlobalIlluminationSystem::BuildRasterIrradianceField` | `CompositorManager2::hasWorkspaceDefinition` · `IrradianceField::initialize` and update | Builds a probe grid from a preloaded capture workspace. Requires GPU compute. |
| [`InvalidateIrradianceField`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L28) | [`RasterIrradianceFieldCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L97), without settings | `GlobalIlluminationSystem::InvalidateIrradianceField` | `IrradianceField::reset` | Flags the existing probe field to be refreshed. |
| [`UpdateIrradianceField`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L29) | [`UpdateIrradianceFieldCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L115) | `GlobalIlluminationSystem::UpdateIrradianceField` | `IrradianceField::update` | Updates up to the submitted probe budget, 1–1024. An enabled workspace can also advance the field each frame using ProbesPerFrame. |
| [`RebuildGlobalIllumination`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L30) | [`GlobalIlluminationCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L37) (Rebuild) | `GlobalIlluminationSystem::Rebuild` | Re-enters the selected Ogre GI build path | Reuses saved settings to rebuild the active scene solution. |
| [`SetGlobalIlluminationPower`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L31) | [`GlobalIlluminationCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L37) (Power) | `GlobalIlluminationSystem::SetPower` | `InstantRadiosity::updateExistingVpls` · `IrradianceVolume::setPowerScale` · `VctLighting::mMultiplier` | Changes power on radiosity, volume or VCT. VCT requires a positive value. Standalone field has no power branch. |
| [`ClearGlobalIllumination`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L32) | [`GlobalIlluminationCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L37) (Clear) | `GlobalIlluminationSystem::Clear` | `HlmsPbs::setIrradianceVolume`, setVctLighting, setIrradianceField as needed · `InstantRadiosity::clear` | Unbinds matching GI pointers and releases scene-owned GI state. |
| [`ConfigurePlanarReflections`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L33) | [`ConfigurePlanarReflectionCommand<F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L183) | `ReflectionSystem::ConfigurePlanar` | `CompositorManager2::addNodeDefinition`, addWorkspaceDefinition · `PlanarReflections::setMaxActiveActors` | Allocates a mirrored capture workspace and configures active actor count and resolution. |
| [`ClearPlanarReflections`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L34) | [`ConfigurePlanarReflectionCommand<F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L183) | `ReflectionSystem::ClearPlanar` | `PlanarReflections::removeRenderable` · `HlmsPbs::setPlanarReflections`(nullptr) when bound · compositor definition removal | Removes tracked receivers and planar capture allocation after actors have been destroyed. |
| [`CreatePlanarReflection`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L35) | [`ConfigurePlanarReflectionCommand<F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L183) | `ReflectionSystem::CreatePlanar` → `PlanarReflection::SetSettings` | `PlanarReflections::addActor` · `PlanarReflectionActor::setPlane` | Creates a named actor with center, half-extents, orientation and activation priority. |
| [`SetPlanarReflectionSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L36) | [`ConfigurePlanarReflectionCommand<F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L183) | `ReflectionSystem::GetPlanar` → `PlanarReflection::SetSettings` | `PlanarReflectionActor::setPlane`, mActivationPriority | Moves or resizes an existing actor. |
| [`DestroyPlanarReflection`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L37) | [`ConfigurePlanarReflectionCommand<F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L183) | `ReflectionSystem::DestroyPlanar` | `PlanarReflections::destroyActor` | Destroys one planar actor and retires its request. |
| [`GetPlanarReflectionState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L38) | None | None | None | Reads the tracked actor request state. |
| [`SetPlanarReceiver`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L39) | [`ConfigurePlanarReflectionCommand<F>`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L183) | `ReflectionSystem::SetPlanarReceiver` | `Item::getSubItem` · `PlanarReflections::addRenderable` or removeRenderable | Registers a PBS sub-item as a tracked receiver or removes it. Normal and center describe its local surface. |
| [`ConfigureReflections`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L40) | [`ConfigureReflectionCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L124) | `ReflectionSystem::Configure` | `ScriptCompilerManager::parseScript` for an owned capture · `ParallaxCorrectedCubemapAuto::setEnabled` or `ParallaxCorrectedCubemap::setEnabled` | Creates an automatic or manual PCC system. An empty capture name generates a six-face workspace. Manual capture includes mip generation. Automatic requires ForwardClustered probe capacity. |
| [`ClearReflections`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L41) | [`ConfigureReflectionCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L124), clear | `ReflectionSystem::Clear` | `ParallaxCorrectedCubemapBase::destroyAllProbes` · `HlmsPbs::setParallaxCorrectedCubemap`(nullptr) when bound · compositor definition removal | Clears the PCC system and its owned definition once probes are gone. |
| [`CreateReflectionProbe`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L42) | [`ReflectionProbeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L158) (Create) | `ReflectionSystem::CreateProbe` | `ParallaxCorrectedCubemapBase::createProbe` · `CubemapProbe::setTextureParams`, initWorkspace, set | Registers a capture with position, influence and capture boxes, clipping, and static/enabled flags. |
| [`SetReflectionProbeSettings`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L43) | [`ReflectionProbeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L158) (Settings) | `ReflectionSystem::GetProbe` → `ReflectionProbe::SetSettings` | `CubemapProbe::setStatic`, set · mDirty | Updates bounds and behavior and marks capture dirty. Changing capture clipping requires recreating the probe. |
| [`SetReflectionProbeEnabled`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L44) | [`ReflectionProbeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L158) (Enabled) | `ReflectionSystem::GetProbe` → `ReflectionProbe::SetEnabled` | `CubemapProbe::mEnabled` and mDirty | Toggles a probe. Enabling also requests an update. |
| [`UpdateReflectionProbe`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L45) | [`ReflectionProbeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L158) (Update) | `ReflectionSystem::GetProbe` → `ReflectionProbe::RequestUpdate` | `CubemapProbe::mDirty` | Requests a capture update from Ogre's frame lifecycle. |
| [`AssignMaterialReflectionProbe`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L46) | [`MaterialReflectionCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L140), assign | `MaterialSystem::GetMaterial` + `ReflectionSystem::GetProbe` → `ReflectionSystem::AssignMaterialProbe` | `HlmsPbsDatablock::setCubemapProbe` when scene assignments are applied | Associates a PBS datablock with a manual probe. Ogre binding is applied for the active scene. |
| [`ClearMaterialReflectionProbe`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L47) | [`MaterialReflectionCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L140), clear | `MaterialSystem::GetMaterial` → `ReflectionSystem::ClearMaterialProbe` | `HlmsPbsDatablock::setCubemapProbe`(nullptr) if the live assignment matches | Removes the manual binding safely. |
| [`DestroyReflectionProbe`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L48) | [`ReflectionProbeCommand`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/CommandSystem/RenderingConfigurationCommands.h#L158) (Destroy) | `ReflectionSystem::DestroyProbe` | `HlmsPbsDatablock::setCubemapProbe`(nullptr) for affected bindings · `ParallaxCorrectedCubemapBase::destroyProbe` | Detaches assignments for that probe and destroys it. |
| [`GetReflectionProbeState`](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h#L49) | None | None | None | Reads the tracked PCC probe request state. |

## ECS convenience calls

The ECS can submit through the same client façade. These paths use scene calls from the factory tables. [World header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/ECS/World.h) · [World implementation](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/ECS/World.cpp)

| Public method | Factory and command | Result |
| --- | --- | --- |
| `CreateMeshEntity` | `SceneFactory::CreateMeshItem` → `CreateSceneMeshCommand` | Creates an entity and its native item/node pair. The `ItemComponent` retains both identities. |
| `CreatePointLightEntity`, `CreateDirectionalLightEntity` | Matching `SceneFactory` call → `CreateSceneLightCommand` | Stores the native light handle in the ECS light component. |
| `CreateAreaLightEntity` | `AreaLightFactory::CreateLight` → `CreateSceneLightCommand` | Creates a typed area light, then stores its scene-local ID in the ECS component. |
| `CreateCameraEntity` | `SceneFactory::CreateCamera` → `CreateSceneCameraCommand` | Stores the camera handle. The primary flag is ECS metadata. |
| `DestroyEntity` | For tracked objects, `DestroySceneMeshCommand`, `DestroySceneItemCommand`, `DestroySceneNodeCommand`, `DestroySceneCameraCommand` or `DestroySceneLightCommand` | Posts teardown for the components present in the selected scene and destroys the ECS entity. |
| `SetScene`, `CreateEntity`, `GetEntity`, `GetEntityByName`, `RenameEntity`, `SetParent`, `GetScene`, `OnUpdate`, `Shutdown` | No queued render command in these methods | These operate on ECS bookkeeping or its selected scene handle. Use factory APIs for native mutations. |

## Public signatures

Declarations retain overloads and default arguments. Inline forwarding overloads use the same commands as their targets.

### ResourceFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/ResourceFactory.h)

```cpp
void Initialize(RenderFrame& writeFrame);
void Shutdown() noexcept;
static ResourceFactory& Get();
void SetWriteFrame(RenderFrame& writeFrame);
void InitializeMaterialSystem(const std::string& hlmsPath);
void AddResourceLocation(const std::string& path, const std::string& group = "General", bool recursive = false);
ResourceHandle CreateMesh(const std::string& name, const std::string& group = "General");
ResourceHandle CreateTexture(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB, TextureKind kind = TextureKind::Texture2D);
MaterialHandle CreateMaterial(MaterialType type, const std::string& name);
void ReleaseResource(ResourceHandle resource);
void DestroyMaterial(MaterialHandle material);
AssetState GetResourceState(ResourceHandle resource) const;
AssetState GetMaterialState(MaterialHandle material) const;
void SetMaterialColor(MaterialHandle material, const MaterialColor& color);
void SetMaterialTexture(MaterialHandle material, MaterialTexture slot, const std::string& filename);
void SetMaterialTexture(MaterialHandle material, MaterialTexture slot, ResourceHandle texture);
void SetMaterialRoughness(MaterialHandle material, float roughness);
void SetMaterialMetalness(MaterialHandle material, float metalness);
void SetMaterialReceiveShadows(MaterialHandle material, bool enabled);
MaterialHandle CreatePBRMaterial( const std::string& name, const std::string& albedoTex, const std::string& normalTex = "", const std::string& roughnessTex = "", float roughness = 0.5f, float metalness = 0.0f);
MaterialHandle CreateUnlitMaterial(const std::string& name, const MaterialColor& color);
```

### MeshFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/MeshFactory.h)

```cpp
static MeshFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
MeshHandle CreateMesh(const std::string& name, const std::string& group = "General");
void ReleaseMesh(MeshHandle handle);
AssetState GetState(MeshHandle handle) const;
```

### TextureFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/TextureFactory.h)

```cpp
static TextureFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
TextureHandle CreateTexture(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB);
TextureHandle CreateCubemap(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::Linear);
TextureHandle CreateTextureArray(const std::string& name, const std::string& group = "General", TextureUsage usage = TextureUsage::ColorSRGB);
TextureHandle CreateLookupTexture(const std::string& name, const std::string& group = "General");
TextureHandle CreateRenderTexture(const std::string& name, const RenderTextureSettings& settings = {});
void ReleaseTexture(TextureHandle handle);
AssetState GetState(TextureHandle handle) const;
```

### PBSMaterialFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PBSMaterialFactory.h)

```cpp
static PBSMaterialFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
PBSMaterialHandle CreateMaterial(const std::string& name);
PBSMaterialHandle LoadMaterialJSON(const std::string& name,const std::string& file,const std::string& group);
AssetStateRef SaveMaterialJSON(PBSMaterialHandle,const std::string& file);
PBSMaterialHandle CloneMaterial(PBSMaterialHandle source, const std::string& name);
void DestroyMaterial(PBSMaterialHandle handle);
AssetState GetState(PBSMaterialHandle handle) const;
AssetStateRef SetColor(PBSMaterialHandle handle, const MaterialColor& color);
AssetStateRef SetRoughness(PBSMaterialHandle handle, float value);
AssetStateRef SetMetalness(PBSMaterialHandle handle, float value);
AssetStateRef SetReceiveShadows(PBSMaterialHandle handle, bool enabled);
AssetStateRef SetBRDF(PBSMaterialHandle handle, MaterialBRDF mode);
AssetStateRef SetDetailBlend(PBSMaterialHandle handle, std::uint8_t layer, TextureLayerBlend mode);
AssetStateRef SetWorkflow(PBSMaterialHandle handle, MaterialWorkflow mode);
AssetStateRef SetSpecularColor(PBSMaterialHandle handle, const MaterialColor& color);
AssetStateRef SetEmissiveColor(PBSMaterialHandle handle, const MaterialColor& color);
AssetStateRef SetNormalMapStrength(PBSMaterialHandle handle, float value);
AssetStateRef SetClearCoat(PBSMaterialHandle,float weight,float roughness);
AssetStateRef SetRefraction(PBSMaterialHandle,float opacity,float strength);
AssetStateRef SetTransparency(PBSMaterialHandle handle, float opacity, MaterialTransparency mode);
AssetStateRef SetTexture(PBSMaterialHandle handle, MaterialTexture slot, ResourceHandle texture);
AssetStateRef SetTexture(PBSMaterialHandle handle, MaterialTexture slot, TextureHandle texture);
AssetStateRef SetRasterSettings(PBSMaterialHandle handle, const MaterialRasterSettings& s);
AssetStateRef SetBlend(PBSMaterialHandle handle, MaterialBlend b);
AssetStateRef SetAlphaTest(PBSMaterialHandle handle, const AlphaTestSettings& s);
AssetStateRef SetFresnel(PBSMaterialHandle handle, const MaterialColor& c, bool separate);
AssetStateRef SetTwoSidedLighting(PBSMaterialHandle handle, bool enabled);
AssetStateRef SetEmissiveAsLightmap(PBSMaterialHandle handle, bool enabled);
AssetStateRef SetDetailMapSettings(PBSMaterialHandle handle, std::uint8_t layer, const DetailMapSettings& s);
AssetStateRef RemoveTexture(PBSMaterialHandle handle, MaterialTexture slot);
AssetStateRef SetTextureUVSource(PBSMaterialHandle handle, MaterialTexture slot, std::uint8_t uv);
AssetStateRef SetSampler(PBSMaterialHandle handle, MaterialTexture slot, const SamplerSettings& s);
```

### UnlitMaterialFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/UnlitMaterialFactory.h)

```cpp
static UnlitMaterialFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
UnlitMaterialHandle CreateMaterial(const std::string& name);
UnlitMaterialHandle LoadMaterialJSON(const std::string& name,const std::string& file,const std::string& group);
AssetStateRef SaveMaterialJSON(UnlitMaterialHandle,const std::string& file);
UnlitMaterialHandle CloneMaterial(UnlitMaterialHandle source, const std::string& name);
void DestroyMaterial(UnlitMaterialHandle handle);
AssetState GetState(UnlitMaterialHandle handle) const;
AssetStateRef SetColor(UnlitMaterialHandle handle, const MaterialColor& color);
AssetStateRef SetLayerBlend(UnlitMaterialHandle handle, std::uint8_t layer, TextureLayerBlend mode);
AssetStateRef SetUseColor(UnlitMaterialHandle handle, bool enabled);
AssetStateRef SetTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer, ResourceHandle texture);
AssetStateRef SetTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer, TextureHandle texture);
AssetStateRef SetRasterSettings(UnlitMaterialHandle handle, const MaterialRasterSettings& s);
AssetStateRef SetBlend(UnlitMaterialHandle handle, MaterialBlend b);
AssetStateRef SetAlphaTest(UnlitMaterialHandle handle, const AlphaTestSettings& s);
AssetStateRef RemoveTextureLayer(UnlitMaterialHandle handle, std::uint8_t layer);
AssetStateRef SetLayerUVSource(UnlitMaterialHandle handle, std::uint8_t layer, std::uint8_t uv);
AssetStateRef SetLayerUVTransform(UnlitMaterialHandle handle, std::uint8_t layer, const MaterialUVTransform& s);
AssetStateRef SetLayerSampler(UnlitMaterialHandle handle, std::uint8_t layer, const SamplerSettings& s);
```

### SceneFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SceneFactory.h)

```cpp
static SceneFactory& Get();
void Initialize(RenderFrame& writeFrame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& writeFrame);
SceneHandle CreateScene(const std::string& name, std::size_t workerThreads = 0);
void DestroyScene(SceneHandle scene);
void SetActiveScene(SceneHandle scene);
void SetActiveScene(SceneHandle scene, const std::string& cameraName, const WorkspaceConfig& config = {});
AssetState GetSceneState(SceneHandle scene) const;
SceneNodeHandle CreateNode(SceneHandle scene, const std::string& name, SceneNodeHandle parent = InvalidSceneNode);
SceneItemHandle CreateItem(SceneHandle scene, const std::string& name, ResourceHandle mesh, SceneNodeHandle node = InvalidSceneNode, MaterialHandle material = InvalidMaterial, bool castShadows = true);
SceneMeshHandles CreateMeshItem(SceneHandle scene, const std::string& name, ResourceHandle mesh, MaterialHandle material, bool castShadows = true);
SceneCameraHandle CreateCamera(SceneHandle scene, const std::string& name, float fovYDegrees = 60.0f, float nearClip = 0.1f, float farClip = 1000.0f);
SceneLightHandle CreatePointLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range);
SceneLightHandle CreateDirectionalLight(SceneHandle scene, const std::string& name, const LightColor& color, float power);
SceneLightHandle CreateSpotLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range);
void DestroyNode(SceneHandle scene, SceneNodeHandle node);
void DestroyItem(SceneHandle scene, SceneItemHandle item);
void DestroyMesh(SceneHandle scene, SceneItemHandle item, SceneNodeHandle node);
void DestroyCamera(SceneHandle scene, SceneCameraHandle camera);
void DestroyLight(SceneHandle scene, SceneLightHandle light);
void SetNodeTransform(SceneHandle scene, SceneNodeHandle node, const SceneVector3& position, const SceneVector3& scale, float w, float x, float y, float z);
void SetCameraTransform(SceneHandle scene, SceneCameraHandle camera, const CameraVector3& position, const CameraVector3& direction);
void SetLightTransform(SceneHandle scene, SceneLightHandle light, const LightVector3& position, const LightVector3& direction);
void SetMaterial(SceneHandle scene, SceneItemHandle item, MaterialHandle material);
void SetMaterial(SceneHandle scene, SceneItemHandle item, PBSMaterialHandle material);
void SetMaterial(SceneHandle scene, SceneItemHandle item, UnlitMaterialHandle material);
AssetStateRef SetSubMaterial(SceneHandle scene, SceneItemHandle item, std::size_t index, MaterialHandle material);
AssetStateRef SetItemCastShadows(SceneHandle scene, SceneItemHandle item, bool enabled);
AssetStateRef SetItemVisible(SceneHandle scene, SceneItemHandle item, bool visible);
AssetStateRef SetItemVisibilityFlags(SceneHandle scene, SceneItemHandle item, std::uint32_t flags);
AssetStateRef SetItemLightMask(SceneHandle scene, SceneItemHandle item, std::uint32_t mask);
AssetStateRef SetItemRenderQueueGroup(SceneHandle scene, SceneItemHandle item, std::uint8_t group);
AssetStateRef SetItemRenderQueueSubGroup(SceneHandle scene, SceneItemHandle item, std::uint8_t group);
AssetStateRef SetItemRenderingDistance(SceneHandle scene, SceneItemHandle item, float distance);
SceneItemHandle CreateItem(SceneHandle scene, const std::string& name, MeshHandle mesh, SceneNodeHandle node = InvalidSceneNode, MaterialHandle material = InvalidMaterial, bool castShadows = true);
void AttachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item);
void DetachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item);
AssetState GetNodeState(SceneHandle scene, SceneNodeHandle node) const;
AssetState GetItemState(SceneHandle scene, SceneItemHandle item) const;
AssetState GetCameraState(SceneHandle scene, SceneCameraHandle camera) const;
AssetState GetLightState(SceneHandle scene, SceneLightHandle light) const;
void SetActiveScene(SceneHandle scene, SceneCameraHandle camera, const WorkspaceConfig& config = {});
```

### CameraFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CameraFactory.h)

```cpp
static CameraFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
CameraHandle CreateCamera(SceneHandle scene, const std::string& name, float fov = 60.0f, float nearClip = 0.1f, float farClip = 1000.0f);
void DestroyCamera(CameraHandle handle);
AssetState GetState(CameraHandle handle) const;
AssetStateRef SetPosition(CameraHandle handle, float x, float y, float z);
AssetStateRef Move(CameraHandle handle, float x, float y, float z);
AssetStateRef MoveRelative(CameraHandle handle, float x, float y, float z);
AssetStateRef LookAt(CameraHandle handle, float x, float y, float z);
AssetStateRef SetDirection(CameraHandle handle, float x, float y, float z);
AssetStateRef Yaw(CameraHandle handle, float degrees);
AssetStateRef Pitch(CameraHandle handle, float degrees);
AssetStateRef SetPerspective(CameraHandle handle, float fov, float aspect, float nearClip, float farClip);
AssetStateRef SetOrthographic(CameraHandle handle, float width, float height, float nearClip, float farClip);
AssetStateRef SetAspectRatio(CameraHandle handle, float aspect);
AssetStateRef SetAutoAspectRatio(CameraHandle handle, bool enabled);
```

### DirectionalLightFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/DirectionalLightFactory.h)

```cpp
static DirectionalLightFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
DirectionalLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f);
void DestroyLight(DirectionalLightHandle handle);
AssetState GetState(DirectionalLightHandle handle) const;
AssetStateRef SetDiffuseColor(DirectionalLightHandle handle, const LightColor& color);
AssetStateRef SetSpecularColor(DirectionalLightHandle handle, const LightColor& color);
AssetStateRef SetPowerScale(DirectionalLightHandle handle, float power);
AssetStateRef SetVisible(DirectionalLightHandle handle, bool enabled);
AssetStateRef SetCastShadows(DirectionalLightHandle handle, bool enabled);
AssetStateRef SetLightMask(DirectionalLightHandle handle, std::uint32_t mask);
AssetStateRef SetVisibilityFlags(DirectionalLightHandle handle, std::uint32_t flags);
AssetStateRef SetShadowSettings(DirectionalLightHandle handle, const LightShadowSettings& settings);
AssetStateRef SetDirection(DirectionalLightHandle handle, float x, float y, float z);
```

### PointLightFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/PointLightFactory.h)

```cpp
static PointLightFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
PointLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f, float range = 100.0f);
void DestroyLight(PointLightHandle handle);
AssetState GetState(PointLightHandle handle) const;
AssetStateRef SetDiffuseColor(PointLightHandle handle, const LightColor& color);
AssetStateRef SetSpecularColor(PointLightHandle handle, const LightColor& color);
AssetStateRef SetPowerScale(PointLightHandle handle, float power);
AssetStateRef SetVisible(PointLightHandle handle, bool enabled);
AssetStateRef SetCastShadows(PointLightHandle handle, bool enabled);
AssetStateRef SetLightMask(PointLightHandle handle, std::uint32_t mask);
AssetStateRef SetVisibilityFlags(PointLightHandle handle, std::uint32_t flags);
AssetStateRef SetShadowSettings(PointLightHandle handle, const LightShadowSettings& settings);
AssetStateRef SetPosition(PointLightHandle handle, float x, float y, float z);
AssetStateRef SetAttenuation(PointLightHandle handle, float range, float constant, float linear, float quadratic);
AssetStateRef SetAttenuationByRadius(PointLightHandle handle, float radius, float threshold);
```

### SpotLightFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/SpotLightFactory.h)

```cpp
static SpotLightFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
SpotLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f, float range = 100.0f);
void DestroyLight(SpotLightHandle handle);
AssetState GetState(SpotLightHandle handle) const;
AssetStateRef SetDiffuseColor(SpotLightHandle handle, const LightColor& color);
AssetStateRef SetSpecularColor(SpotLightHandle handle, const LightColor& color);
AssetStateRef SetPowerScale(SpotLightHandle handle, float power);
AssetStateRef SetVisible(SpotLightHandle handle, bool enabled);
AssetStateRef SetCastShadows(SpotLightHandle handle, bool enabled);
AssetStateRef SetLightMask(SpotLightHandle handle, std::uint32_t mask);
AssetStateRef SetVisibilityFlags(SpotLightHandle handle, std::uint32_t flags);
AssetStateRef SetShadowSettings(SpotLightHandle handle, const LightShadowSettings& settings);
AssetStateRef SetPosition(SpotLightHandle handle, float x, float y, float z);
AssetStateRef SetAttenuation(SpotLightHandle handle, float range, float constant, float linear, float quadratic);
AssetStateRef SetAttenuationByRadius(SpotLightHandle handle, float radius, float threshold);
AssetStateRef SetDirection(SpotLightHandle handle, float x, float y, float z);
AssetStateRef SetSpotlightRange(SpotLightHandle handle, float inner, float outer, float falloff);
```

### AreaLightFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/AreaLightFactory.h)

```cpp
static AreaLightFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
AreaLightHandle CreateLight(SceneHandle scene, const std::string& name, const LightColor& color = {}, float power = 1.0f, float range = 100.0f);
void DestroyLight(AreaLightHandle handle);
AssetState GetState(AreaLightHandle handle) const;
AssetStateRef SetDiffuseColor(AreaLightHandle handle, const LightColor& color);
AssetStateRef SetSpecularColor(AreaLightHandle handle, const LightColor& color);
AssetStateRef SetPowerScale(AreaLightHandle handle, float power);
AssetStateRef SetVisible(AreaLightHandle handle, bool enabled);
AssetStateRef SetCastShadows(AreaLightHandle handle, bool enabled);
AssetStateRef SetLightMask(AreaLightHandle handle, std::uint32_t mask);
AssetStateRef SetVisibilityFlags(AreaLightHandle handle, std::uint32_t flags);
AssetStateRef SetShadowSettings(AreaLightHandle handle, const LightShadowSettings& settings);
AssetStateRef SetPosition(AreaLightHandle handle, float x, float y, float z);
AssetStateRef SetAttenuation(AreaLightHandle handle, float range, float constant, float linear, float quadratic);
AssetStateRef SetAttenuationByRadius(AreaLightHandle handle, float radius, float threshold);
AssetStateRef SetDirection(AreaLightHandle handle, float x, float y, float z);
AssetStateRef SetSize(AreaLightHandle handle, float width, float height);
AssetStateRef SetDoubleSided(AreaLightHandle handle, bool enabled);
AssetStateRef SetMode(AreaLightHandle handle, AreaLightMode mode);
AssetStateRef SetTexture(AreaLightHandle handle, TextureHandle texture);
AssetStateRef ClearTexture(AreaLightHandle handle);
```

### CompositorFactory

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/CompositorFactory.h)

```cpp
static CompositorFactory& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
PipelineHandle CreatePipelineDefinition(const std::string& name, const PipelineConfig& config = {});
AssetStateRef UpdatePipelineDefinition(PipelineHandle handle, const PipelineConfig& config);
void DestroyPipelineDefinition(PipelineHandle handle);
WorkspaceHandle CreateWorkspace(PipelineHandle pipeline, SceneHandle scene, SceneCameraHandle camera, bool enabled = false, TextureHandle target = {}, ViewportSettings viewport = {});
WorkspaceHandle CreateWorkspace(PipelineHandle pipeline, CameraHandle camera, bool enabled = false, TextureHandle target = {}, ViewportSettings viewport = {});
WorkspaceHandle CreateWorkspaceWithOutputs(PipelineHandle,SceneHandle,SceneCameraHandle, TextureHandle primary,const std::vector<TextureHandle>& additional,bool enabled=false);
void DestroyWorkspace(WorkspaceHandle handle);
AssetState GetPipelineState(PipelineHandle handle) const;
AssetState GetWorkspaceState(WorkspaceHandle handle) const;
AssetStateRef SetActiveWorkspace(WorkspaceHandle handle);
AssetStateRef SetWorkspaceEnabled(WorkspaceHandle handle, bool enabled);
AssetStateRef SetWorkspaceOrder(const std::vector<WorkspaceHandle>&);
AssetStateRef SetWorkspaceExternalOutputs(WorkspaceHandle,const std::vector<TextureHandle>&);
AssetStateRef SetWorkspaceRenderTarget(WorkspaceHandle, TextureHandle target = {});
AssetStateRef SetViewport(WorkspaceHandle, ViewportSettings);
AssetStateRef ApplyWorkspaceSettings(WorkspaceHandle, const WorkspaceSettings&);
AssetStateRef ResetWorkspaceSettings(WorkspaceHandle);
AssetStateRef SetStaticShadow(WorkspaceHandle,PointLightHandle,std::uint8_t slot=0);
AssetStateRef SetStaticShadow(WorkspaceHandle,SpotLightHandle,std::uint8_t slot=0);
AssetStateRef ClearStaticShadow(WorkspaceHandle,LocalShadowSlot);
AssetStateRef InvalidateShadows(WorkspaceHandle);
AssetStateRef ResetCameraHistory(WorkspaceHandle);
AssetStateRef SetHDRSettings(WorkspaceHandle, const HDRSettings&);
AssetStateRef ResetHDRSettings(WorkspaceHandle);
AssetStateRef SetSSAOSettings(WorkspaceHandle, const SSAOSettings&);
AssetStateRef SetSSRSettings(WorkspaceHandle, const SSRSettings&);
AssetStateRef SetAntiAliasing(WorkspaceHandle, const AntiAliasingSettings&);
AssetStateRef SetCinematicSettings(WorkspaceHandle, const CinematicSettings&);
AssetStateRef SetRenderScale(PipelineHandle, float);
AssetStateRef SetMSAA(PipelineHandle, std::uint32_t samples);
AssetStateRef SetWorkspacePipeline(WorkspaceHandle handle, PipelineHandle pipeline);
AssetStateRef SetWorkspaceBindings(WorkspaceHandle handle, SceneHandle scene, SceneCameraHandle camera);
AssetStateRef SetWorkspaceBindings(WorkspaceHandle workspace, CameraHandle camera);
```

### RenderingConfiguration

[Declaration header](https://github.com/Muhammad-Uzair-Kayani/plagc/blob/9c9470cff0e0f6487dfeb598b659902ad20d6cf8/plagc/src/AssetManager/RenderingConfiguration.h)

```cpp
static RenderingConfiguration& Get();
void Initialize(RenderFrame& frame);
void Shutdown() noexcept;
void SetWriteFrame(RenderFrame& frame);
AssetStateRef SetForwardLighting(SceneHandle scene, const ForwardLightingSettings& settings);
AssetStateRef SetAmbientLight(SceneHandle scene, const AmbientLightProperties& settings);
AssetStateRef SetVSync(bool enabled);
AssetStateRef SetAreaLightShading(const AreaLightShadingSettings&);
AssetStateRef BuildInstantRadiosity(SceneHandle, const InstantRadiositySettings& = {});
AssetStateRef BuildIrradianceVolume(SceneHandle,const IrradianceVolumeSettings& = {});
AssetStateRef BuildVoxelConeTracing(SceneHandle,const VoxelConeTracingSettings&);
AssetStateRef UpdateVoxelLighting(SceneHandle);
AssetStateRef BuildRasterIrradianceField(SceneHandle,const IrradianceFieldSettings&);
AssetStateRef InvalidateIrradianceField(SceneHandle);
AssetStateRef UpdateIrradianceField(SceneHandle,std::uint32_t probes=64);
AssetStateRef RebuildGlobalIllumination(SceneHandle);
AssetStateRef SetGlobalIlluminationPower(SceneHandle,float);
AssetStateRef ClearGlobalIllumination(SceneHandle);
AssetStateRef ConfigurePlanarReflections(SceneHandle,const PlanarCaptureSettings& = {});
AssetStateRef ClearPlanarReflections(SceneHandle);
PlanarReflectionHandle CreatePlanarReflection(SceneHandle,const std::string&,const PlanarReflectionSettings& = {});
AssetStateRef SetPlanarReflectionSettings(PlanarReflectionHandle,const PlanarReflectionSettings&);
void DestroyPlanarReflection(PlanarReflectionHandle);
AssetState GetPlanarReflectionState(PlanarReflectionHandle) const;
AssetStateRef SetPlanarReceiver(SceneHandle,SceneItemHandle,std::uint32_t subItem,LightVector3 normal={0,0,1},LightVector3 center={},bool enabled=true);
AssetStateRef ConfigureReflections(SceneHandle,const ReflectionSettings&);
AssetStateRef ClearReflections(SceneHandle);
ReflectionProbeHandle CreateReflectionProbe(SceneHandle,const std::string&,const ReflectionProbeSettings& = {});
AssetStateRef SetReflectionProbeSettings(ReflectionProbeHandle,const ReflectionProbeSettings&);
AssetStateRef SetReflectionProbeEnabled(ReflectionProbeHandle,bool);
AssetStateRef UpdateReflectionProbe(ReflectionProbeHandle);
AssetStateRef AssignMaterialReflectionProbe(PBSMaterialHandle, ReflectionProbeHandle);
AssetStateRef ClearMaterialReflectionProbe(SceneHandle, PBSMaterialHandle);
void DestroyReflectionProbe(ReflectionProbeHandle);
AssetState GetReflectionProbeState(ReflectionProbeHandle) const;
```
