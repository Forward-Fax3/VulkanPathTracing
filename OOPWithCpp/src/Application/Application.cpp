#include "Application.hpp"
#include "Renderer.hpp"

#include "BaseEvent.hpp"
#include "WindowCloseEvent.hpp"
#include "WindowResize.hpp"
#include "WindowMinimizeEvent.hpp"
#include "WindowRestoreEvent.hpp"
#include "WindowHDRStateChanged.hpp"
#include "KeyEvent.hpp"

#include <SDL3/SDL_keycode.h>

#include "Log.hpp"

#include "MainLayer.hpp"
#include "ImGuiLayer.hpp"


namespace OWC
{
	Application* Application::s_Instance = nullptr;

	Application::Application(std::bitset<2>& runFlags)
		: m_RunFlags(runFlags)
	{
		if (!s_Instance)
			s_Instance = this;
		else
			Log<LogLevel::Critical>("Application instance already exists!");

		WindowProperties props {
			.Title = u8"OOP With Cpp",
			.Width = 1280,
			.Height = 720
		};

		m_Window = std::make_unique<Window>(props);
		m_Window->SetEventCallback([](BaseEvent& e) { s_Instance->OnEvent(e); });
		Graphics::Renderer::Init();
		m_LayerStack = std::make_unique<LayerStack>();
		PushLayer(std::make_shared<MainLayer>(m_ImGuiEnabled));
		const auto imGui = std::make_shared<ImGuiLayer>();
		m_ImGuiLayer = imGui;
		PushOverlay(imGui);
	}

	Application::~Application()
	{
		m_LayerStack->ClearLayers();
		m_ImGuiLayer.reset();
		Graphics::Renderer::Shutdown();
		s_Instance = nullptr;
	}

	void Application::Run()
	{
		while (m_RunFlags.test(0)) // While application is running
		{
			m_Window->Update();
			if (!m_RunFlags.test(0) || m_Window->IsWindowMinimized())
				continue;

			if (!m_Window->GetGraphicsContext().SwapPresentImage())
			{
				// Static display passes record swapchain image views. Rebuild them with the swapchain.
				WindowResize resize(m_Window->GetWidth(), m_Window->GetHeight());
				OnEvent(resize);
				continue;
			}

			const auto now = std::chrono::high_resolution_clock::now();
			m_DeltaTime = std::chrono::duration<f32, std::milli>(now - m_LastTime).count();
			m_LastTime = now;

			m_LayerStack->OnUpdate();

			if (m_ImGuiEnabled)
			{
				ImGuiLayer::Begin();
				m_LayerStack->ImGuiRender();
				m_ImGuiLayer->End();
			}

			Graphics::Renderer::FinishRender();
			m_IsFirstFrame = false;
		}
		Graphics::Renderer::WaitForGPUIdle();
	}

	void Application::OnEvent(BaseEvent& event) const
	{
		EventDispatcher dispatcher(event);

		dispatcher.Dispatch<WindowCloseEvent>([](const WindowCloseEvent&) {
			s_Instance->Stop();
			return true;
			});

		dispatcher.Dispatch<WindowResize>([](const WindowResize& e) {
			s_Instance->m_Window->Resize(e.GetWidth(), e.GetHeight());
			return false;
			});

		dispatcher.Dispatch<WindowMinimize>([](const WindowMinimize&) {
			s_Instance->m_Window->Minimize();
			return false;
			});

		dispatcher.Dispatch<WindowRestore>([](const WindowRestore&) {
			if (!s_Instance->m_Window->IsWindowMinimized())
				return true;
			s_Instance->m_Window->Restore();
			s_Instance->m_LastTime = std::chrono::high_resolution_clock::now();
			return false;
			});

		dispatcher.Dispatch<WindowHDRStateChanged>([](const WindowHDRStateChanged&) {
			s_Instance->m_Window->RecreateSwapchain();
			return false; // TODO: make so this can be true. This has to be false at the moment so that both CPU and GPU ray travers can recreate their render passes that render to the swap chain.
			});

		dispatcher.Dispatch<KeyPressedEvent>([](const KeyPressedEvent& e) {
			if (!s_Instance->m_KeyStates[e.GetKeycode()])
			{
				s_Instance->m_KeyStates[e.GetKeycode()] = true;
			}
			else return true; // key repeat, event handled

			// close application on pressing ESC key
			if (e.GetKeycode() == SDLK_ESCAPE)
			{
				s_Instance->Stop();
				return true;
			}
			if (e.GetKeycode() == SDLK_F5)
			{
				s_Instance->Restart();
				return true;
			}
			if (e.GetKeycode() == SDLK_F8)
			{
				s_Instance->m_ImGuiEnabled = !s_Instance->m_ImGuiEnabled;
				return true;
			}
			if (e.GetKeycode() == SDLK_F11)
			{
				s_Instance->m_Window->ToggleFullScreen();
				return true;
			}
			return false;
			});

		dispatcher.Dispatch<KeyReleased>([](const KeyReleased& e) {
			s_Instance->m_KeyStates[e.GetKeycode()] = false;
			return false;
			});

		if (event.HasBeenHandled())
			return;

		m_LayerStack->OnEvent(event);
	}
} // namespace OWC
