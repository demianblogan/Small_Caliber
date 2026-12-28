#include "Gameplay/FlyingDebris.h"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // How a kind of pieces flies.
        struct Flight
        {
            float gravity = 0.0f;       // In meters per second, gained in each second
            float airResistance = 0.0f; // The part of the speed that is lost in a second, as an exponent
            float windShare = 0.0f;     // How much of the wind it feels
        };

        constexpr Flight ClodFlight{.gravity = 9.8f, .airResistance = 0.0f, .windShare = 0.0f};
        constexpr Flight ShredFlight{.gravity = 5.0f, .airResistance = 1.6f, .windShare = 0.4f};

        // In meters per second, gained in each second. The same as for the puffs of dust.
        constexpr glm::vec3 WindAcceleration(0.83f, 0.0f, 0.35f);

        // The height of the middle of a piece that lies on the ground, in meters.
        constexpr float RestHeight = 0.04f;

        void HitGround(FlyingPiece& piece)
        {
            constexpr float HopShare = 0.28f;    // Of the speed downwards
            constexpr float MinHopSpeed = 0.5f;  // In meters per second
            constexpr float SlidingShare = 0.5f; // Of the speed along the ground

            piece.position.y = RestHeight;
            const float hopSpeed = -piece.velocity.y * HopShare;
            if (hopSpeed > MinHopSpeed)
            {
                piece.velocity = glm::vec3(piece.velocity.x * SlidingShare, hopSpeed, piece.velocity.z * SlidingShare);
                piece.turnSpeed *= SlidingShare;
            }
            else
            {
                piece.velocity = glm::vec3(0.0f);
                piece.turnSpeed = 0.0f;
            }
        }
    }

    void FlyingDebris::Add(const FlyingPiece& piece)
    {
        m_entries.push_back(Entry{.piece = piece, .previousPosition = piece.position, .previousTurn = piece.turn});
    }

    void FlyingDebris::Update(float seconds)
    {
        for (Entry& entry : m_entries)
        {
            entry.previousAge = entry.age;
            entry.age += seconds;
        }
        std::erase_if(m_entries, [](const Entry& entry) { return entry.age >= entry.piece.lifeTime; });

        for (Entry& entry : m_entries)
        {
            FlyingPiece& piece = entry.piece;
            entry.previousPosition = piece.position;
            entry.previousTurn = piece.turn;

            const bool isLying = piece.position.y <= RestHeight && piece.velocity == glm::vec3(0.0f);
            if (isLying)
                continue;

            const Flight& flight = piece.kind == Renderer::DebrisPiece::Kind::Clod ? ClodFlight : ShredFlight;
            piece.velocity *= std::exp(-flight.airResistance * seconds);
            piece.velocity += WindAcceleration * (flight.windShare * seconds);
            piece.velocity.y -= flight.gravity * seconds;
            piece.position += piece.velocity * seconds;
            piece.turn += piece.turnSpeed * seconds;
            if (piece.position.y < RestHeight)
                HitGround(piece);
        }
    }

    void FlyingDebris::Clear() noexcept
    {
        m_entries.clear();
    }

    std::size_t FlyingDebris::GetCount() const noexcept
    {
        return m_entries.size();
    }

    void FlyingDebris::Collect(float interpolationFactor, std::vector<Renderer::DebrisPiece>& pieces) const
    {
        // At the end of its life a piece shrinks to nothing, which nobody notices on the ground.
        constexpr float ShrinkingShare = 0.25f;

        pieces.clear();
        for (const Entry& entry : m_entries)
        {
            const FlyingPiece& piece = entry.piece;
            const float ageShare = glm::mix(entry.previousAge, entry.age, interpolationFactor) / piece.lifeTime;
            pieces.push_back(Renderer::DebrisPiece{
                .position = glm::mix(entry.previousPosition, piece.position, interpolationFactor),
                .radius = piece.radius * std::min((1.0f - ageShare) / ShrinkingShare, 1.0f),
                .color = piece.color,
                .turn = glm::mix(entry.previousTurn, piece.turn, interpolationFactor),
                .seed = piece.seed,
                .kind = piece.kind,
            });
        }
    }
}
