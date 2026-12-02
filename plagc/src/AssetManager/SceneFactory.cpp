#include "pch.h"
#include "SceneFactory.h"
#include "CommandSystem/SceneCommands.h"
#include "CommandSystem/TypedSceneCommands.h"
#include <cmath>

#include <stdexcept>
#include <utility>

namespace plagc
{
    SceneFactory& SceneFactory::Get()
    {
        static SceneFactory sceneFactory;
        return sceneFactory;
    }

    void SceneFactory::Initialize(RenderFrame& writeFrame)
    {
        if (m_WriteFrame) throw std::logic_error("SceneFactory already initialized");
        m_WriteFrame = &writeFrame;
    }

    void SceneFactory::Shutdown() noexcept
    {
        m_RequestedScenes.clear();
        m_WriteFrame = nullptr;
    }

    template<typename T, typename... Args>
    void SceneFactory::SubmitCommand(Args&&... args)
    {
        if (!m_WriteFrame) throw std::logic_error("SceneFactory is not initialized");
        auto& allocator = CommandAllocator::Get();
        auto* command = allocator.Allocate<T>(std::forward<Args>(args)...);
        try
        {
            if (!m_WriteFrame->PushCommand(command)) throw std::runtime_error("Render command queue is full");
        }
        catch (...)
        {
            allocator.DeAllocate(command);
            throw;
        }
    }

    void SceneFactory::RequireScene(SceneHandle scene) const
    {
        const auto it = m_RequestedScenes.find(scene);
        if (it == m_RequestedScenes.end()) throw std::invalid_argument("Unknown scene handle");
        const auto state = it->second.State->load(std::memory_order_acquire);
        if (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready)
            throw std::runtime_error("Scene is not available");
    }

	namespace
	{

		bool BeginRelease(const AssetStateRef& state)
		{
			const auto previous = state->load(std::memory_order_acquire);
			if (previous == AssetState::Unloaded || previous == AssetState::ReleaseRequested)
				return false;
			if (previous == AssetState::Failed)
			{
				state->store(AssetState::Unloaded, std::memory_order_release);
				return false;
			}
			if (previous != AssetState::Ready)
				throw std::runtime_error("Wait until the asset request completes before releasing it");
			state->store(AssetState::ReleaseRequested, std::memory_order_release);
			return true;
		}
	}

    SceneHandle SceneFactory::CreateScene(const std::string& name, std::size_t workerThreads)
    {
        if (name.empty()) throw std::invalid_argument("Scene name cannot be empty");
        std::lock_guard lock(m_SceneMutex);
        for (const auto& [id, record] : m_RequestedScenes)
        {
            if (record.Name != name) continue;
            auto state=record.State->load();
            if (state==AssetState::Unloaded || state==AssetState::Failed) continue;
            if (state==AssetState::ReleaseRequested) throw std::runtime_error("Scene release pending");
            if (record.WorkerThreads!=workerThreads) throw std::runtime_error("Scene requested with different worker count");
            return id;
        }
        const SceneHandle handle{NextSceneObjectIdentity()};
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        m_RequestedScenes.emplace(handle,SceneRequest{name,workerThreads,state});
        try { SubmitCommand<CreateSceneCommand>(handle,name,workerThreads,state); }
        catch (...) { m_RequestedScenes.erase(handle); throw; }
        return handle;
    }

	void SceneFactory::DestroyScene(SceneHandle scene)
	{
		std::lock_guard lock(m_SceneMutex);
		auto it = m_RequestedScenes.find(scene);
		if (it == m_RequestedScenes.end()) throw std::invalid_argument("Unknown scene handle");
		const auto& state = it->second.State;
		if (BeginRelease(state))
		{
			try { SubmitCommand<DestroySceneCommand>(scene, state); }
			catch (...) { state->store(AssetState::Ready, std::memory_order_release); throw; }
		}
	}

	void SceneFactory::SetActiveScene(SceneHandle scene)
	{
		std::lock_guard lock(m_SceneMutex);
		auto it = m_RequestedScenes.find(scene);
		if (it == m_RequestedScenes.end()) throw std::invalid_argument("Unknown scene handle");
		const auto state = it->second.State->load(std::memory_order_acquire);
		if (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready)
			throw std::runtime_error("Scene is not available for activation");
		SubmitCommand<SetActiveSceneCommand>(scene);
	}

