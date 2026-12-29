#pragma once

#include "Gameplay/GameSession.h"
#include "Platform/Window.h"
#include "Renderer/RenderSystem.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>

namespace SmallCaliber::Editor
{
    // Small pictures of all things of the catalog, side by side in a single large one. The game takes them itself, so a new
    // model has its picture without any work.
    class CatalogPictures
    {
    public:
        // A part of the large picture, from (0, 0) at its upper left corner to (1, 1).
        struct Part
        {
            glm::vec2 start{0.0f};
            glm::vec2 end{1.0f};
        };

        // The session must have all models.
        [[nodiscard]] static std::expected<CatalogPictures, std::string> Take(const Gameplay::GameSession& session,
                                                                              Renderer::RenderSystem& renderSystem,
                                                                              Platform::WindowSize pictureSize);

        // For ImGui::Image().
        [[nodiscard]] std::uint64_t GetTexture() const noexcept;

        // The things are counted through all groups of GetThingGroups().
        [[nodiscard]] Part FindPart(std::size_t thing) const noexcept;

    private:
        CatalogPictures() = default;

        std::uint64_t m_texture = 0;
        glm::vec2 m_partSize{1.0f};
        std::size_t m_columnCount = 1;
        std::size_t m_rowCount = 1;
    };
}
