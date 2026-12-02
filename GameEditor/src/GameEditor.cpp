#include "Contracts/RenderSystem/MaterialSystem.h"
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

            plagc::MaterialSystem::Get().Initialize("Media");

            auto& scenes = plagc::SceneFactory::Get();
            const auto scene = scenes.CreateScene("GameEditor.Preview", 1);

            const auto camera = scenes.CreateCamera(scene, "PreviewCamera", 60.0f, 0.1f, 100.0f);
            scenes.SetCameraTransform(scene, camera, { 4.0f, 3.0f, 8.0f }, { -4.0f, -3.0f, -8.0f });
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