	void SceneFactory::SetActiveScene(SceneHandle scene, const std::string& cameraName, const WorkspaceConfig& config)
	{
		std::lock_guard lock(m_SceneMutex);
		auto it = m_RequestedScenes.find(scene);
		if (it == m_RequestedScenes.end()) throw std::invalid_argument("Unknown scene handle");
		const auto state = it->second.State->load(std::memory_order_acquire);
		if (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready)
			throw std::runtime_error("Scene is not available for activation");
		SubmitCommand<SetActiveSceneCommand>(scene, cameraName, config);
	}

	AssetState SceneFactory::GetSceneState(SceneHandle scene) const
	{
		std::lock_guard lock(m_SceneMutex);
		const auto it = m_RequestedScenes.find(scene);
		return it == m_RequestedScenes.end() ? AssetState::Unloaded : it->second.State->load(std::memory_order_acquire);
	}

    AssetState SceneFactory::ObjectState(const ObjectRequest& record)
    {
        if (record.Release && record.Release->load(std::memory_order_acquire) == AssetState::ReleaseRequested)
            return AssetState::ReleaseRequested;
        return record.State->load(std::memory_order_acquire);
    }

    SceneFactory::ObjectRequest& SceneFactory::RequireObject(ObjectRequests& records, std::uint64_t handle)
    {
        auto it = records.find(handle);
        if (it == records.end()) throw std::invalid_argument("Unknown scene object handle");
        return it->second;
    }

    void SceneFactory::RequireAvailable(const ObjectRequest& record)
    {
        const auto state = ObjectState(record);
        if (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready)
            throw std::runtime_error("Scene object is not available");
    }

    SceneFactory::ObjectRequest& SceneFactory::ReserveObject(ObjectRequests& records, std::uint64_t handle, const std::string& name)
    {
        if (name.empty()) throw std::invalid_argument("Scene object name cannot be empty");
        for (const auto& [id, record] : records)
            if (id != handle && record.Name == name && ObjectState(record) != AssetState::Unloaded && ObjectState(record) != AssetState::Failed)
                throw std::runtime_error("Scene object name already in use: " + name);
        auto it = records.find(handle);
        if (it != records.end())
        {
            if (it->second.Name != name) throw std::runtime_error("Scene object handle collision");
            const auto state = ObjectState(it->second);
            if (state != AssetState::Unloaded && state != AssetState::Failed)
                throw std::runtime_error("Scene object already exists or has a pending request: " + name);
        }
        ObjectRequest request{ name, std::make_shared<std::atomic<AssetState>>(AssetState::Requested), {} };
        return records.insert_or_assign(handle, std::move(request)).first->second;
    }

    AssetStateRef SceneFactory::ReserveRelease(ObjectRequest& record)
    {
        const auto state = ObjectState(record);
        if (state == AssetState::Unloaded || state == AssetState::ReleaseRequested)
            throw std::runtime_error("Scene object is already released or pending release");
        record.Release = std::make_shared<std::atomic<AssetState>>(AssetState::ReleaseRequested);
        return record.Release;
    }

    AssetState SceneFactory::GetObjectState(SceneHandle scene, std::uint64_t handle, ObjectRequests SceneRequest::* records) const
    {
        std::lock_guard lock(m_SceneMutex);
        auto it = m_RequestedScenes.find(scene);
        if (it == m_RequestedScenes.end()) return AssetState::Unloaded;
        const auto& map = it->second.*records;
        auto object = map.find(handle);
        if (object == map.end()) return AssetState::Unloaded;
        auto state = it->second.State->load(std::memory_order_acquire);
        if (state == AssetState::Unloaded || state == AssetState::Failed || state == AssetState::ReleaseRequested) return state;
        return ObjectState(object->second);
    }

