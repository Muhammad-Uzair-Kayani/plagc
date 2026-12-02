#pragma once
#include "Core.h"
#include "EventSystem/Event.h"
#include "EventSystem/EventBus.h"
#include "Contracts/Platforms/Window.h"
#include "EventSystem/WindowEvent.h"
#include "JobSystem/JobSystem.h"
#include "Contracts/RenderSystem/Renderer.h"
#include "Contracts/RenderSystem/MaterialSystem.h"
#include "Contracts/RenderSystem/SceneManager.h"
#include "PingPong/PingPongBuffer.h"
#include "ECS/World.h"

#include <vector>

namespace plagc
{
	class Application
	{

	public:

		Application();
		virtual ~Application() noexcept;

		void Run();

		bool OnWindowShouldClose(Event& e);

	private:

		void Initialize();

		virtual void OnUpdate();
        virtual void OnUIFrame(RenderFrame&) {}


	protected:

		GLFWwindow* GetWindow() const noexcept { return m_Window->GetNativeWindow(); }

		// Stop producers and shut down application-owned systems.
		void Shutdown();
		Owner<EventBus> m_EventBus;

	private:

		SubscriptionHandler<WindowCloseRequestEvent> m_WindowCloseReqHandle;
		SubscriptionHandler<WindowClosedEvent> m_WindowClosedHandle;
		Owner<Window> m_Window;
		
		PingPongBuffer m_PingPongBuffer;
		Owner<Renderer> m_Renderer;

	protected:

		JobSystem m_JobSystem;
		World m_World;


	private:

		bool m_Running = true;
		bool m_Shutdown = false;

	};

	Owner<Application> CreateApplication();

}


