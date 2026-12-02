#pragma once
#include "Contracts/RenderSystem/OverlayFrame.h"

struct GLFWwindow;
struct ImGuiContext;

class EditorUI final
{
public:
    EditorUI() = default;
    ~EditorUI() noexcept;

    EditorUI(const EditorUI&) = delete;
    EditorUI& operator=(const EditorUI&) = delete;

    void Initialize(GLFWwindow* window);

    plagc::OverlayFrame BuildFrame();
private:
    std::shared_ptr<const plagc::OverlayAtlas> m_Atlas;
    int m_ClickCount = 0;
    ImGuiContext* m_Context = nullptr;
};
