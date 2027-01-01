#include "Gameplay/FlyingShells.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <optional>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float StraightShare = 0.7f; // Of the range: from there on the shell falls

        glm::vec3 FindPlace(const Shell& shell, float way)
        {
            glm::vec3 place = shell.position + shell.direction * way;
            const float fallStart = shell.range * StraightShare;
            if (way > fallStart)
            {
                const float share = (way - fallStart) / (shell.range - fallStart);
                place.y *= 1.0f - share * share;
            }

            return place;
        }

        // Where the shell points to there.
        glm::vec3 FindDirection(const Shell& shell, float way)
        {
            constexpr float Step = 0.1f; // In meters

            const float end = std::min(way + Step, shell.range);

            return end > Step ? glm::normalize(FindPlace(shell, end) - FindPlace(shell, end - Step)) : shell.direction;
        }
    }

    void FlyingShells::Fire(const Shell& shell)
    {
        // No entity has such a number.
        constexpr std::uint32_t FirstId = 0xE0000000;
        constexpr std::uint32_t IdCount = 0x01000000;

        m_entries.push_back(Entry{.shell = shell, .id = FirstId + m_firedCount % IdCount});
        ++m_firedCount;
    }

    std::vector<ShellHit> FlyingShells::Update(const Physics::PhysicsWorld& physics, float seconds)
    {
        std::erase_if(m_entries, [](const Entry& entry) { return entry.isOver; });

        std::vector<ShellHit> hits;
        for (Entry& entry : m_entries)
        {
            const Shell& shell = entry.shell;
            entry.previousWay = entry.way;
            entry.way = std::min(entry.way + shell.speed * seconds, shell.range);
            entry.isOver = entry.way == shell.range;

            const glm::vec3 from = shell.position + shell.direction * entry.previousWay;
            const glm::vec3 to = shell.position + shell.direction * entry.way;
            if (const std::optional<Physics::Hit> hit = physics.FindHit(from, to, shell.passedBodies))
            {
                entry.way =
                    std::clamp(glm::dot(hit->position - shell.position, shell.direction), entry.previousWay, entry.way);
                entry.isOver = true;
                hits.push_back(ShellHit{.position = FindPlace(shell, entry.way),
                                        .direction = shell.direction,
                                        .side = hit->side,
                                        .body = hit->body,
                                        .shooter = shell.shooter});
            }
            else if (entry.isOver)
            {
                hits.push_back(
                    ShellHit{.position = FindPlace(shell, entry.way), .direction = shell.direction, .shooter = shell.shooter});
            }
        }

        return hits;
    }

    std::vector<ShellWay> FlyingShells::GetWays() const
    {
        std::vector<ShellWay> ways;
        for (const Entry& entry : m_entries)
            ways.push_back(
                ShellWay{.from = FindPlace(entry.shell, entry.previousWay), .to = FindPlace(entry.shell, entry.way)});

        return ways;
    }

    void FlyingShells::Clear() noexcept
    {
        m_entries.clear();
    }

    std::size_t FlyingShells::GetCount() const noexcept
    {
        return m_entries.size();
    }

    void FlyingShells::Collect(Renderer::ModelHandle model, float interpolationFactor, Renderer::Scene& scene) const
    {
        constexpr float TailLength = 3.0f;
        constexpr float ShortestTail = 0.1f;
        constexpr float TailHalfWidth = 0.15f;
        constexpr float HaloRadius = 0.5f;

        // Much brighter than white, so that they glow in full sunlight, too.
        constexpr glm::vec3 TailColor(4.5f, 1.1f, 0.10f);
        constexpr glm::vec3 HaloColor(2.6f, 1.1f, 0.25f);
        constexpr float HaloOpacity = 0.8f;

        for (const Entry& entry : m_entries)
        {
            const float way = glm::mix(entry.previousWay, entry.way, interpolationFactor);
            const glm::vec3 place = FindPlace(entry.shell, way);
            const glm::vec3 direction = FindDirection(entry.shell, way);

            // The model points to -Z.
            const glm::vec3 right = glm::normalize(glm::cross(direction, glm::vec3(0.0f, 1.0f, 0.0f)));
            const glm::vec3 up = glm::cross(right, direction);
            scene.objects.push_back(Renderer::SceneObject{
                .model = model,
                .id = entry.id,
                .transform = glm::mat4(glm::vec4(right, 0.0f), glm::vec4(up, 0.0f), glm::vec4(-direction, 0.0f),
                                       glm::vec4(place, 1.0f)),
            });

            // The tail grows out of the barrel.
            const float length = std::min(TailLength, way);
            if (length > ShortestTail)
                scene.glows.push_back(Renderer::Glow{.position = place - direction * (length * 0.5f),
                                                     .halfLength = length * 0.5f,
                                                     .direction = direction,
                                                     .halfWidth = TailHalfWidth,
                                                     .color = TailColor,
                                                     .kind = Renderer::Glow::Kind::Tail});
            scene.glows.push_back(Renderer::Glow{.position = place,
                                                 .halfLength = HaloRadius,
                                                 .halfWidth = HaloRadius,
                                                 .color = HaloColor,
                                                 .opacity = HaloOpacity});
        }
    }
}
