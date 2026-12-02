#pragma once
#include "Command.h"
#include "Contracts/RenderSystem/OverlayFrame.h"
#include <utility>

namespace plagc
{
    class SubmitOverlayCommand final : public Command
    {
    public:
        explicit SubmitOverlayCommand(OverlayFrame frame) : m_Frame(std::move(frame)) {}
        void Execute(RenderContext& context) override
        {
            context.StageOverlay(std::move(m_Frame));
        }
    private:
        OverlayFrame m_Frame;
    };
}
