#pragma once

#include "Platform/Window.h"

#include <expected>
#include <string>
#include <string_view>

struct ImFont;

namespace SmallCaliber::Platform
{
    // Dear ImGui, the library for the windows of our own tools: the developer console and later the editor. It exists as long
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

        // The picture may be smaller than the window, which it is stretched over. The scale multiplies the one of Windows: at
        // 1 the text is as large as in other programs. Called in every frame after the events of the window. From here until
        // the frame is drawn, ImGui::Begin() and the other functions of the library may be called.
        void StartFrame(const Window& window, WindowSize pictureSize, float scale);

        // The windows of this frame are complete, and the renderer may draw them.
        void FinishFrame() const;

        // Loads a font from Assets/Fonts that can be drawn in any size. Returns null and writes to the log if that fails. It
        // belongs to the library.
        [[nodiscard]] ImFont* LoadFont(std::string_view fileName) const;

        // Hides the arrow of the mouse in this frame, unless it is over a window of the library. Called after StartFrame().
        void HidePointer() const;

    private:
        DebugInterface() = default;

        bool m_isRunning = true;
        float m_appliedScale = 0.0f;
    };
}
