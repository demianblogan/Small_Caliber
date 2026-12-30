#pragma once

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
        // Gives up the stroke. The brush stays as it is.
        void Reset() noexcept;

        // Called once per frame. Returns false if the designer wants to leave the tool.
        [[nodiscard]] bool Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                                  LevelHistory& history, const Gameplay::GameSession& session);

        // True while a stroke is not in the history yet. Nothing else may touch the level then.
        [[nodiscard]] bool IsChanging() const noexcept;

        // The wheel changes the brush now and not the view.
        [[nodiscard]] static bool IsUsingWheel() noexcept;

        // Brings to the screen what the brush has changed since the last call, or takes a stroke away that was given up.
        // Called once per frame, also while another tool is used.
        [[nodiscard]] std::expected<void, std::string> ShowChange(const Gameplay::Level& level,
                                                                  Renderer::RenderSystem& renderSystem,
                                                                  Gameplay::GameSession& session);

        // The brush at the mouse and the window with its numbers.
        void Draw(const Renderer::Camera& camera, float aspectRatio);

    private:
        void Commit(LevelHistory& history);
        void DrawWindow();

        GroundBrush m_brush;
        glm::vec2 m_mouseOnGround{0.0f};
        bool m_isMouseOverLevel = false;

        std::optional<GroundStroke> m_stroke;
        std::optional<GroundArea> m_changedArea; // Not on the screen yet
        std::optional<GroundArea> m_shownArea;   // Of the whole stroke

        Input::PressDetector m_cancelPress;
    };
}
