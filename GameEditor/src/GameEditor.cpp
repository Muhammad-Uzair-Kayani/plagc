#include "AssetManager/DirectionalLightFactory.h"
#include "AssetManager/PBSMaterialFactory.h"
#include "AssetManager/ResourceFactory.h"
#include "AssetManager/SceneFactory.h"
#include "Core/Application.h"
#include "EditorUI.h"
#include "Core/log.h"

namespace
{
    class GameEditorApp final : public plagc::Application
    {
    public:
        GameEditorApp()
        {
            m_EditorUI.Initialize(GetWindow());

            auto& resources = plagc::ResourceFactory::Get();
            resources.InitializeMaterialSystem("Media");
            resources.AddResourceLocation("Media/packs/DebugPack", "GameEditor.Meshes");
            const auto mesh = resources.CreateMesh("Cube_d.mesh", "GameEditor.Meshes");

            auto& materials = plagc::PBSMaterialFactory::Get();
            const auto material = materials.CreateMaterial("GameEditor.PreviewMaterial");
            materials.SetColor(material, { 0.2f, 0.55f, 0.9f, 1.0f });
            materials.SetRoughness(material, 0.45f);

            auto& scenes = plagc::SceneFactory::Get();
            const auto scene = scenes.CreateScene("GameEditor.Preview", 1);
            scenes.CreateMeshItem(scene, "PreviewCube", mesh.AsResource(), material.AsMaterial());

            const auto camera = scenes.CreateCamera(scene, "PreviewCamera", 60.0f, 0.1f, 100.0f);
            scenes.SetCameraTransform(scene, camera, { 4.0f, 3.0f, 8.0f }, { -4.0f, -3.0f, -8.0f });

            auto& lights = plagc::DirectionalLightFactory::Get();
            const auto sun = lights.CreateLight(scene, "PreviewSun", { 1.0f, 1.0f, 1.0f }, 3.0f);
            lights.SetDirection(sun, -0.5f, -1.0f, -0.5f);

            scenes.SetActiveScene(scene, camera);
            CLIENT_INFO("GameEditor preview scene requested");
        }
    private:
        void OnUIFrame(plagc::RenderFrame& frame) override
        {
            frame.SubmitOverlay(m_EditorUI.BuildFrame());
        }
        EditorUI m_EditorUI;
    };
}

Owner<plagc::Application> plagc::CreateApplication()
{
    return MakeUnique<GameEditorApp>();
}
