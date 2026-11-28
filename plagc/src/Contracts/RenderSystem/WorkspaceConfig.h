#pragma once
#include "Shadow.h"
#include <optional>

namespace plagc
{
    struct WorkspaceConfig
    {
        std::optional<ShadowSettings> Shadows;
    };
}
