#include "pch.h"
#include "MaterialSystem.h"
#include "Core/Config.h"
#include "Concrete/RenderSystem/Ogre/MaterialSystem.h"

#include <stdexcept>

namespace plagc
{
    namespace
    {
        Owner<MaterialSystem>& Instance()
        {
            static Owner<MaterialSystem> instance;
            return instance;
        }
    }

    MaterialSystem& MaterialSystem::Get()
    {
        auto& instance = Instance();
        if (!instance)
        {
            if (GET_RENDERER() != RenderSystem::Ogre_Next)
                throw std::runtime_error("Unsupported material backend");
            instance.reset(new OgreMaterialSystem());
        }
        return *instance;
    }

    void MaterialSystem::Initialize(const std::string& hlmsPath)
    {
        if (m_Initialized) throw std::logic_error("Material system is already initialized");
        InitializeBackend(hlmsPath);
        m_Initialized = true;
    }

    void MaterialSystem::Shutdown()
    {
        Instance().reset();
    }
}
