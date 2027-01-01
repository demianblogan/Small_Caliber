#include "Gameplay/TumblingPiece.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr int CornerCount = 8;
        constexpr float Gravity = 9.8f;

        glm::vec3 FindCorner(const TumblingPiece& piece, const glm::mat3& axes, int corner)
        {
            const glm::vec3 signs((corner & 1) != 0 ? 1.0f : -1.0f, (corner & 2) != 0 ? 1.0f : -1.0f,
                                  (corner & 4) != 0 ? 1.0f : -1.0f);

            return axes * (piece.halfSize * signs);
        }

        // How easily the piece begins to turn, for a mass of 1. Very thin boards count as thicker ones, or they would whirl.
        glm::mat3 CalculateInverseInertia(const TumblingPiece& piece, const glm::mat3& axes)
        {
            constexpr float MinHalfSize = 0.07f; // In meters

            const glm::vec3 size = glm::max(piece.halfSize, glm::vec3(MinHalfSize));
            const glm::vec3 squares = size * size;
            const glm::vec3 inertia = glm::vec3(squares.y + squares.z, squares.x + squares.z, squares.x + squares.y) / 3.0f;
            const glm::mat3 inverse(glm::vec3(1.0f / inertia.x, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f / inertia.y, 0.0f),
                                    glm::vec3(0.0f, 0.0f, 1.0f / inertia.z));

            return axes * inverse * glm::transpose(axes);
        }

        // Stops the corners that move into the floor. Returns how deep the deepest one is, 0 if none touches it.
        float HitFloor(TumblingPiece& piece, float floorHeight)
        {
            constexpr int RoundCount = 4;         // A push at one corner changes the speed of the others
            constexpr float HopShare = 0.22f;     // Of the speed downwards
            constexpr float MinHopSpeed = 1.0f;   // In meters per second
            constexpr float FrictionShare = 0.9f; // Of the push upwards
            constexpr glm::vec3 Up(0.0f, 1.0f, 0.0f);

            const glm::mat3 axes = glm::mat3_cast(piece.rotation);
            const glm::mat3 inverseInertia = CalculateInverseInertia(piece, axes);

            // How much a push of 1 in this direction changes the speed of the corner.
            const auto calculateResponse = [&](const glm::vec3& arm, const glm::vec3& direction)
            { return 1.0f + glm::dot(glm::cross(inverseInertia * glm::cross(arm, direction), arm), direction); };
            const auto push = [&](const glm::vec3& arm, const glm::vec3& impulse)
            {
                piece.velocity += impulse;
                piece.spin += inverseInertia * glm::cross(arm, impulse);
            };

            float depth = 0.0f;
            for (int round = 0; round < RoundCount; ++round)
                for (int corner = 0; corner < CornerCount; ++corner)
                {
                    const glm::vec3 arm = FindCorner(piece, axes, corner);
                    const float cornerDepth = floorHeight - (piece.position.y + arm.y);
                    if (cornerDepth < 0.0f)
                        continue;

                    depth = std::max(depth, cornerDepth);
                    const glm::vec3 speed = piece.velocity + glm::cross(piece.spin, arm);
                    if (speed.y >= 0.0f)
                        continue;

                    const float hopShare = round == 0 && speed.y < -MinHopSpeed ? HopShare : 0.0f;
                    const float strength = -speed.y * (1.0f + hopShare) / calculateResponse(arm, Up);
                    push(arm, Up * strength);

                    const glm::vec3 sliding(speed.x, 0.0f, speed.z);
                    if (const float slidingSpeed = glm::length(sliding); slidingSpeed > 0.001f)
                    {
                        const glm::vec3 direction = sliding / slidingSpeed;
                        const float stopping = slidingSpeed / calculateResponse(arm, direction);
                        push(arm, -direction * std::min(stopping, strength * FrictionShare));
                    }
                }

            return depth;
        }

        // Of the fastest corner. A long board that turns around its long axis hardly moves, however fast it turns.
        float CalculateSpeed(const TumblingPiece& piece)
        {
            const glm::mat3 axes = glm::mat3_cast(piece.rotation);
            float speed = 0.0f;
            for (int corner = 0; corner < CornerCount; ++corner)
                speed = std::max(speed, glm::length(piece.velocity + glm::cross(piece.spin, FindCorner(piece, axes, corner))));

            return speed;
        }

        // For a long piece that stands on its end: how to change its spin in a second so that it falls the way it leans. By
        // itself it would stand for seconds, or for ever. Nothing for all others.
        std::optional<glm::vec3> FindTopple(const TumblingPiece& piece)
        {
            constexpr float MinLengthShare = 4.0f; // How much longer than wide it is
            constexpr float MinUprightShare = 0.5f;
            constexpr float Strength = 1.5f; // More than 1 throws over what stands firmly

            const glm::vec3& size = piece.halfSize;
            const int longest = size.x > size.y ? (size.x > size.z ? 0 : 2) : (size.y > size.z ? 1 : 2);
            const float width = std::max(size[(longest + 1) % 3], size[(longest + 2) % 3]);
            const glm::mat3 axes = glm::mat3_cast(piece.rotation);
            const glm::vec3 top = axes[longest].y < 0.0f ? -axes[longest] : axes[longest];
            if (size[longest] < width * MinLengthShare || top.y < MinUprightShare)
                return std::nullopt;

            constexpr float MinLean = 0.001f;
            const glm::vec3 lean(top.x, 0.0f, top.z);
            const glm::vec3 direction = glm::length(lean) > MinLean ? glm::normalize(lean) : glm::vec3(1.0f, 0.0f, 0.0f);
            const float inertia = size[longest] * size[longest] / 3.0f; // For a mass of 1

            return glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), direction) * (Strength * Gravity * width / inertia);
        }

        void Turn(TumblingPiece& piece, float seconds)
        {
            const float angle = glm::length(piece.spin) * seconds;
            if (angle > 0.00001f)
                piece.rotation = glm::normalize(glm::angleAxis(angle, glm::normalize(piece.spin)) * piece.rotation);
        }
    }

    void Tumble(TumblingPiece& piece, float floorHeight, float seconds)
    {
        constexpr int StepCount = 2;          // More steps in a tick keep long boards from trembling
        constexpr float GroundDamping = 3.0f; // Earth and grass take the last speed away
        constexpr float MaxLiftSpeed = 1.5f;  // In meters per second
        constexpr float LiftShare = 0.2f;     // Of the depth, in every step
        constexpr float CalmSpeed = 0.25f;    // In meters per second
        constexpr float TimeToRest = 0.3f;    // In seconds

        if (piece.isResting)
            return;

        const float stepTime = seconds / StepCount;
        bool isOnFloor = false;
        bool isStanding = false;
        for (int step = 0; step < StepCount; ++step)
        {
            piece.velocity.y -= Gravity * stepTime;
            const float depth = HitFloor(piece, floorHeight);
            if (depth > 0.0f)
            {
                isOnFloor = true;
                const std::optional<glm::vec3> topple = FindTopple(piece);
                isStanding = topple.has_value();
                if (isStanding)
                    piece.spin += *topple * stepTime;
                else
                {
                    const float damping = std::exp(-GroundDamping * stepTime);
                    piece.velocity *= damping;
                    piece.spin *= damping;
                }
                piece.position.y += std::min(depth * LiftShare, MaxLiftSpeed * stepTime);
            }
            piece.position += piece.velocity * stepTime;
            Turn(piece, stepTime);
        }

        piece.calmTime = isOnFloor && !isStanding && CalculateSpeed(piece) < CalmSpeed ? piece.calmTime + seconds : 0.0f;
        piece.isResting = piece.calmTime >= TimeToRest;
    }
}
