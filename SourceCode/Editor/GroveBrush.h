#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Renderer/Scene.h"

#include <glm/vec2.hpp>

#include <optional>

namespace SmallCaliber::Editor
{
    // Draws groves: a click makes a round one, and with the button held the grove is pulled as long as the way of the mouse.
    // A part of the PlaceTool.
    class GroveBrush
    {
    public:
        void Choose(Gameplay::GroveKind kind);

        // Puts the plants at other places.
        void Vary();

        // With a positive number of steps the brush becomes larger.
        void ChangeSize(float steps) noexcept;

        // True while the button is held.
        [[nodiscard]] bool IsDrawing() const noexcept;

        // Gives up what is being drawn.
        void Stop() noexcept;

        // Called once per frame as long as the mouse is over the level. The place is the one of the mouse on the ground.
        void Update(glm::vec2 place, LevelHistory& history);

        // Shows the plants as they will grow. Where nothing grows, no grove is added: nobody could see and select it.
        void AddPreview(const Gameplay::Level& level, const Gameplay::GameSession& session, Renderer::Scene& scene);

        void DrawMark(const LevelPainter& painter) const;

        // The numbers of the brush, for a window that is open already.
        void DrawNumbers();

    private:
        [[nodiscard]] Gameplay::Grove CreateGrove() const;

        Gameplay::GroveKind m_kind = Gameplay::GroveKind::BirchGrove;
        float m_radius = 6.0f;
        int m_densityInPercent = 100;
        int m_seed = 1;
        bool m_isSeedRandom = true;
        Core::RandomGenerator m_random;

        glm::vec2 m_place{0.0f};
        std::optional<glm::vec2> m_start; // Where the button was pressed
        bool m_isAnythingGrowing = false; // On a road or in the water nothing does
    };
}