    template<class H, class F>
    H SceneFactory::AttachComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name,
        ObjectRequests SceneRequest::* objects, std::optional<LightType> type, F submit)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        auto target = node;
        AssetStateRef newNode;
        H object{NextSceneObjectIdentity()};
        auto& request = ReserveObject(record.*objects, object, name);
        request.Type = type;
        try
        {
            if (target) RequireAvailable(RequireObject(record.Nodes, target));
            else
            {
                target = SceneNodeHandle{NextSceneObjectIdentity()};
                newNode = ReserveObject(record.Nodes, target, name).State;
            }
            submit(target, newNode, object, request.State);
        }
        catch (...)
        {
            request.State->store(AssetState::Unloaded);
            if (newNode) newNode->store(AssetState::Unloaded);
            throw;
        }
        node = target;
        return object;
    }

    SceneItemHandle SceneFactory::AttachMeshComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name,
        ResourceHandle mesh, MaterialHandle material, bool shadows)
    {
        if (mesh == InvalidResource) throw std::invalid_argument("Expected a mesh resource");
        return AttachComponent<SceneItemHandle>(scene, node, name, &SceneRequest::Items, {}, [&](auto target, auto newNode, auto item, auto state) {
            SubmitCommand<AttachSceneComponentCommand<CreateSceneItemCommand>>(scene, target, name, newNode,
                scene, item, name, mesh, target, material, shadows, state);
        });
    }

    SceneCameraHandle SceneFactory::AttachCameraComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name,
        float fov, float nearClip, float farClip)
    {
        RenderingValidation::Clip(nearClip, farClip, true);
        if (!(fov > 0 && fov < 179)) throw std::invalid_argument("Invalid FOV");
        return AttachComponent<SceneCameraHandle>(scene, node, name, &SceneRequest::Cameras, {}, [&](auto target, auto newNode, auto camera, auto state) {
            SubmitCommand<AttachSceneComponentCommand<CreateSceneCameraCommand>>(scene, target, name, newNode,
                scene, camera, name, fov, nearClip, farClip, state, target);
        });
    }

    SceneLightHandle SceneFactory::AttachLightComponent(SceneHandle scene, SceneNodeHandle& node, const std::string& name,
        LightType type, const LightColor& color, float power, float range)
    {
        RenderingValidation::NonNegative({color.R, color.G, color.B, power});
        if (type != LightType::Directional) RenderingValidation::Positive({range});
        return AttachComponent<SceneLightHandle>(scene, node, name, &SceneRequest::Lights, type, [&](auto target, auto newNode, auto light, auto state) {
            SubmitCommand<AttachSceneComponentCommand<CreateSceneLightCommand>>(scene, target, name, newNode,
                scene, light, name, type, color, power, range, state, target);
        });
    }

    SceneNodeHandle SceneFactory::CreateNode(SceneHandle scene, const std::string& name, SceneNodeHandle parent)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        if (parent != InvalidSceneNode) RequireAvailable(RequireObject(record.Nodes, parent));
        const SceneNodeHandle handle{NextSceneObjectIdentity()};
        auto& request = ReserveObject(record.Nodes, handle, name);
        try { SubmitCommand<CreateSceneNodeCommand>(scene, handle, name, parent, request.State); }
        catch (...) { request.State->store(AssetState::Unloaded, std::memory_order_release); throw; }
        return handle;
    }

    SceneItemHandle SceneFactory::CreateItem(SceneHandle scene, const std::string& name, ResourceHandle mesh, SceneNodeHandle node, MaterialHandle material, bool castShadows)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        if (node != InvalidSceneNode) RequireAvailable(RequireObject(record.Nodes, node));
        const SceneItemHandle handle{NextSceneObjectIdentity()};
        auto& request = ReserveObject(record.Items, handle, name);
        try { SubmitCommand<CreateSceneItemCommand>(scene, handle, name, mesh, node, material, castShadows, request.State); }
        catch (...) { request.State->store(AssetState::Unloaded, std::memory_order_release); throw; }
        return handle;
    }

    SceneMeshHandles SceneFactory::CreateMeshItem(SceneHandle scene, const std::string& name, ResourceHandle mesh, MaterialHandle material, bool castShadows)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        const SceneNodeHandle node{NextSceneObjectIdentity()};
        const SceneItemHandle item{NextSceneObjectIdentity()};
        auto& nodeRequest = ReserveObject(record.Nodes, node, name);
        ObjectRequest* itemRequest = nullptr;
        try
        {
            itemRequest = &ReserveObject(record.Items, item, name);
            SubmitCommand<CreateSceneMeshCommand>(scene, node, item, name, mesh, material, castShadows, nodeRequest.State, itemRequest->State);
        }
        catch (...)
        {
            nodeRequest.State->store(AssetState::Unloaded, std::memory_order_release);
            if (itemRequest) itemRequest->State->store(AssetState::Unloaded, std::memory_order_release);
            throw;
        }
        return { node, item };
    }

    SceneCameraHandle SceneFactory::CreateCamera(SceneHandle scene, const std::string& name, float fovYDegrees, float nearClip, float farClip)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        if (!std::isfinite(fovYDegrees) || !std::isfinite(nearClip) || !std::isfinite(farClip) || !(fovYDegrees > 0 && fovYDegrees < 179 && nearClip > 0 && (farClip == 0 || farClip > nearClip))) throw std::invalid_argument("Invalid camera projection");
        const SceneCameraHandle handle{NextSceneObjectIdentity()};
        auto& request = ReserveObject(record.Cameras, handle, name);
        try { SubmitCommand<CreateSceneCameraCommand>(scene, handle, name, fovYDegrees, nearClip, farClip, request.State); }
        catch (...) { request.State->store(AssetState::Unloaded, std::memory_order_release); throw; }
        return handle;
    }

    SceneLightHandle SceneFactory::CreatePointLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range)
    { return CreateLightRequest(scene,name,LightType::Point,color,power,range); }
    SceneLightHandle SceneFactory::CreateDirectionalLight(SceneHandle scene, const std::string& name, const LightColor& color, float power)
    { return CreateLightRequest(scene,name,LightType::Directional,color,power,0.0f); }
    SceneLightHandle SceneFactory::CreateSpotLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range)
    { return CreateLightRequest(scene,name,LightType::Spot,color,power,range); }
    SceneLightHandle SceneFactory::CreateLightRequest(SceneHandle scene, const std::string& name, LightType type, const LightColor& color, float power, float range)
    {
        for (float v : {color.R,color.G,color.B,power}) if (!std::isfinite(v) || v < 0) throw std::invalid_argument("Invalid light color/power");
        if (type != LightType::Directional && (!std::isfinite(range) || range <= 0)) throw std::invalid_argument("Invalid light range");
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        const SceneLightHandle handle{NextSceneObjectIdentity()};
        auto& request = ReserveObject(record.Lights, handle, name);
        request.Type = type;
        try { SubmitCommand<CreateSceneLightCommand>(scene,handle,name,type,color,power,range,request.State); }
        catch (...) { request.State->store(AssetState::Unloaded); throw; }
        return handle;
    }
    AssetStateRef SceneFactory::ConfigureCamera(SceneHandle scene, SceneCameraHandle camera, std::function<void(Camera&)> fn)
    {
        std::lock_guard lock(m_SceneMutex); RequireScene(scene);
        RequireAvailable(RequireObject(m_RequestedScenes.at(scene).Cameras,camera));
        auto ticket = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        SubmitCommand<ConfigureCameraCommand>(scene,camera,std::move(fn),ticket); return ticket;
    }
    AssetStateRef SceneFactory::ConfigureLight(SceneHandle scene, SceneLightHandle light, LightType type, std::function<void(Light&)> fn)
    {
        std::lock_guard lock(m_SceneMutex); RequireScene(scene);
        auto& request = RequireObject(m_RequestedScenes.at(scene).Lights,light);
        RequireAvailable(request);
        if (request.Type != type) throw std::invalid_argument("Incorrect light type");
        auto ticket = std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        SubmitCommand<ConfigureLightCommand>(scene,light,type,std::move(fn),ticket); return ticket;
    }
    void SceneFactory::DestroyTypedLight(SceneHandle scene, SceneLightHandle light, LightType type)
    {
        std::lock_guard lock(m_SceneMutex); RequireScene(scene);
        auto& request = RequireObject(m_RequestedScenes.at(scene).Lights,light);
        if (request.Type != type) throw std::invalid_argument("Incorrect light type");
        auto release = ReserveRelease(request);
        try { SubmitCommand<DestroySceneLightCommand>(scene,light,request.State,release,type); }
        catch (...) { request.Release.reset(); throw; }
    }
    AssetState SceneFactory::GetTypedLightState(SceneHandle scene, SceneLightHandle light, LightType type) const
    {
        std::lock_guard lock(m_SceneMutex);
        auto s = m_RequestedScenes.find(scene);
        if (s == m_RequestedScenes.end()) return AssetState::Unloaded;
        auto i = s->second.Lights.find(light.Value);
        if (i == s->second.Lights.end() || i->second.Type != type) return AssetState::Unloaded;
        auto state = s->second.State->load();
        if (state != AssetState::Requested && state != AssetState::Loading && state != AssetState::Ready) return state;
        return ObjectState(i->second);
    }

    void SceneFactory::DestroyNode(SceneHandle scene, SceneNodeHandle node)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& request = RequireObject(m_RequestedScenes.at(scene).Nodes, node);
        auto release = ReserveRelease(request);
        try { SubmitCommand<DestroySceneNodeCommand>(scene, node, request.State, release); }
        catch (...) { request.Release.reset(); throw; }
    }

    void SceneFactory::DestroyItem(SceneHandle scene, SceneItemHandle item)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& request = RequireObject(m_RequestedScenes.at(scene).Items, item);
        auto release = ReserveRelease(request);
        try { SubmitCommand<DestroySceneItemCommand>(scene, item, request.State, release); }
        catch (...) { request.Release.reset(); throw; }
    }

    void SceneFactory::DestroyMesh(SceneHandle scene, SceneItemHandle item, SceneNodeHandle node)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        auto& itemRequest = RequireObject(record.Items, item);
        auto& nodeRequest = RequireObject(record.Nodes, node);
        auto itemRelease = ReserveRelease(itemRequest);
        bool reservedNode = false;
        try
        {
            auto nodeRelease = ReserveRelease(nodeRequest);
            reservedNode = true;
            SubmitCommand<DestroySceneMeshCommand>(scene, item, node, itemRequest.State, itemRelease, nodeRequest.State, nodeRelease);
        }
        catch (...)
        {
            itemRequest.Release.reset();
            if (reservedNode) nodeRequest.Release.reset();
            throw;
        }
    }

    void SceneFactory::DestroyCamera(SceneHandle scene, SceneCameraHandle camera)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& request = RequireObject(m_RequestedScenes.at(scene).Cameras, camera);
        auto release = ReserveRelease(request);
        try { SubmitCommand<DestroySceneCameraCommand>(scene, camera, request.State, release); }
        catch (...) { request.Release.reset(); throw; }
    }

    void SceneFactory::DestroyLight(SceneHandle scene, SceneLightHandle light)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& request = RequireObject(m_RequestedScenes.at(scene).Lights, light);
        auto release = ReserveRelease(request);
        try { SubmitCommand<DestroySceneLightCommand>(scene, light, request.State, release); }
        catch (...) { request.Release.reset(); throw; }
    }

    void SceneFactory::SetNodeTransform(SceneHandle scene, SceneNodeHandle node, const SceneVector3& position, const SceneVector3& scale, float w, float x, float y, float z)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        RequireAvailable(RequireObject(m_RequestedScenes.at(scene).Nodes, node));
        SubmitCommand<SetSceneNodeTransformCommand>(scene, node, position, scale, w, x, y, z);
    }

    void SceneFactory::SetCameraTransform(SceneHandle scene, SceneCameraHandle camera, const CameraVector3& position, const CameraVector3& direction)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        RequireAvailable(RequireObject(m_RequestedScenes.at(scene).Cameras, camera));
        SubmitCommand<SetSceneCameraTransformCommand>(scene, camera, position, direction);
    }

    void SceneFactory::SetLightTransform(SceneHandle scene, SceneLightHandle light, const LightVector3& position, const LightVector3& direction)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        RequireAvailable(RequireObject(m_RequestedScenes.at(scene).Lights, light));
        SubmitCommand<SetSceneLightTransformCommand>(scene, light, position, direction);
    }

    void SceneFactory::SetMaterial(SceneHandle scene, SceneItemHandle item, MaterialHandle material)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        RequireAvailable(RequireObject(m_RequestedScenes.at(scene).Items, item));
        SubmitCommand<SetSceneItemMaterialCommand>(scene, item, material);
    }

    void SceneFactory::AttachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        RequireAvailable(RequireObject(record.Nodes, node));
        RequireAvailable(RequireObject(record.Items, item));
        SubmitCommand<SetSceneItemAttachmentCommand>(scene, node, item, true);
    }

    void SceneFactory::DetachItem(SceneHandle scene, SceneNodeHandle node, SceneItemHandle item)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        RequireAvailable(RequireObject(record.Nodes, node));
        RequireAvailable(RequireObject(record.Items, item));
        SubmitCommand<SetSceneItemAttachmentCommand>(scene, node, item, false);
    }

    void SceneFactory::SetActiveScene(SceneHandle scene, SceneCameraHandle camera, const WorkspaceConfig& config)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& request = RequireObject(m_RequestedScenes.at(scene).Cameras, camera);
        RequireAvailable(request);
        SubmitCommand<SetActiveSceneCommand>(scene, camera, config);
    }

    AssetState SceneFactory::GetNodeState(SceneHandle scene, SceneNodeHandle handle) const
    {
        return GetObjectState(scene, handle, &SceneRequest::Nodes);
    }

    AssetState SceneFactory::GetItemState(SceneHandle scene, SceneItemHandle handle) const
    {
        return GetObjectState(scene, handle, &SceneRequest::Items);
    }

    AssetState SceneFactory::GetCameraState(SceneHandle scene, SceneCameraHandle handle) const
    {
        return GetObjectState(scene, handle, &SceneRequest::Cameras);
    }

    AssetState SceneFactory::GetLightState(SceneHandle scene, SceneLightHandle handle) const
    {
        return GetObjectState(scene, handle, &SceneRequest::Lights);
    }

    AssetStateRef SceneFactory::ConfigureItem(SceneHandle scene, SceneItemHandle item, std::function<void(Item&,RenderContext&)> fn)
    {
        std::lock_guard lock(m_SceneMutex); RequireScene(scene);
        RequireAvailable(RequireObject(m_RequestedScenes.at(scene).Items,item));
        auto state=std::make_shared<std::atomic<AssetState>>(AssetState::Requested);
        SubmitCommand<ConfigureItemCommand>(scene,item,std::move(fn),state); return state;
    }
    AssetStateRef SceneFactory::SetSubMaterial(SceneHandle scene, SceneItemHandle item, std::size_t index, MaterialHandle material)
    {
        if (!material) throw std::invalid_argument("Invalid material handle");
        return ConfigureItem(scene,item,[index,material](Item& object,RenderContext& ctx) {
            auto* m=ctx.GetMaterialSystem().GetMaterial(material);
            if (!m) throw std::invalid_argument("Unknown material");
            object.SetSubMaterial(index,*m);
        });
    }
    AssetStateRef SceneFactory::SetItemCastShadows(SceneHandle scene, SceneItemHandle item, bool enabled)
    { return ConfigureItem(scene,item,[enabled](Item& v,RenderContext&) { v.SetCastShadows(enabled); }); }
    AssetStateRef SceneFactory::SetItemVisible(SceneHandle scene, SceneItemHandle item, bool visible)
    {  return ConfigureItem(scene,item,[visible](Item& v,RenderContext&) {  v.SetVisible(visible); }); }
    AssetStateRef SceneFactory::SetItemVisibilityFlags(SceneHandle scene, SceneItemHandle item, std::uint32_t flags)
    {  return ConfigureItem(scene,item,[flags](Item& v,RenderContext&) {  v.SetVisibilityFlags(flags); }); }
    AssetStateRef SceneFactory::SetItemLightMask(SceneHandle scene, SceneItemHandle item, std::uint32_t mask)
    {  return ConfigureItem(scene,item,[mask](Item& v,RenderContext&) {  v.SetLightMask(mask); }); }
    AssetStateRef SceneFactory::SetItemRenderQueueGroup(SceneHandle scene, SceneItemHandle item, std::uint8_t group)
    {  return ConfigureItem(scene,item,[group](Item& v,RenderContext&) {  v.SetRenderQueueGroup(group); }); }
    AssetStateRef SceneFactory::SetItemRenderQueueSubGroup(SceneHandle scene, SceneItemHandle item, std::uint8_t group)
    {  return ConfigureItem(scene,item,[group](Item& v,RenderContext&) {  v.SetRenderQueueSubGroup(group); }); }
    AssetStateRef SceneFactory::SetItemRenderingDistance(SceneHandle scene, SceneItemHandle item, float distance)
    { if (!std::isfinite(distance) || distance < 0) throw std::invalid_argument("Invalid rendering distance"); return ConfigureItem(scene,item,[distance](Item& v,RenderContext&) { if (!std::isfinite(distance) || distance < 0) throw std::invalid_argument("Invalid rendering distance"); v.SetRenderingDistance(distance); }); }

}
