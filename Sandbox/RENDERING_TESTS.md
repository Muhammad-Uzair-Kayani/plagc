# Sandbox rendering tests

Apply the cumulative rendering archive and latest Premake/build fixes first. Then extract this ZIP into the repository root. Keep the existing CameraController files. If your current Sandbox entry file has a different name, replace its contents with the supplied `Sandbox/src/Sandbox.cpp` and keep one definition of `plagc::CreateApplication`.

Regenerate the Visual Studio solution with Premake and build Sandbox in Release x64. The Sandbox post-build commands copy `rendering_media/HDR` and `rendering_media/SandboxTests` beside Sandbox.exe. The existing Ogre Media copy must provide `Media/Hlms` and the unpacked `Media/packs/DebugPack/Cube_d.mesh`.

## Run a case

From PowerShell in the directory containing Sandbox.exe, set the case and launch it.

```powershell
$env:PLAGC_RENDER_TEST = "ssr"
.\Sandbox.exe
```

A launch without a case starts `hdr`. For command smoke runs, set `$env:PLAGC_RENDER_AUTOCLOSE = "1"` to request a normal window close after the checked commands complete. Leave this unset for visual inspection and camera controls. The cinematic case moves the camera automatically. Each case logs its checks, and identified failures or timeouts exit through the application's error handler. A completion message confirms command states. Visual correctness requires inspection.

For `esm`, `ltc`, and the compute GI cases, set `$env:PLAGC_OGRE_TEST_MEDIA` to the absolute path of the installed Ogre-Next checkout's `Samples/Media` if the packaged `Media` directory lacks the sample shader and lookup files.

## Cases and observations

| Cases | What to inspect |
|---|---|
| `forward`, `forward3d` | Moving metal cube, hemisphere lighting, directional light, colored point and spot lights, directional shadow and the two Forward+ modes. |
| `hdr` | Emissive marker bloom, automatic exposure and adaptation. The case disables the effects and restores the defaults after short delays. |
| `ao`, `ssr` | AO at floor contacts and PBS SSR on the floor and metal cube. SSR uses the normal/roughness prepass and half-resolution trace. Compare against the timed disabled interval. |
| `fxaa`, `smaa`, `msaa`, `scale` | Compare edges before and after runtime toggles. The MSAA case uses a 4x scene target with post-process SMAA. The scale case switches from 65% resolution with sharpened upscaling to supersampling and back. |
| `cinematic` | Moving-camera blur, approach to the focus plane, grade and LUT, vignette, grain, lens distortion and blur filters. The case disables and restores effects and resets the camera history. |
| `refraction` | Refractive block in front of the opaque scene. Confirm the background bends through the block. |
| `shadows`, `esm` | In the first case, bind point and spot shadow slots, then invalidate them and inspect the regenerated maps. In the second case, inspect directional ESM filtering. |
| `area`, `ltc` | Compare approximate textured area lighting with LTC rectangular lighting. |
| `planar`, `pcc-auto`, `pcc-manual` | Inspect reflections on the wall-mounted mirror and metallic cube. The PCC cases request another capture at runtime. |
| `radiosity`, `volume`, `vct`, `vct-field`, `raster`, `vct-raster` | Compare indirect illumination near the wall and floor. VCT variants update lighting. Raster and hybrid field cases exercise the probe budget and manual field updates. |
| `split`, `rtt`, `script-outputs` | Split-screen shows two scenes and distinct exposure. RTT shows a second scene on the display cube. The scripted case draws two 256×256 external targets with different clear colors. Inspect both textures in a GPU capture because the scripted case has no window output. |
| `materials`, `resources` | Material case checks PBS cloning, clear coat, alpha state and native PBS/Unlit JSON export and reload. Resource case loads pooled 2D, cubemap and array textures, attaches the 2D texture and cubemap, detaches them, and verifies all three handles retire. |

The checks use the public factory APIs and the engine's asynchronous operation states. They cover representative paths in the current rendering archive. Native Windows/Vulkan execution, image quality and GPU lifetime still need testing on the target build. Features marked outstanding in `RENDERING_COMPLETION_STATUS.md` cannot be exercised by Sandbox.
