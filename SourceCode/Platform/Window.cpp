#include "Platform/Window.h"

#include "Core/Logging/Log.h"
#include "Input/InputDevices.h"
#include "Platform/Gamepads.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <utility>
#include <vector>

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
    }

    std::expected<Window, std::string> Window::Create(const std::string& title, ScreenMode mode, WindowSize windowedSize)
    {
        // Without HIGH_PIXEL_DENSITY the picture could be drawn smaller and stretched by the system, which blurs it.
        // An ordinary window stays hidden until it has its real size, which depends on the monitor where it opens.
        const SDL_WindowFlags flags =
            SDL_WINDOW_HIGH_PIXEL_DENSITY | (mode == ScreenMode::Borderless ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_HIDDEN);
        constexpr int Width = 1280;
        constexpr int Height = 720;

        SDL_Window* createdWindow = SDL_CreateWindow(title.c_str(), Width, Height, flags);
        if (createdWindow == nullptr)
            return std::unexpected(std::format("The window could not be created: {}", SDL_GetError()));

        // Windows opens the window a moment later. Without waiting, the size read next could be the one before full screen.
        SDL_SyncWindow(createdWindow);

        Window window(createdWindow);
        if (mode == ScreenMode::Windowed)
        {
            const DisplayResolutions& resolutions = window.GetDisplayResolutions();
            window.SetScreenMode(mode, ChooseResolution(resolutions.windowed, windowedSize, resolutions.defaultWindowed));
            SDL_ShowWindow(createdWindow);
            SDL_SyncWindow(createdWindow);
            window.ReadSize();
        }

        return window;
    }

    Window::Window(SDL_Window* window)
        : m_window(window)
    {
        ReadSize();
        UpdateDisplayResolutions();
    }

    void Window::ReadSize()
    {
        SDL_GetWindowSizeInPixels(m_window.get(), &m_sizeInPixels.width, &m_sizeInPixels.height);
        Log::Write(LogCategory::Platform, LogLevel::Info, "Window: {}x{} pixels, scale of Windows {:.0f}%",
                   m_sizeInPixels.width, m_sizeInPixels.height, SDL_GetWindowDisplayScale(m_window.get()) * 100.0f);
    }

    void Window::Deleter::operator()(SDL_Window* window) const noexcept
    {
        SDL_DestroyWindow(window);
    }

    void Window::ProcessEvents(Input::InputDevices& devices, Gamepads& gamepads)
    {
        SDL_Event event;

        while (m_isMinimized && !m_isCloseRequested && SDL_WaitEvent(&event))
            ProcessEvent(event, devices, gamepads);

        while (SDL_PollEvent(&event))
            ProcessEvent(event, devices, gamepads);

        // A gamepad has no window it belongs to. While the player is in another program, the tank must not listen to it.
        gamepads.Read(devices.gamepad);
        if (!HasFocus())
            devices.gamepad.Release();
    }

    bool Window::IsCloseRequested() const noexcept
    {
        return m_isCloseRequested;
    }

    bool Window::TakeScreenModeToggle() noexcept
    {
        return std::exchange(m_isScreenModeToggled, false);
    }

    void Window::SetScreenMode(ScreenMode mode, WindowSize windowedSize)
    {
        const bool isSameSize = mode == ScreenMode::Borderless || windowedSize == m_windowedSize;
        if (mode == m_screenMode && isSameSize)
            return;

        // Remembered even if something fails below: trying again in every frame would not help.
        m_screenMode = mode;

        SDL_Window* window = m_window.get();
        bool isSuccessful = false;
        if (mode == ScreenMode::Borderless)
        {
            isSuccessful = SDL_SetWindowFullscreen(window, true);
        }
        else
        {
            m_windowedSize = windowedSize;

            // The window can only be placed when it is an ordinary one again.
            const int position = static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetDisplayForWindow(window)));
            isSuccessful = SDL_SetWindowFullscreen(window, false) && SDL_SyncWindow(window) &&
                           SDL_SetWindowSize(window, windowedSize.width, windowedSize.height) &&
                           SDL_SetWindowPosition(window, position, position);
        }

        // Windows changes the window a moment later. After this the next events already tell its new size.
        isSuccessful = isSuccessful && SDL_SyncWindow(window);
        if (!isSuccessful)
        {
            Log::Write(LogCategory::Platform, LogLevel::Error, "The screen mode could not be changed: {}", SDL_GetError());
            return;
        }

        Log::Write(LogCategory::Platform, LogLevel::Info, "Screen mode: {}", ScreenModeNames[static_cast<std::size_t>(mode)]);
    }

    void Window::KeepPointerInside(bool isKept)
    {
        if (isKept == m_isPointerKept)
            return;

        // Remembered even after a failure, as in SetScreenMode(). SDL lets the pointer go when the focus is lost and takes it
        // again when the focus comes back.
        m_isPointerKept = isKept;
        if (!SDL_SetWindowMouseGrab(m_window.get(), isKept))
            Log::Write(LogCategory::Platform, LogLevel::Warning, "The pointer cannot be kept in the window: {}",
                       SDL_GetError());
    }

    bool Window::HasFocus() const
    {
        return (SDL_GetWindowFlags(m_window.get()) & SDL_WINDOW_INPUT_FOCUS) != 0;
    }

    const DisplayResolutions& Window::GetDisplayResolutions() const noexcept
    {
        return m_displayResolutions;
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

    void Window::ProcessEvent(const SDL_Event& event, Input::InputDevices& devices, Gamepads& gamepads)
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

            // Another monitor, or another resolution or taskbar on the same one.
            case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
            case SDL_EVENT_DISPLAY_DESKTOP_MODE_CHANGED:
            case SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED:
                UpdateDisplayResolutions();
                break;

            case SDL_EVENT_KEY_DOWN:
                // "repeat" marks the copies that Windows sends while a key is held.
                if (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT) != 0 && !event.key.repeat)
                    m_isScreenModeToggled = true;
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

            case SDL_EVENT_MOUSE_WHEEL:
                if (!debugInterface.WantCaptureMouse)
                    devices.mouse.TurnWheel(event.wheel.y);
                break;

            case SDL_EVENT_WINDOW_FOCUS_LOST:
                devices.ReleaseAll();
                break;

            case SDL_EVENT_GAMEPAD_ADDED:
            case SDL_EVENT_GAMEPAD_REMOVED:
                gamepads.ProcessEvent(event);
                break;
        }
    }

    void Window::UpdateDisplayResolutions()
    {
        const SDL_DisplayID display = SDL_GetDisplayForWindow(m_window.get());

        const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(display);
        SDL_Rect usableArea{};
        if (desktop == nullptr || !SDL_GetDisplayUsableBounds(display, &usableArea))
        {
            Log::Write(LogCategory::Platform, LogLevel::Warning, "The monitor does not tell its size: {}", SDL_GetError());
            m_displayResolutions = CalculateDisplayResolutions({}, m_sizeInPixels, m_sizeInPixels);
            return;
        }

        std::vector<WindowSize> sizes;
        int modeCount = 0;
        const std::unique_ptr<SDL_DisplayMode*, decltype(&SDL_free)> modes(SDL_GetFullscreenDisplayModes(display, &modeCount),
                                                                           &SDL_free);
        if (modes != nullptr)
            for (const SDL_DisplayMode* mode : std::span(modes.get(), static_cast<std::size_t>(modeCount)))
                sizes.push_back(WindowSize{.width = mode->w, .height = mode->h});

        m_displayResolutions = CalculateDisplayResolutions(sizes, WindowSize{.width = desktop->w, .height = desktop->h},
                                                           WindowSize{.width = usableArea.w, .height = usableArea.h});
    }
}
