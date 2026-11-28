#include "pch.h"
#include "SceneManager.h"
#include "Camera.h"
#include "Light.h"
#include "Mesh.h"
#include "SceneNode.h"
#include "Item.h"
#include "MaterialSystem.h"
#include "OgreRenderer.h"

#include <OgreRoot.h>
#include <OgreSceneManager.h>
#include <OgreSceneNode.h>
#include <OgreCamera.h>
#include <OgreLight.h>
#include <OgreItem.h>
#include <OgreSubItem.h>
#include <OgreHlmsDatablock.h>
#include <OgreColourValue.h>
#include <OgreVector3.h>

#include <stdexcept>
#include <utility>

namespace plagc
{
    OgreSceneManager::OgreSceneManager(const std::string& name, MaterialSystem& materials, std::size_t workerThreads)
    {
        if (name.empty()) throw std::invalid_argument("Scene name cannot be empty");
        m_Materials = dynamic_cast<OgreMaterialSystem*>(&materials);
        if (!m_Materials) throw std::invalid_argument("OgreSceneManager requires OgreMaterialSystem");

        Ogre::Root* root = Ogre::Root::getSingletonPtr();
        if (!root || !root->isInitialised()) throw std::runtime_error("Initialize Ogre Root before creating a scene");
        if (root->hasSceneManager(name)) throw std::runtime_error("Scene already exists: " + name);

        m_SceneManager = root->createSceneManager(Ogre::ST_GENERIC, workerThreads, name);

		CORE_INFO("Requested Ogre workers: {}", workerThreads);

		CORE_INFO("Actual Ogre workers: {}", m_SceneManager->getNumWorkerThreads());

        if (!m_SceneManager) throw std::runtime_error("Failed to create Ogre SceneManager: " + name);
    }

    OgreSceneManager::~OgreSceneManager()
    {
        // Detach the active workspace before destroying its scene or cameras.
        if (m_ActiveRenderer) m_ActiveRenderer->ClearScene();
        m_Cameras.clear();
        m_Lights.clear();
        m_Items.clear();
        m_Nodes.clear();
        m_ItemsByName.clear();
        m_NodesByName.clear();
        if (m_SceneManager) Ogre::Root::getSingleton().destroySceneManager(m_SceneManager);
    }

    Camera* OgreSceneManager::CreateCamera(SceneCameraHandle handle, const std::string& name)
    {
        if (name.empty()) throw std::invalid_argument("Camera name cannot be empty");
        if (handle != MakeSceneCameraHandle(name)) throw std::invalid_argument("Invalid camera identity");
        if (m_Cameras.contains(handle)) throw std::runtime_error("Camera already exists or handle collision: " + name);

        Ogre::Camera* native = m_SceneManager->createCamera(name);
        try
        {
            CameraRecord record{ name, Owner<Camera>(new OgreCamera(native)), native };
            auto [it, inserted] = m_Cameras.emplace(handle, std::move(record));
            return it->second.Wrapper.get();
        }
        catch (...)
        {
            m_SceneManager->destroyCamera(native);
            throw;
        }
    }

    Camera* OgreSceneManager::GetCamera(const std::string& name) const
    {
        auto it = m_Cameras.find(MakeSceneCameraHandle(name));
        return it == m_Cameras.end() || it->second.Name != name ? nullptr : it->second.Wrapper.get();
    }

    Camera* OgreSceneManager::GetCamera(SceneCameraHandle handle) const
    {
        auto it = m_Cameras.find(handle);
        return it == m_Cameras.end() ? nullptr : it->second.Wrapper.get();
    }

    void OgreSceneManager::DestroyCamera(const std::string& name)
    {
        if (!GetCamera(name)) throw std::runtime_error("Unknown camera: " + name);
        DestroyCamera(MakeSceneCameraHandle(name));
    }

    void OgreSceneManager::DestroyCamera(SceneCameraHandle handle)
    {
        auto it = m_Cameras.find(handle);
        if (it == m_Cameras.end()) throw std::runtime_error("Unknown camera handle");
        if (m_ActiveRenderer && m_ActiveRenderer->m_ActiveCamera == it->second.Native)
            m_ActiveRenderer->ClearScene();
        m_SceneManager->destroyCamera(it->second.Native);
        m_Cameras.erase(it);
    }

