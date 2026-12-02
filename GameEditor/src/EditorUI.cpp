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

plagc::OverlayFrame EditorUI::BuildFrame()
{
    ImGui::SetCurrentContext(m_Context);
    ImGuiIO& io = ImGui::GetIO();
    if (!m_Atlas)
    {
        auto atlas = std::make_shared<plagc::OverlayAtlas>();
        unsigned char* pixels = nullptr;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &atlas->width, &atlas->height);
        atlas->rgba.assign(pixels, pixels + size_t(atlas->width) * atlas->height * 4);
        io.Fonts->SetTexID(plagc::OverlayFrame::FontTexture);
        io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
        m_Atlas = std::move(atlas);
    }

    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({20, 20}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Editor preview", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        if (ImGui::Button("Test input")) ++m_ClickCount;
        ImGui::Text("Clicks: %d", m_ClickCount);
    }
    ImGui::End();
    ImGui::Render();

    const ImDrawData& data = *ImGui::GetDrawData();
    plagc::OverlayFrame frame;
    frame.width = data.DisplaySize.x;
    frame.height = data.DisplaySize.y;
    frame.atlas = m_Atlas;
    frame.vertices.reserve(data.TotalVtxCount);
    frame.indices.reserve(data.TotalIdxCount);
    for (const ImDrawList* list : data.CmdLists)
    {
        const auto base = static_cast<std::uint32_t>(frame.vertices.size());
        for (const auto& v : list->VtxBuffer)
        {
            const ImVec4 c = ImGui::ColorConvertU32ToFloat4(v.col);
            frame.vertices.push_back({v.pos.x-data.DisplayPos.x, v.pos.y-data.DisplayPos.y,
                                      v.uv.x,v.uv.y,{c.x,c.y,c.z,c.w}});
        }
        for (const auto& cmd : list->CmdBuffer)
        {
            if (cmd.UserCallback || !cmd.ElemCount) continue;
            auto r = cmd.ClipRect;
            frame.draws.push_back({static_cast<std::uint32_t>(frame.indices.size()),cmd.ElemCount,
                {r.x-data.DisplayPos.x,r.y-data.DisplayPos.y,r.z-data.DisplayPos.x,r.w-data.DisplayPos.y},
                cmd.GetTexID()});
            for (unsigned i=0; i<cmd.ElemCount; ++i)
                frame.indices.push_back(base + cmd.VtxOffset + list->IdxBuffer[cmd.IdxOffset+i]);
        }
    }
    return frame;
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
