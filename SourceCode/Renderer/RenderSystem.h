#pragma once

#include <expected>
#include <memory>
#include <string>

namespace SmallCaliber::Renderer
{
    // Everything that the rest of the game sees of the renderer. Direct3D stays hidden behind it.
    class RenderSystem
    {
    public:
        // Returns a message for the player if the computer cannot run the game.
        [[nodiscard]] static std::expected<RenderSystem, std::string> Create();

        RenderSystem(const RenderSystem&) = delete;
        RenderSystem& operator=(const RenderSystem&) = delete;

        RenderSystem(RenderSystem&& other) noexcept;
        RenderSystem& operator=(RenderSystem&& other) noexcept;

        ~RenderSystem();

    private:
        // Defined in the .cpp, so that code which includes this header does not see the headers of Direct3D.
        struct State;

        explicit RenderSystem(std::unique_ptr<State> state) noexcept;

        std::unique_ptr<State> m_state;
    };
}
