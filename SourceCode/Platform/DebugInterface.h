#pragma once

#include "Platform/Window.h"

#include <expected>
#include <string>

namespace SmallCaliber::Platform
{
    // Dear ImGui, the library for the windows of our own tools: the debug overlay and later the editor. It exists as long
    // as this object. This part connects it to the window, the keyboard and the mouse; the renderer draws it.
    class DebugInterface
    {
    public:
        // The window must live longer. The renderer is created after this object and destroyed before it.
        [[nodiscard]] static std::expected<DebugInterface, std::string> Create(const Window& window);

        DebugInterface(const DebugInterface&) = delete;
        DebugInterface& operator=(const DebugInterface&) = delete;

        DebugInterface(DebugInterface&& other) noexcept;
        DebugInterface& operator=(DebugInterface&& other) noexcept;

        ~DebugInterface();

        // Called in every frame after the events of the window. From here until the frame is drawn, ImGui::Begin() and the
        // other functions of the library may be called.
        void StartFrame();

    private:
        DebugInterface() = default;

        bool m_isRunning = true;
    };
}
