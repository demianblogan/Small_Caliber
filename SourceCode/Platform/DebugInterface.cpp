#include "Platform/DebugInterface.h"

#include "Core/Files/BinaryFile.h"
#include "Core/Logging/Log.h"
#include "Platform/ExecutableDirectory.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <cstddef>
#include <cstring>
#include <expected>
#include <string_view>
#include <utility>
#include <vector>

namespace SmallCaliber::Platform
{
    using namespace Core;

    namespace
    {
        // The height of a line of text in pixels at a scale of 100%.
        constexpr float FontSize = 16.0f;

        ImFont* LoadFontFile(std::string_view fileName)
        {
            const std::expected<std::vector<std::byte>, std::string> file =
                ReadBinaryFile(GetExecutableDirectory() / "Assets" / "Fonts" / fileName);
            if (!file.has_value())
            {
                Log::Write(LogCategory::Platform, LogLevel::Warning, "A font is not loaded: {}", file.error());
                return nullptr;
            }

            // The library reads the letters from this memory when they are first needed, and frees it at the end.
            void* data = ImGui::MemAlloc(file->size());
            std::memcpy(data, file->data(), file->size());
            return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data, static_cast<int>(file->size()), FontSize);
        }

        // The library is blue by default. Its blue colors become green and a little darker, so that white text on them stays
        // readable; gray and the warm colors stay.
        void MakeGreen(ImGuiStyle& style)
        {
            constexpr float Green = 0.36f;
            constexpr float Brightness = 0.7f;

            for (ImVec4& color : style.Colors)
            {
                float hue = 0.0f;
                float saturation = 0.0f;
                float value = 0.0f;
                ImGui::ColorConvertRGBtoHSV(color.x, color.y, color.z, hue, saturation, value);

                const bool isBlue = saturation > 0.2f && hue > 0.5f && hue < 0.75f;
                if (isBlue)
                    ImGui::ColorConvertHSVtoRGB(Green, saturation, value * Brightness, color.x, color.y, color.z);
            }
        }

        // Sizes can only be multiplied, so every change of the scale starts from the sizes of the library.
        void ApplyStyle(float scale)
        {
            ImGuiStyle style;
            ImGui::StyleColorsDark(&style);
            style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.5f); // The usual one is glaring
            MakeGreen(style);

            // The chosen tab has to be seen at once, and by default it has almost the color of the others.
            style.Colors[ImGuiCol_Tab] = ImVec4(0.13f, 0.18f, 0.15f, 1.0f);
            style.Colors[ImGuiCol_TabHovered] = ImVec4(0.12f, 0.45f, 0.22f, 1.0f);
            style.Colors[ImGuiCol_TabSelected] = ImVec4(0.06f, 0.62f, 0.20f, 1.0f);
            style.Colors[ImGuiCol_TabSelectedOverline] = ImVec4(0.55f, 1.00f, 0.65f, 1.0f);
            style.ScaleAllSizes(scale);
            style.FontSizeBase = FontSize;
            style.FontScaleDpi = scale;
            ImGui::GetStyle() = style;
        }
    }

    std::expected<DebugInterface, std::string> DebugInterface::Create(const Window& window)
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        // By default the library writes the places of its windows into the current directory.
        ImGui::GetIO().IniFilename = nullptr;
        ImGui::GetIO().ConfigDragClickToInputText = true; // A click on a number lets one type it
        LoadFontFile("JetBrainsMonoRegular.ttf");         // Without it the tools still work, with the font of the library

        if (!ImGui_ImplSDL3_InitForD3D(window.GetSDLWindow()))
        {
            ImGui::DestroyContext();
            return std::unexpected("Dear ImGui could not be connected to the window");
        }

        return DebugInterface();
    }

    DebugInterface::DebugInterface(DebugInterface&& other) noexcept
        : m_isRunning(std::exchange(other.m_isRunning, false))
        , m_appliedScale(other.m_appliedScale)
    {}

    DebugInterface& DebugInterface::operator=(DebugInterface&& other) noexcept
    {
        // The other object takes over what this one had and stops it, if needed, in its destructor.
        std::swap(m_isRunning, other.m_isRunning);
        std::swap(m_appliedScale, other.m_appliedScale);

        return *this;
    }

    DebugInterface::~DebugInterface()
    {
        if (!m_isRunning)
            return;

        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }

    void DebugInterface::StartFrame(const Window& window, WindowSize pictureSize, float scale)
    {
        // Asked every time: the window may have been moved to another monitor. 0 means that SDL does not know.
        const float windowsScale = SDL_GetWindowDisplayScale(window.GetSDLWindow());
        const float fullScale = windowsScale > 0.0f ? windowsScale * scale : scale;
        if (fullScale != m_appliedScale)
        {
            ApplyStyle(fullScale);
            m_appliedScale = fullScale;
        }

        ImGui_ImplSDL3_NewFrame();

        // Places and sizes stay in pixels of the window, like the mouse. The library draws them smaller by this factor.
        const WindowSize windowSize = window.GetSizeInPixels();
        if (windowSize.width > 0 && windowSize.height > 0)
        {
            ImGui::GetIO().DisplayFramebufferScale =
                ImVec2(static_cast<float>(pictureSize.width) / static_cast<float>(windowSize.width),
                       static_cast<float>(pictureSize.height) / static_cast<float>(windowSize.height));
        }

        ImGui::NewFrame();
    }

    ImFont* DebugInterface::LoadFont(std::string_view fileName) const
    {
        return LoadFontFile(fileName);
    }

    void DebugInterface::HidePointer() const
    {
        // The library sets the pointer of SDL in every frame, so it has to be asked and not SDL.
        if (!ImGui::GetIO().WantCaptureMouse)
            ImGui::SetMouseCursor(ImGuiMouseCursor_None);
    }
}
