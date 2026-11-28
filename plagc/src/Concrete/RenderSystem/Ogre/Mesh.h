#pragma once
#include "Contracts/RenderSystem/Mesh.h"
#include <OgreMesh2.h>
#include <utility>

namespace plagc
{
    class OgreMesh final : public Mesh
    {
    public:
        OgreMesh(std::string name, Ogre::MeshPtr mesh) : m_Name(std::move(name)), m_Mesh(std::move(mesh)) {}
        const std::string& GetName() const override { return m_Name; }
        const Ogre::MeshPtr& GetOgreMesh() const { return m_Mesh; }
    private:
        std::string m_Name;
        Ogre::MeshPtr m_Mesh;
    };
}
