#pragma once

#include "Core/Math/RandomGenerator.h"

#include <glm/vec2.hpp>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::UI
{
    // What moves in the bar that shows the armor of the player: pieces break off, and new ones appear one after another. All
    // places are in pixels of a screen that is 1080 pixels high, from the top left corner of the first cell.
    class ArmorBarMotion
    {
    public:
        static constexpr int CellCount = 10;
        static constexpr float CellArmor = 10.0f; // What a full cell stands for
        static constexpr float CellPitch = 43.0f;
        static constexpr float CellWidth = 40.0f;
        static constexpr float CellHeight = 26.0f;
        static constexpr float PieceLife = 0.42f; // In seconds

        // The part of a cell that is shown full, from 0 to 1, and how strongly it jumps because it has just been filled.
        struct Cell
        {
            float fill = 0.0f;
            float jump = 0.0f;
        };

        // A part of a cell that was lost. It flashes, cracks and disappears.
        struct LostPiece
        {
            int cell = 0;
            float start = 0.0f; // Both are parts of the width of the cell
            float end = 0.0f;
            float age = 0.0f; // In seconds
        };

        struct Shard
        {
            glm::vec2 position{0.0f};
            glm::vec2 velocity{0.0f}; // In pixels per second
            float angle = 0.0f;       // In radians
            float spin = 0.0f;        // In radians per second
            float radius = 0.0f;
            float age = 0.0f; // In seconds. Below 0 it is not there yet
            float life = 0.0f;
            int cornerCount = 3;
        };

        // Called once per frame. The time is the one of the level in seconds: if it goes back, the level has begun again, and
        // the bar shows its armor at once.
        void Update(float armor, double time);

        [[nodiscard]] float GetArmor() const noexcept;
        [[nodiscard]] std::array<Cell, CellCount> FindCells() const;
        [[nodiscard]] std::span<const LostPiece> GetLostPieces() const noexcept;
        [[nodiscard]] std::span<const Shard> GetShards() const noexcept;

        // Since the last hit, in seconds. Large before the first one.
        [[nodiscard]] float GetHitAge() const noexcept;

        // How much armor the last hit took, in cells.
        [[nodiscard]] float GetHitPower() const noexcept;

        // How far the bar has fallen off the screen because no armor is left: from 0 to 1. At a new start it comes back.
        [[nodiscard]] float CalculateFall() const noexcept;

        // Little armor is left, so the bar is red.
        [[nodiscard]] bool IsLow() const noexcept;

        // From 0 to 1, always 0 if enough armor is left or nothing at all.
        [[nodiscard]] float CalculatePulse() const;

    private:
        static constexpr float LongAgo = 1000.0f; // In seconds

        void LosePieces(float armor);
        void UpdateFall(float seconds);

        std::optional<double> m_time;
        float m_armor = 0.0f;
        float m_hitAge = LongAgo;
        float m_hitPower = 0.0f;
        float m_repairAge = LongAgo;
        float m_armorBeforeRepair = 0.0f;
        float m_fallTime = 0.0f; // From 0 to 1, as a part of the time that a fall takes
        std::vector<LostPiece> m_lostPieces;
        std::vector<Shard> m_shards;
        Core::RandomGenerator m_random;
    };
}
