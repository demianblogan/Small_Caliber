#pragma once

namespace SmallCaliber::Gameplay
{
    // How much the last hits still shake the player, for the effects over the whole picture. It is strongest at once and fades
    // away in less than a second.
    class HitShock
    {
    public:
        // The health that a player has lost. Several hits one after another add up, but never above 1.
        void Add(float lostHealth) noexcept;

        // One tick, before the hits of the tick.
        void Update(float seconds);

        void Clear() noexcept;

        // From 0 to 1.
        [[nodiscard]] float GetStrength(float interpolationFactor) const;

    private:
        float m_previousStrength = 0.0f;
        float m_strength = 0.0f;
    };
}
