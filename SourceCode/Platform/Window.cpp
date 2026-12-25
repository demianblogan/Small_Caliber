#include "Platform/Window.h"

#include "Core/Logging/Log.h"
#include "Input/InputDevices.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <cstdint>
#include <format>
#include <optional>

namespace SmallCaliber::Platform
{
    using namespace Core;

    // SDL numbers the keys by the USB standard, as Input::Key does, so its codes only have to be cast.
    static_assert(static_cast<int>(Input::Key::W) == SDL_SCANCODE_W);
    static_assert(Input::KeyCount == SDL_SCANCODE_COUNT);

    namespace
    {
        // Empty for a button that the game does not use.
        std::optional<Input::MouseButton> ConvertToMouseButton(std::uint8_t button)
        {
            switch (button)
            {
                case SDL_BUTTON_LEFT:
                    return Input::MouseButton::Left;
                case SDL_BUTTON_RIGHT:
                    return Input::MouseButton::Right;
                default:
                    return std::nullopt;
            }
        }

        // The size of the window outside full screen: three quarters of the screen in each direction.
        WindowSize CalculateWindowedSize()
        {
            const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
            if (desktop == nullptr)
                return WindowSize{.width = 1280, .height = 720};

            return WindowSize{.width = desktop->w * 3 / 4, .height = desktop->h * 3 / 4};
        }
    }

    std::expected<Window, std::string> Window::Create(const std::string& title)
    {
        // Without HIGH_PIXEL_DENSITY the picture could be drawn smaller and stretched by the system, which blurs it.
        // The size is used when the player leaves full screen.
        constexpr SDL_WindowFlags Flags = SDL_WINDOW_FULLSCREEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        const WindowSize size = CalculateWindowedSize();

        SDL_Window* window = SDL_CreateWindow(title.c_str(), size.width, size.height, Flags);
        if (window == nullptr)
            return std::unexpected(std::format("The window could not be created: {}", SDL_GetError()));

        // Windows opens the window a moment later. Without waiting, the size read next could be the one before full screen.
        SDL_SyncWindow(window);

        return Window(window);
    }

    Window::Window(SDL_Window* window)
        : m_window(window)
    {
        SDL_GetWindowSizeInPixels(window, &m_sizeInPixels.width, &m_sizeInPixels.height);
        Log::Write(LogCategory::Platform, LogLevel::Info, "Window: {}x{} pixels, scale of Windows {:.0f}%",
                   m_sizeInPixels.width, m_sizeInPixels.height, SDL_GetWindowDisplayScale(window) * 100.0f);
    }

    void Window::Deleter::operator()(SDL_Window* window) const noexcept
    {
        SDL_DestroyWindow(window);
    }

    void Window::ProcessEvents(Input::InputDevices& devices)
    {
        SDL_Event event;

        while (m_isMinimized && !m_isCloseRequested && SDL_WaitEvent(&event))
            ProcessEvent(event, devices);

        while (SDL_PollEvent(&event))
            ProcessEvent(event, devices);
    }

    bool Window::IsCloseRequested() const noexcept
    {
        return m_isCloseRequested;
    }

    WindowSize Window::GetSizeInPixels() const noexcept
    {
        return m_sizeInPixels;
    }

    void* Window::GetNativeHandle() const
    {
        return SDL_GetPointerProperty(SDL_GetWindowProperties(m_window.get()), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    }

    SDL_Window* Window::GetSDLWindow() const noexcept
    {
        return m_window.get();
    }

    void Window::ProcessEvent(const SDL_Event& event, Input::InputDevices& devices)
    {
        // Dear ImGui sees everything first. What is typed or clicked in its windows does not reach the game, but releases
        // always do: otherwise a button could stay held forever.
        ImGui_ImplSDL3_ProcessEvent(&event);
        const ImGuiIO& debugInterface = ImGui::GetIO();

        switch (event.type)
        {
            case SDL_EVENT_QUIT:
                m_isCloseRequested = true;
                break;

            case SDL_EVENT_WINDOW_MINIMIZED:
                m_isMinimized = true;
                // Windows sometimes leaves the focus to a minimized window, so losing the focus is not enough.
                devices.ReleaseAll();
                Log::Write(LogCategory::Platform, LogLevel::Debug, "Window minimized");
                break;

            case SDL_EVENT_WINDOW_RESTORED:
            case SDL_EVENT_WINDOW_MAXIMIZED:
                m_isMinimized = false;
                Log::Write(LogCategory::Platform, LogLevel::Debug, "Window restored");
                break;

            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                m_sizeInPixels = WindowSize{.width = event.window.data1, .height = event.window.data2};
                Log::Write(LogCategory::Platform, LogLevel::Debug, "Window: {}x{} pixels", m_sizeInPixels.width,
                           m_sizeInPixels.height);
                break;

            case SDL_EVENT_KEY_DOWN:
                // "repeat" marks the copies that Windows sends while a key is held.
                if (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT) != 0 && !event.key.repeat)
                    ToggleFullscreen();
                if (!debugInterface.WantCaptureKeyboard)
                    devices.keyboard.PressKey(static_cast<Input::Key>(event.key.scancode));
                break;

            case SDL_EVENT_KEY_UP:
                devices.keyboard.ReleaseKey(static_cast<Input::Key>(event.key.scancode));
                break;

            case SDL_EVENT_MOUSE_MOTION:
                devices.mouse.MoveTo(glm::vec2(event.motion.x, event.motion.y));
                break;

            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (const auto button = ConvertToMouseButton(event.button.button);
                    button.has_value() && !debugInterface.WantCaptureMouse)
                    devices.mouse.PressButton(*button);
                break;

            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (const auto button = ConvertToMouseButton(event.button.button); button.has_value())
                    devices.mouse.ReleaseButton(*button);
                break;

            case SDL_EVENT_WINDOW_FOCUS_LOST:
                devices.ReleaseAll();
                break;
        }
    }

    void Window::ToggleFullscreen()
    {
        const bool isFullscreen = (SDL_GetWindowFlags(m_window.get()) & SDL_WINDOW_FULLSCREEN) != 0;
        if (!SDL_SetWindowFullscreen(m_window.get(), !isFullscreen))
            Log::Write(LogCategory::Platform, LogLevel::Error, "Full screen could not be switched: {}", SDL_GetError());
    }
}