    Light* OgreSceneManager::CreateLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent, LightType type)
    {
        if (name.empty()) throw std::invalid_argument("Light name cannot be empty");
        if (handle != MakeSceneLightHandle(name)) throw std::invalid_argument("Invalid light identity");
        if (m_Lights.contains(handle)) throw std::runtime_error("Light already exists or handle collision: " + name);

        Ogre::SceneNode* parentNode = parent == InvalidSceneNode ? m_SceneManager->getRootSceneNode() : RequireNode(parent);
        Ogre::SceneNode* transform = parentNode->createChildSceneNode();
        Ogre::Light* native = nullptr;
        try
        {
            native = m_SceneManager->createLight();
            transform->attachObject(native);
            Owner<Light> wrapper;
            switch (type)
            {
            case LightType::Directional:
                native->setType(Ogre::Light::LT_DIRECTIONAL);
                wrapper = Owner<Light>(new OgreDirectionalLight(native, transform));
                break;
            case LightType::Point:
                native->setType(Ogre::Light::LT_POINT);
                wrapper = Owner<Light>(new OgrePointLight(native, transform));
                break;
            case LightType::Spot:
                native->setType(Ogre::Light::LT_SPOTLIGHT);
                wrapper = Owner<Light>(new OgreSpotLight(native, transform));
                break;
            default:
                throw std::invalid_argument("Unsupported light type");
            }

            LightRecord record{ name, std::move(wrapper), native, transform };
            auto [it, inserted] = m_Lights.emplace(handle, std::move(record));
            return it->second.Wrapper.get();
        }
        catch (...)
        {
            if (native) m_SceneManager->destroyLight(native);
            m_SceneManager->destroySceneNode(transform);
            throw;
        }
    }

    DirectionalLight* OgreSceneManager::CreateDirectionalLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent)
    {
        return static_cast<DirectionalLight*>(CreateLight(handle, name, parent, LightType::Directional));
    }

    PointLight* OgreSceneManager::CreatePointLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent)
    {
        return static_cast<PointLight*>(CreateLight(handle, name, parent, LightType::Point));
    }

    SpotLight* OgreSceneManager::CreateSpotLight(SceneLightHandle handle, const std::string& name, SceneNodeHandle parent)
    {
        return static_cast<SpotLight*>(CreateLight(handle, name, parent, LightType::Spot));
    }

    Light* OgreSceneManager::GetLight(const std::string& name) const
    {
        auto it = m_Lights.find(MakeSceneLightHandle(name));
        return it == m_Lights.end() || it->second.Name != name ? nullptr : it->second.Wrapper.get();
    }

    Light* OgreSceneManager::GetLight(SceneLightHandle handle) const
    {
        auto it = m_Lights.find(handle);
        return it == m_Lights.end() ? nullptr : it->second.Wrapper.get();
    }

    DirectionalLight* OgreSceneManager::GetDirectionalLight(const std::string& name) const
    {
        return dynamic_cast<DirectionalLight*>(GetLight(name));
    }

    PointLight* OgreSceneManager::GetPointLight(const std::string& name) const
    {
        return dynamic_cast<PointLight*>(GetLight(name));
    }

    SpotLight* OgreSceneManager::GetSpotLight(const std::string& name) const
    {
        return dynamic_cast<SpotLight*>(GetLight(name));
    }

    void OgreSceneManager::DestroyLight(const std::string& name)
    {
        if (!GetLight(name)) throw std::runtime_error("Unknown light: " + name);
        DestroyLight(MakeSceneLightHandle(name));
    }

    void OgreSceneManager::DestroyLight(SceneLightHandle handle)
    {
        auto it = m_Lights.find(handle);
        if (it == m_Lights.end()) throw std::runtime_error("Unknown light handle");
        m_SceneManager->destroyLight(it->second.Native);
        m_SceneManager->destroySceneNode(it->second.TransformNode);
        m_Lights.erase(it);
    }

    void OgreSceneManager::SetAmbientLight(const AmbientLightProperties& properties)
    {
        const Ogre::Vector3 direction(properties.HemisphereDirection.X,
            properties.HemisphereDirection.Y, properties.HemisphereDirection.Z);
        if (!(direction.squaredLength() > 0.0f)) throw std::invalid_argument("Ambient hemisphere direction cannot be zero");
        if (!(properties.EnvironmentScale >= 0.0f)) throw std::invalid_argument("Ambient environment scale must be non-negative");

        m_SceneManager->setAmbientLight(
            Ogre::ColourValue(properties.UpperColor.R, properties.UpperColor.G, properties.UpperColor.B),
            Ogre::ColourValue(properties.LowerColor.R, properties.LowerColor.G, properties.LowerColor.B),
            direction, properties.EnvironmentScale);
    }

    AmbientLightProperties OgreSceneManager::GetAmbientLight() const
    {
        const auto& upper = m_SceneManager->getAmbientLightUpperHemisphere();
        const auto& lower = m_SceneManager->getAmbientLightLowerHemisphere();
        const auto& direction = m_SceneManager->getAmbientLightHemisphereDir();
        return { { upper.r, upper.g, upper.b }, { lower.r, lower.g, lower.b },
            { direction.x, direction.y, direction.z }, upper.a };
    }

    SceneNode* OgreSceneManager::CreateNode(SceneNodeHandle handle, const std::string& name, SceneNodeHandle parent)
    {
        if (name.empty()) throw std::invalid_argument("Node name cannot be empty");
        if (m_NodesByName.contains(name)) throw std::runtime_error("Node already exists: " + name);

        Ogre::SceneNode* parentNode = parent == InvalidSceneNode ? m_SceneManager->getRootSceneNode() : RequireNode(parent);
        Ogre::SceneNode* native = parentNode->createChildSceneNode();
        try
        {
            if (handle != MakeSceneNodeHandle(name)) throw std::invalid_argument("Invalid node identity");
            if (m_Nodes.contains(handle)) throw std::runtime_error("Node handle collision");
            m_Nodes.emplace(handle, NodeRecord{ name, MakeUnique<OgreSceneNode>(native, m_SceneManager), native });
            try { m_NodesByName.emplace(name, handle); }
            catch (...) { m_Nodes.erase(handle); throw; }
            return m_Nodes.at(handle).Wrapper.get();
        }
        catch (...)
        {
            m_SceneManager->destroySceneNode(native);
            throw;
        }
    }

    SceneNodeHandle OgreSceneManager::GetNode(const std::string& name) const
    {
        auto it = m_NodesByName.find(name);
        return it == m_NodesByName.end() ? InvalidSceneNode : it->second;
    }

    SceneNode* OgreSceneManager::GetNode(SceneNodeHandle handle) const
    {
        auto it = m_Nodes.find(handle);
        return it == m_Nodes.end() ? nullptr : it->second.Wrapper.get();
    }

    Ogre::SceneNode* OgreSceneManager::RequireNode(SceneNodeHandle handle) const
    {
        auto it = m_Nodes.find(handle);
        if (it == m_Nodes.end()) throw std::runtime_error("Invalid scene node handle");
        return it->second.Native;
    }

    void OgreSceneManager::DestroyNode(SceneNodeHandle handle)
    {
        Ogre::SceneNode* native = RequireNode(handle);
        if (native->numChildren() || native->numAttachedObjects())
            throw std::runtime_error("Destroy child nodes and attached Items before destroying this node");
        m_SceneManager->destroySceneNode(native);
        m_NodesByName.erase(m_Nodes.at(handle).Name);
        m_Nodes.erase(handle);
    }

    Item* OgreSceneManager::CreateItem(SceneItemHandle handle, const std::string& name, Mesh& mesh)
    {
        if (name.empty()) throw std::invalid_argument("Item name cannot be empty");
        if (m_ItemsByName.contains(name)) throw std::runtime_error("Item already exists: " + name);

        const auto& nativeMesh = dynamic_cast<OgreMesh&>(mesh).GetOgreMesh();
        Ogre::Item* native = m_SceneManager->createItem(nativeMesh);
        try
        {
            if (handle != MakeSceneItemHandle(name)) throw std::invalid_argument("Invalid item identity");
            if (m_Items.contains(handle)) throw std::runtime_error("Item handle collision");
            m_Items.emplace(handle, ItemRecord{ name, MakeUnique<OgreItem>(native, m_SceneManager), native });
            try { m_ItemsByName.emplace(name, handle); }
            catch (...) { m_Items.erase(handle); throw; }
            return m_Items.at(handle).Wrapper.get();
        }
        catch (...)
        {
            m_SceneManager->destroyItem(native);
            throw;
        }
    }

    SceneItemHandle OgreSceneManager::GetItem(const std::string& name) const
    {
        auto it = m_ItemsByName.find(name);
        return it == m_ItemsByName.end() ? InvalidSceneItem : it->second;
    }

    Item* OgreSceneManager::GetItem(SceneItemHandle handle) const
    {
        auto it = m_Items.find(handle);
        return it == m_Items.end() ? nullptr : it->second.Wrapper.get();
    }

    Ogre::Item* OgreSceneManager::RequireItem(SceneItemHandle handle) const
    {
        auto it = m_Items.find(handle);
        if (it == m_Items.end()) throw std::runtime_error("Invalid scene item handle");
        return it->second.Native;
    }

    void OgreSceneManager::DestroyItem(SceneItemHandle handle)
    {
        Ogre::Item* native = RequireItem(handle);
        m_SceneManager->destroyItem(native);
        m_ItemsByName.erase(m_Items.at(handle).Name);
        m_Items.erase(handle);
    }

}
