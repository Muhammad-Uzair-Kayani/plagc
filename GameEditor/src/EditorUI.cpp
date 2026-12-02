#include "EditorUI.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"

#include <stdexcept>

void EditorUI::Initialize(GLFWwindow* window)
{
    if (!window)
        throw std::invalid_argument("EditorUI requires a GLFW window");
    if (m_Context)
        throw std::logic_error("EditorUI is already initialized");

    IMGUI_CHECKVERSION();
    m_Context = ImGui::CreateContext();
    ImGui::SetCurrentContext(m_Context);
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    if (!ImGui_ImplGlfw_InitForVulkan(window, true))
    {
        ImGui::DestroyContext(m_Context);
        m_Context = nullptr;
        throw std::runtime_error("Failed to initialize ImGui's GLFW backend");
    }
}

EditorUI::~EditorUI() noexcept
{
    if (m_Context)
    {
        ImGui::SetCurrentContext(m_Context);
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext(m_Context);
    }
}
