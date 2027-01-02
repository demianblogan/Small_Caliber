#pragma once

#include "Editor/GroundPictures.h"
#include "Editor/GroundStroke.h"
#include "Editor/LevelHistory.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Renderer/Camera.h"
#include "Renderer/RenderSystem.h"

#include <glm/vec2.hpp>

#include <expected>
#include <optional>
#include <string>

namespace SmallCaliber::Editor
{
    // Paints meadow, earth and sand with a brush. The ground follows the mouse at once; groves make room when it lets go.
    class GroundTool
    {
    public:
        // Lets go of the brush. Its numbers stay as they are.
        void Reset() noexcept;

        // Gives up only the stroke: the level has changed in another way.
        void Stop() noexcept;

        // Called once per frame. Returns true if the brush hangs at the mouse, so nobody else may use it.
        [[nodiscard]] bool Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                                  LevelHistory& history, const Gameplay::GameSession& session);

        // True while a stroke is not in the history yet. Nothing else may touch the level then.
        [[nodiscard]] bool IsChanging() const noexcept;

        // The wheel changes the brush now and not the view.
        [[nodiscard]] bool IsUsingWheel() const noexcept;

        // Brings to the screen what the brush has changed since the last call, or takes a stroke away that was given up.
        // Called once per frame, also while another tool is used.
        [[nodiscard]] std::expected<void, std::string> ShowChange(const Gameplay::Level& level,
                                                                  Renderer::RenderSystem& renderSystem,
                                                                  Gameplay::GameSession& session);

        // The brush at the mouse and its numbers in the inspector.
        void Draw(const Renderer::Camera& camera, float aspectRatio);

        // What can be painted, for the panel that is open already. A click takes the brush.
        void DrawTiles(const GroundPictures& pictures, float height);

    private:
        void Commit(LevelHistory& history);
        void DrawInspector();

        GroundBrush m_brush{.softnessInPercent = 30, .unevennessInPercent = 40};
        bool m_isBrushTaken = false;
        glm::vec2 m_mouseOnGround{0.0f};
        bool m_isMouseOverLevel = false;

        std::optional<GroundStroke> m_stroke;
        std::optional<GroundArea> m_changedArea; // Not on the screen yet
        std::optional<GroundArea> m_shownArea;   // Of the whole stroke

        Input::PressDetector m_cancelPress;
    };
}
