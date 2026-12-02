#pragma once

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

private:
    ImGuiContext* m_Context = nullptr;
};
