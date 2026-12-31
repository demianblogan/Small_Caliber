#pragma once

#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"

#include <glm/vec2.hpp>
#include <imgui.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace SmallCaliber::Editor
{
    // The order of the only selected enemy and its route: a part of SelectTool. Every point is one step in the history.
    class RouteTool
    {
    public:
        // Nothing is chosen, held or drawn any more.
        void Reset() noexcept;

        // Called in every frame with the number of the enemy, or nothing if another thing is selected. Returns true if the
        // mouse and the keys of this frame belong to the route, and nobody else may use them.
        [[nodiscard]] bool Update(const Input::InputDevices& devices, const LevelPainter& painter, glm::vec2 mouseOnGround,
                                  std::optional<std::size_t> enemy, LevelHistory& history);

        // True while the mouse holds a point: the change is not in the history yet.
        [[nodiscard]] bool IsChanging() const noexcept;

        // The routes of all enemies. That of the selected one is shown as the tank will drive, red where it cannot.
        void Draw(const LevelPainter& painter, const Gameplay::Level& level, const Gameplay::GameSession& session);

        // For the window of the selection. Returns true if the enemy was changed.
        [[nodiscard]] bool DrawFields(Gameplay::EnemyPlace& enemy);

        // What the mouse and the keys do now, or nullptr if they do not belong to the route.
        [[nodiscard]] const char* GetHint() const noexcept;

    private:
        struct Keys
        {
            bool isCancelPressed = false;
            bool isDeletePressed = false;
            bool isEnterPressed = false;
        };

        // From one point to the next as the tank will drive.
        struct Piece
        {
            std::vector<glm::vec2> points;
            bool isPossible = true;
        };

        void ContinueDrawing(const Keys& keys, const LevelPainter& painter, bool isClicked, LevelHistory& history);
        void HoldPoint(const Keys& keys, LevelHistory& history);
        [[nodiscard]] bool PressButton(const LevelPainter& painter, LevelHistory& history);

        [[nodiscard]] static std::optional<std::size_t> FindPoint(const LevelPainter& painter,
                                                                  const Gameplay::EnemyPlace& enemy);
        [[nodiscard]] bool IsMouseAtRoute(const LevelPainter& painter) const;

        void Commit(LevelHistory& history, Gameplay::EnemyPlace enemy) const;
        void FindPieces(const Gameplay::EnemyPlace& enemy, const Gameplay::GameSession& session);

        std::optional<std::size_t> m_enemy;
        std::optional<std::size_t> m_chosenPoint;
        std::optional<Gameplay::EnemyPlace> m_draft; // While the mouse holds the chosen point
        bool m_isDrawing = false;
        Gameplay::EnemyOrder m_newOrder = Gameplay::EnemyOrder::Patrol; // For a tank that gets its first point
        glm::vec2 m_mouseOnGround{0.0f};

        // Searched only when something is different.
        std::vector<Piece> m_pieces;
        std::vector<glm::vec2> m_searchedPoints;
        std::uint32_t m_searchedBuild = 0;

        Input::PressDetector m_cancelPress;
        Input::PressDetector m_deletePress;
        Input::PressDetector m_enterPress;
    };
}
