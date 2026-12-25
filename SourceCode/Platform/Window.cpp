#include "Platform/Window.h"

#include "Core/Logging/Log.h"

#include <SDL3/SDL.h>

#include <format>

namespace SmallCaliber::Platform
{
    using namespace Core;

    namespace
    {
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

    void Window::ProcessEvents()
    {
        SDL_Event event;

        while (m_isMinimized && !m_isCloseRequested && SDL_WaitEvent(&event))
            ProcessEvent(event);

        while (SDL_PollEvent(&event))
            ProcessEvent(event);
    }

    bool Window::IsCloseRequested() const noexcept
    {
        return m_isCloseRequested;
    }

    WindowSize Window::GetSizeInPixels() const noexcept
    {
        return m_sizeInPixels;
    }

    void Window::ProcessEvent(const SDL_Event& event)
    {
        switch (event.type)
        {
            case SDL_EVENT_QUIT:
                m_isCloseRequested = true;
                break;

            case SDL_EVENT_WINDOW_MINIMIZED:
                m_isMinimized = true;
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
