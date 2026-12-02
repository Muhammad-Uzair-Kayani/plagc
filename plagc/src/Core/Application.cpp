#include "pch.h"
#include "Application.h"
#include "Config.h"
#include "AssetManager/ResourceFactory.h"
#include "AssetManager/SceneFactory.h"
#include "AssetManager/CompositorFactory.h"
#include "AssetManager/RenderingConfiguration.h"
#include "AssetManager/PBSMaterialFactory.h"
#include "AssetManager/UnlitMaterialFactory.h"
#include "AssetManager/CameraFactory.h"
#include "AssetManager/DirectionalLightFactory.h"
#include "AssetManager/PointLightFactory.h"
#include "AssetManager/SpotLightFactory.h"
#include "AssetManager/AreaLightFactory.h"
#include "AssetManager/MeshFactory.h"
#include "AssetManager/TextureFactory.h"
#include "CommandSystem/CommandAllocator.h"


namespace plagc
{

	Application::Application()
	{
		try { Initialize(); }
		catch (...) { Shutdown(); throw; }
	}


	Application::~Application() noexcept
	{
		Shutdown();
	}

	void Application::Initialize()
	{
		m_EventBus = MakeUnique<EventBus>(2048);

		m_WindowCloseReqHandle = m_EventBus->Subscribe<WindowCloseRequestEvent>(std::bind(&Application::OnWindowShouldClose, this, std::placeholders::_1));
		m_WindowClosedHandle = m_EventBus->Subscribe<WindowClosedEvent>(std::bind(&Application::OnWindowShouldClose, this, std::placeholders::_1));

		GET_PLATFROM() == Platform::Windows ? CORE_DEBUG("PLATFROM WINDOWS") : CORE_DEBUG("None");
		GET_RENDERING_API() == RenderingAPI::DirectX ? CORE_DEBUG("PLATFROM DirectX") : CORE_DEBUG("None");
		
		WindowBuilder windowBuilder;
		m_Window = windowBuilder.Width(1280).Height(720).Name("plagc").Vsync(false).FullScreen(false).CallBack(
			std::bind(&EventBus::PushEvent, m_EventBus.get(), std::placeholders::_1)
		).Build();

		CommandAllocator::Initialize();

		RendererBuilder rendererBuilder;
		m_Renderer = rendererBuilder.WindowHandle(m_Window.get())
			.ReadIndex(&m_PingPongBuffer.GetReadIndex())
			.Build();

		ResourceFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		SceneFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		CompositorFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		RenderingConfiguration::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		PBSMaterialFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		UnlitMaterialFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		CameraFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		DirectionalLightFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		PointLightFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		SpotLightFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		AreaLightFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		MeshFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());
		TextureFactory::Get().Initialize(m_PingPongBuffer.GetWriteIndex());

	}

	void Application::Shutdown()
	{
		if (m_Shutdown) return;
		m_Running = false;
		// External producers must already be stopped; never join from an EventBus callback.
		m_JobSystem.ShutDown(true);
		// Renderer discards queued commands and destroys scenes, materials and resources.
		m_Renderer.reset();
		m_World.Shutdown();
		TextureFactory::Get().Shutdown();
		MeshFactory::Get().Shutdown();
		AreaLightFactory::Get().Shutdown();
		SpotLightFactory::Get().Shutdown();
		PointLightFactory::Get().Shutdown();
		DirectionalLightFactory::Get().Shutdown();
		CameraFactory::Get().Shutdown();
		UnlitMaterialFactory::Get().Shutdown();
		PBSMaterialFactory::Get().Shutdown();
		RenderingConfiguration::Get().Shutdown();
		CompositorFactory::Get().Shutdown();
		SceneFactory::Get().Shutdown();
		ResourceFactory::Get().Shutdown();
		CommandAllocator::Shutdown();
		m_Shutdown = true;
		CORE_TRACE("Shutting Down Application");
	}

	void Application::OnUpdate()
	{
		
	}


	bool Application::OnWindowShouldClose(Event& e)
	{

		if (e.GetType() == EventType::WindowCloseRequest)
		{
			
			Owner<Event> _e = MakeUnique<WindowClosedEvent>();
			m_EventBus->PushEvent(std::move(_e));

		}
		else if (e.GetType() == EventType::WindowClosed)
		{
			m_Running = false;
		}

		return true;
	}



	void Application::Run()
	{
		CORE_DEBUG("RUNNING APPLICATION");
		try
		{
			while (m_Running)
			{
				OnUpdate();
				m_Window->OnUpdate();
				m_EventBus->OnUpdate();
				if (m_Running)
				{
					m_World.OnUpdate();
                    OnUIFrame(m_PingPongBuffer.GetWriteIndex());
					m_Renderer->OnUpdate();
				}
			}
		}
		catch (...)
		{
			Shutdown();
			throw;
		}
		Shutdown();
	}
}