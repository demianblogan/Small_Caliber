#pragma once

#include "Core/Time/Clock.h"
#include "Platform/Window.h"
#include "Renderer/GroundData.h"
#include "Renderer/ImageData.h"
#include "Renderer/ModelData.h"
#include "Renderer/PassTime.h"
#include "Renderer/Scene.h"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // How hard the last frames were for the computer.
    struct FrameStatistics
    {
        // How long the video card worked on a frame. The frame is a few frames old: the card finishes later.
        Core::Duration videoCardTime{};

        // How long DrawFrame() only waited, for the video card or for the monitor.
        Core::Duration waitingTime{};

        // In bytes: how much the game uses and how much Windows lets it use.
        std::uint64_t usedVideoMemory = 0;
        std::uint64_t availableVideoMemory = 0;
    };

    // Everything that the rest of the game sees of the renderer. Direct3D stays hidden behind it.
    class RenderSystem
    {
    public:
        // Draws into the window. The window and Platform::DebugInterface must live longer than the renderer. Returns a message
        // for the player if the computer cannot run the game.
        [[nodiscard]] static std::expected<RenderSystem, std::string> Create(const Platform::Window& window);

        RenderSystem(const RenderSystem&) = delete;
        RenderSystem& operator=(const RenderSystem&) = delete;

        RenderSystem(RenderSystem&& other) noexcept;
        RenderSystem& operator=(RenderSystem&& other) noexcept;

        ~RenderSystem();

        // Waits until the screen can take the next frame. Called first in a frame, before the input is read.
        void WaitForNextFrame() const;

        // Brings a model to the video card, where it stays until RemoveModels(). Waits until it is there. The name (ASCII) is
        // shown in messages of the debug layer and in RenderDoc.
        [[nodiscard]] std::expected<ModelHandle, std::string> AddModel(ModelData data, std::string_view name);

        // Forgets all models, before another level is loaded. Their handles must not be used any more.
        [[nodiscard]] std::expected<void, std::string> RemoveModels();

        // The ground is drawn in every frame from now on and replaces the last one. Waits until it is on the video card.
        [[nodiscard]] std::expected<void, std::string> SetGround(const GroundData& data);

        // The same, but keeps the textures, which is much faster. There must be a ground already.
        [[nodiscard]] std::expected<void, std::string> SetGroundLayout(const GroundLayout& layout);

        // Changes the earth and the sand of a part of the map, for a brush in every frame. The first pixel has to be a
        // multiple of 64; the smallest mip levels, which nobody can see, stay as they are. The other image is the whole map
        // with the change: the grass needs it.
        [[nodiscard]] std::expected<void, std::string> UpdateGroundMap(const ImageData& part, glm::ivec2 firstPixel,
                                                                       const ImageData& whole);

        // Draws a frame of this size and shows it, stretched over the window. After an error the game cannot go on; the
        // message is for the player. Platform::DebugInterface::StartFrame() must have been called for this frame.
        [[nodiscard]] std::expected<void, std::string> DrawFrame(const Scene& scene, Platform::WindowSize pictureSize,
                                                                 bool isVSyncOn);

        // Changes when something was chosen that cannot be started.
        [[nodiscard]] const AntiAliasingSupport& GetAntiAliasingSupport() const noexcept;

        [[nodiscard]] FrameStatistics GetStatistics() const;

        // The parts of FrameStatistics::videoCardTime.
        [[nodiscard]] const std::vector<PassTime>& GetPassTimes() const noexcept;

        // The next frame is written into a PNG file, with everything that lies over the game. That frame takes long. If it
        // fails, the log says why.
        void SavePictureOfNextFrame(std::filesystem::path path);

        // Draws a frame that is never shown, without the interface, and waits for it. The alpha of the picture means nothing.
        [[nodiscard]] std::expected<ImageData, std::string> TakePicture(const Scene& scene, Platform::WindowSize pictureSize);

        // Keeps a picture on the video card for the interface, as long as the renderer lives. Returns the number that
        // ImGui::Image() takes as an ImTextureID.
        [[nodiscard]] std::expected<std::uint64_t, std::string> AddInterfacePicture(ImageData image, std::string_view name);

        // The name and the version of the driver, for people.
        [[nodiscard]] const std::string& GetVideoCardDescription() const noexcept;

    private:
        // Defined in the .cpp, so that code which includes this header does not see the headers of Direct3D.
        struct State;

        explicit RenderSystem(std::unique_ptr<State> state) noexcept;

        std::unique_ptr<State> m_state;
    };
}
