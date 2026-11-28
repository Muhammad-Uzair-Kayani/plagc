#include "pch.h"
#include "SceneFactory.h"
#include "CommandSystem/SceneCommands.h"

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
		bool BeginRequest(const AssetStateRef& state, AssetState& previous)
		{
			previous = state->load(std::memory_order_acquire);
			if (previous == AssetState::ReleaseRequested)
				throw std::runtime_error("Asset release is still pending");
			if (previous != AssetState::Unloaded && previous != AssetState::Failed)
				return false;
			state->store(AssetState::Requested, std::memory_order_release);
			return true;
		}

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
		const SceneHandle handle = MakeSceneHandle(name);
		std::lock_guard lock(m_SceneMutex);
		auto it = m_RequestedScenes.find(handle);
		if (it == m_RequestedScenes.end())
			it = m_RequestedScenes.emplace(handle, SceneRequest{name, workerThreads, std::make_shared<std::atomic<AssetState>>(AssetState::Unloaded)}).first;
		auto& record = it->second;
		if (record.Name != name) throw std::runtime_error("Scene handle collision");
		AssetState previous;
		const auto state = record.State->load(std::memory_order_acquire);
		if (state == AssetState::Unloaded || state == AssetState::Failed)
        {
            record.WorkerThreads = workerThreads;
            record.Nodes.clear(); record.Items.clear(); record.Cameras.clear(); record.Lights.clear();
        }
		else if (record.WorkerThreads != workerThreads) throw std::runtime_error("Scene requested with different worker count");
		if (BeginRequest(record.State, previous))
		{
			try { SubmitCommand<CreateSceneCommand>(handle, name, workerThreads, record.State); }
			catch (...) { record.State->store(previous, std::memory_order_release); throw; }
		}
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

    SceneNodeHandle SceneFactory::CreateNode(SceneHandle scene, const std::string& name, SceneNodeHandle parent)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        if (parent != InvalidSceneNode) RequireAvailable(RequireObject(record.Nodes, parent));
        const auto handle = MakeSceneNodeHandle(name);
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
        const auto handle = MakeSceneItemHandle(name);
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
        const auto node = MakeSceneNodeHandle(name);
        const auto item = MakeSceneItemHandle(name);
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
        const auto handle = MakeSceneCameraHandle(name);
        auto& request = ReserveObject(record.Cameras, handle, name);
        try { SubmitCommand<CreateSceneCameraCommand>(scene, handle, name, fovYDegrees, nearClip, farClip, request.State); }
        catch (...) { request.State->store(AssetState::Unloaded, std::memory_order_release); throw; }
        return handle;
    }

    SceneLightHandle SceneFactory::CreatePointLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        const auto handle = MakeSceneLightHandle(name);
        auto& request = ReserveObject(record.Lights, handle, name);
        try { SubmitCommand<CreateSceneLightCommand>(scene, handle, name, LightType::Point, color, power, range, request.State); }
        catch (...) { request.State->store(AssetState::Unloaded, std::memory_order_release); throw; }
        return handle;
    }

    SceneLightHandle SceneFactory::CreateDirectionalLight(SceneHandle scene, const std::string& name, const LightColor& color, float power)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        const auto handle = MakeSceneLightHandle(name);
        auto& request = ReserveObject(record.Lights, handle, name);
        try { SubmitCommand<CreateSceneLightCommand>(scene, handle, name, LightType::Directional, color, power, 0.0f, request.State); }
        catch (...) { request.State->store(AssetState::Unloaded, std::memory_order_release); throw; }
        return handle;
    }

    SceneLightHandle SceneFactory::CreateSpotLight(SceneHandle scene, const std::string& name, const LightColor& color, float power, float range)
    {
        std::lock_guard lock(m_SceneMutex);
        RequireScene(scene);
        auto& record = m_RequestedScenes.at(scene);
        const auto handle = MakeSceneLightHandle(name);
        auto& request = ReserveObject(record.Lights, handle, name);
        try { SubmitCommand<CreateSceneLightCommand>(scene, handle, name, LightType::Spot, color, power, range, request.State); }
        catch (...) { request.State->store(AssetState::Unloaded, std::memory_order_release); throw; }
        return handle;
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

}
