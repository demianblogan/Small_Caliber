#pragma once

#include "Gameplay/WaterMotion.h"
#include "Renderer/DebrisPiece.h"
#include "World/GroundMap.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A piece that was thrown up and falls.
    struct FlyingPiece
    {
        Renderer::DebrisPiece::Kind kind = Renderer::DebrisPiece::Kind::Clod;
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f}; // In meters per second
        float radius = 0.1f;      // In meters
        float lifeTime = 1.0f;    // In seconds, with the time on the ground
        float turn = 0.0f;        // In radians
        float turnSpeed = 0.0f;   // In radians per second
        glm::vec3 color{1.0f};    // In linear numbers
        float seed = 0.0f;        // See Renderer::DebrisPiece

        // The height of the middle of the piece when it lies, in meters. On a meadow leaves lie on top of the blades.
        float restHeight = 0.04f;

        float heat = 0.0f;       // At the start, see Renderer::DebrisPiece
        float growth = 1.0f;     // How many times larger it is at the end of its life
        float widthShare = 1.0f; // Of a sheet
        float delay = 0.0f;      // In seconds: so long it waits and is not seen
    };

    // All pieces of a level that fly or have just fallen down. They are only seen and change nothing in the game.
    class FlyingDebris
    {
    public:
        void Add(const FlyingPiece& piece);

        // One tick. A clod falls fast and hops once more when it hits the ground; a shred of grass sails down with the wind,
        // and a leaf rocks from side to side on its way. Then they lie still until their time is over. A drop and a sheet of
        // water are gone at once.
        void Update(float seconds);

        // Takes away what has fallen into water: it sinks at once. A sheet of water ruffles the surface.
        void Sink(const World::GroundMap& ground, WaterMotion& waterMotion);

        void Clear() noexcept;

        [[nodiscard]] std::size_t GetCount() const noexcept;

        // Replaces the list by the pieces as they are between the last two ticks, see Core::FixedTimestep.
        void Collect(float interpolationFactor, std::vector<Renderer::DebrisPiece>& pieces) const;

    private:
        struct Entry
        {
            FlyingPiece piece;
            float age = 0.0f; // In seconds

            // One tick earlier.
            glm::vec3 previousPosition{0.0f};
            float previousTurn = 0.0f;
            float previousAge = 0.0f;
        };

        std::vector<Entry> m_entries;
    };
}
