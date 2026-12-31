#include "Gameplay/FlyingDebris.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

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
        constexpr Flight LeafFlight{.gravity = 3.4f, .airResistance = 2.0f, .windShare = 0.6f};
        constexpr Flight DropFlight{.gravity = 9.8f, .airResistance = 0.4f, .windShare = 0.0f};

        const Flight& GetFlight(Renderer::DebrisPiece::Kind kind)
        {
            switch (kind)
            {
                case Renderer::DebrisPiece::Kind::Clod:
                case Renderer::DebrisPiece::Kind::Chip:
                case Renderer::DebrisPiece::Kind::Splinter:
                    return ClodFlight;
                case Renderer::DebrisPiece::Kind::GrassShred:
                    return ShredFlight;
                case Renderer::DebrisPiece::Kind::Leaf:
                    return LeafFlight;
                case Renderer::DebrisPiece::Kind::Drop:
                case Renderer::DebrisPiece::Kind::Sheet:
                    return DropFlight;
            }

            std::unreachable();
        }

        // Every leaf has its own direction and its own beginning.
        glm::vec3 CalculateRocking(float seed, float age)
        {
            constexpr float Strength = 7.0f;  // In meters per second, gained in each second
            constexpr float Frequency = 6.5f; // In radians per second

            const float direction = seed * 2.0f * std::numbers::pi_v<float>;

            return glm::vec3(std::cos(direction), 0.0f, std::sin(direction)) *
                   (std::sin(age * Frequency + seed * 40.0f) * Strength);
        }

        // In meters per second, gained in each second. The same as for the puffs of dust.
        constexpr glm::vec3 WindAcceleration(0.83f, 0.0f, 0.35f);

        void HitGround(FlyingPiece& piece)
        {
            constexpr float HopShare = 0.28f;    // Of the speed downwards
            constexpr float MinHopSpeed = 0.5f;  // In meters per second
            constexpr float SlidingShare = 0.5f; // Of the speed along the ground

            piece.position.y = piece.restHeight;
            if (piece.kind == Renderer::DebrisPiece::Kind::Drop || piece.kind == Renderer::DebrisPiece::Kind::Sheet)
            {
                piece.lifeTime = 0.0f; // Gone in the next tick
                return;
            }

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
        m_entries.push_back(Entry{.piece = piece,
                                  .age = -piece.delay,
                                  .previousPosition = piece.position,
                                  .previousTurn = piece.turn,
                                  .previousAge = -piece.delay});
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

            const bool isLying = piece.position.y <= piece.restHeight && piece.velocity == glm::vec3(0.0f);
            if (isLying || entry.age < 0.0f)
                continue;

            const Flight& flight = GetFlight(piece.kind);
            piece.velocity *= std::exp(-flight.airResistance * seconds);
            piece.velocity += WindAcceleration * (flight.windShare * seconds);
            if (piece.kind == Renderer::DebrisPiece::Kind::Leaf)
                piece.velocity += CalculateRocking(piece.seed, entry.age) * seconds;
            piece.velocity.y -= flight.gravity * seconds;
            piece.position += piece.velocity * seconds;
            piece.turn += piece.turnSpeed * seconds;
            if (piece.position.y < piece.restHeight)
                HitGround(piece);
        }
    }

    void FlyingDebris::Sink(const World::GroundMap& ground, WaterMotion& waterMotion)
    {
        std::erase_if(m_entries,
                      [&](const Entry& entry)
                      {
                          const FlyingPiece& piece = entry.piece;
                          const glm::vec2 place(piece.position.x, piece.position.z);
                          if (piece.position.y > piece.restHeight || ground.ReadWaterDepth(place) <= 0.0f)
                              return false;

                          if (piece.kind == Renderer::DebrisPiece::Kind::Sheet)
                              waterMotion.Add(
                                  {.place = place, .radius = 0.22f, .speed = -1.2f, .foam = 0.12f, .balance = 1.0f});

                          return true;
                      });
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
        constexpr float CoolingPace = 2.2f; // A chip is cold long before

        pieces.clear();
        for (const Entry& entry : m_entries)
        {
            const FlyingPiece& piece = entry.piece;
            const float age = glm::mix(entry.previousAge, entry.age, interpolationFactor);
            if (piece.lifeTime <= 0.0f || age < 0.0f)
                continue;

            const float ageShare = age / piece.lifeTime;
            const float speed = glm::length(piece.velocity);
            const bool isSheet = piece.kind == Renderer::DebrisPiece::Kind::Sheet; // It is torn instead
            const float size = isSheet ? 1.0f : std::min((1.0f - ageShare) / ShrinkingShare, 1.0f);
            const float heat = std::max(1.0f - ageShare * CoolingPace, 0.0f);
            pieces.push_back(Renderer::DebrisPiece{
                .position = glm::mix(entry.previousPosition, piece.position, interpolationFactor),
                .radius = piece.radius * size * glm::mix(1.0f, piece.growth, std::sqrt(ageShare)),
                .color = piece.color,
                .turn = glm::mix(entry.previousTurn, piece.turn, interpolationFactor),
                .seed = piece.seed,
                .kind = piece.kind,
                .heat = piece.heat * heat * heat,
                .age = ageShare,
                .direction = speed > 0.01f ? piece.velocity / speed : glm::vec3(0.0f, 1.0f, 0.0f),
                .widthShare = piece.widthShare,
            });
        }
    }
}
