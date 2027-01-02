#include "Gameplay/Groves.h"

#include "Core/Math/RandomGenerator.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <variant>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // One kind of the things that grow in a grove. Lengths are in meters.
        struct Member
        {
            std::variant<PlantKind, PropKind> kind;
            float count = 0.0f; // On 100 square meters at the usual density
            float room = 1.0f;  // The radius of the place that it takes away from others
            float minScale = 0.85f;
            float maxScale = 1.15f;
        };

        // The large ones come first: small ones find a place between them, but not the other way round.
        constexpr std::array BirchGrove{Member{PlantKind::Birch, 5.0f, 1.3f}, Member{PlantKind::Hazel, 1.2f, 0.9f},
                                        Member{PlantKind::Elder, 0.8f, 0.9f}, Member{PlantKind::DogRose, 1.5f, 0.8f}};
        constexpr std::array FirForest{Member{PlantKind::Pine, 2.2f, 2.0f}, Member{PlantKind::Spruce, 5.0f, 1.3f},
                                       Member{PlantKind::Juniper, 0.9f, 0.8f}, Member{PlantKind::Heather, 1.1f, 0.8f}};
        constexpr std::array OldForest{Member{PlantKind::Oak, 2.8f, 2.4f}, Member{PlantKind::Pine, 0.8f, 2.0f},
                                       Member{PlantKind::Birch, 1.5f, 1.3f}, Member{PlantKind::Hazel, 1.4f, 0.9f},
                                       Member{PlantKind::Elder, 1.1f, 0.9f}};
        constexpr std::array Bushes{Member{PlantKind::Hazel, 2.4f, 0.9f}, Member{PlantKind::Elder, 2.0f, 0.9f},
                                    Member{PlantKind::DogRose, 2.8f, 0.8f}, Member{PlantKind::Juniper, 2.0f, 0.8f},
                                    Member{PlantKind::Heather, 2.0f, 0.8f}};
        constexpr std::array Rocks{Member{PropKind::Boulder, 1.5f, 1.9f, 0.7f, 1.2f},
                                   Member{PropKind::FlatBoulder, 1.5f, 1.9f, 0.6f, 1.1f},
                                   Member{PropKind::Boulder, 2.5f, 0.8f, 0.2f, 0.4f}};

        std::span<const Member> GetMembers(GroveKind kind)
        {
            // In the order of GroveKind.
            static constexpr std::array<std::span<const Member>, GroveNames.size()> Members{BirchGrove, FirForest, OldForest,
                                                                                            Bushes, Rocks};

            return Members[std::to_underlying(kind)];
        }

        struct GrownThing
        {
            std::variant<PlantKind, PropKind> kind;
            glm::vec2 place{0.0f};
            float room = 0.0f;
            float headingInDegrees = 0.0f;
            float scale = 1.0f;
        };

        // A round place that is taken.
        struct TakenPlace
        {
            glm::vec2 middle{0.0f};
            float radius = 0.0f;
        };

        // Knows nothing about the level around the grove.
        std::vector<GrownThing> FillGrove(const Grove& grove)
        {
            constexpr int MaxTries = 30; // For one thing. In a full grove there is no place left for it

            const float density = static_cast<float>(grove.densityInPercent) * 0.01f;
            const float area = std::numbers::pi_v<float> * grove.radii.x * grove.radii.y;
            const float closeness = std::min(1.0f / std::sqrt(density), 1.0f); // Only in a dense grove they stand closer
            const float heading = glm::radians(grove.headingInDegrees);
            const glm::vec2 right(std::cos(heading),
                                  -std::sin(heading)); // Counter-clockwise from above, and Z grows downwards
            const glm::vec2 down(-right.y, right.x);

            Core::RandomGenerator random(static_cast<std::uint32_t>(grove.seed));
            std::vector<GrownThing> things;
            for (const Member& member : GetMembers(grove.kind))
            {
                const auto count = static_cast<int>(std::lround(member.count * density * area * 0.01f));
                for (int index = 0; index < count; ++index)
                    for (int attempt = 0; attempt < MaxTries; ++attempt)
                    {
                        // The root spreads them evenly over the whole ellipse.
                        const float angle = random.Generate(0.0f, 2.0f * std::numbers::pi_v<float>);
                        const float distance = std::sqrt(random.Generate(0.0f, 1.0f));
                        const glm::vec2 offset = grove.radii * distance * glm::vec2(std::cos(angle), std::sin(angle));
                        const glm::vec2 place = grove.place + right * offset.x + down * offset.y;

                        const float room = member.room * closeness;
                        if (std::ranges::any_of(things, [&](const GrownThing& other)
                                                { return glm::distance(place, other.place) < room + other.room; }))
                            continue;

                        things.push_back(GrownThing{
                            .kind = member.kind,
                            .place = place,
                            .room = room,
                            .headingInDegrees = random.Generate(0.0f, 360.0f),
                            .scale = random.Generate(member.minScale, member.maxScale),
                        });
                        break;
                    }
            }

            return things;
        }

        std::vector<TakenPlace> CollectTakenPlaces(const Level& level, std::span<const PropPlace> props)
        {
            constexpr float StartRadius = 6.0f; // Around a tank at the start of the level
            constexpr float SmallTree = 1.0f;
            constexpr float LightThing = 1.0f;

            std::vector<TakenPlace> places{TakenPlace{level.playerPlace, StartRadius}};
            for (const EnemyPlace& enemy : level.enemies)
                places.push_back(TakenPlace{enemy.place, StartRadius});
            for (const PlantPlace& plant : level.plants)
                places.push_back(TakenPlace{glm::vec2(plant.x, plant.z), GetPlantTraits(plant.kind).size == PlantSize::BigTree
                                                                             ? 2.0f * plant.scale
                                                                             : SmallTree * plant.scale});
            for (const PropPlace& prop : props)
            {
                float reach = LightThing;
                for (const FootprintPart& part : GetFootprint(prop.kind))
                    reach = std::max(reach, glm::length(part.middle) + part.radius + glm::length(part.size) * 0.5f);
                places.push_back(TakenPlace{glm::vec2(prop.x, prop.z), reach * prop.scale});
            }
            // A long block is taken as a row of circles.
            for (const Block& block : level.blocks)
                for (float way = -0.5f; way <= 0.5f; way += 0.05f)
                {
                    const float heading = glm::radians(block.headingInDegrees);
                    const bool isWide = block.size.x > block.size.z;
                    const glm::vec2 axis = isWide ? glm::vec2(std::cos(heading), -std::sin(heading))
                                                  : glm::vec2(std::sin(heading), std::cos(heading));
                    places.push_back(
                        TakenPlace{glm::vec2(block.x, block.z) + axis * (std::max(block.size.x, block.size.z) * way),
                                   std::min(block.size.x, block.size.z) * 0.71f});
                }

            return places;
        }

        // Neither a road nor sand, a bank or water within the distance.
        bool IsOnMeadow(const World::GroundMap& ground, glm::vec2 place)
        {
            constexpr float Distance = 1.2f; // In meters
            constexpr float BareShare = 0.05f;
            constexpr std::array Offsets{glm::vec2(0.0f),        glm::vec2(1.0f, 0.0f),  glm::vec2(-1.0f, 0.0f),
                                         glm::vec2(0.0f, 1.0f),  glm::vec2(0.0f, -1.0f), glm::vec2(0.7f, 0.7f),
                                         glm::vec2(-0.7f, 0.7f), glm::vec2(0.7f, -0.7f), glm::vec2(-0.7f, -0.7f)};

            return std::ranges::all_of(Offsets,
                                       [&](glm::vec2 offset)
                                       {
                                           const glm::vec2 point = place + offset * Distance;
                                           const World::GroundShares shares = ground.Read(point);

                                           return shares.dirt + shares.sand + shares.stubble < BareShare &&
                                                  ground.ReadHeight(point) == 0.0f;
                                       });
        }

        float CalculateDistanceToTape(const Level& level, glm::vec2 place)
        {
            float shortest = MaxLevelReach;
            for (std::size_t index = 0; index < level.border.size(); ++index)
            {
                if (!level.border[index].hasTape)
                    continue;

                const glm::vec2 start = level.border[index].place;
                const glm::vec2 side = level.border[(index + 1) % level.border.size()].place - start;
                const float way = std::clamp(glm::dot(place - start, side) / glm::dot(side, side), 0.0f, 1.0f);
                shortest = std::min(shortest, glm::distance(place, start + side * way));
            }

            return shortest;
        }
    }

    GroveContents GrowGroves(const Level& level, std::span<const PropPlace> props, const World::GroundMap& ground)
    {
        constexpr float FreeTape = 1.3f; // In meters, besides the room of the plant: the tape has to be seen

        GroveContents contents;
        std::vector<TakenPlace> takenPlaces = CollectTakenPlaces(level, props);
        for (std::size_t groveIndex = 0; groveIndex < level.groves.size(); ++groveIndex)
        {
            const std::size_t earlierCount = takenPlaces.size();
            for (const GrownThing& thing : FillGrove(level.groves[groveIndex]))
            {
                const bool isTaken =
                    std::ranges::any_of(std::span(takenPlaces).first(earlierCount), [&thing](const TakenPlace& taken)
                                        { return glm::distance(thing.place, taken.middle) < thing.room + taken.radius; });
                if (isTaken || !IsOnMeadow(ground, thing.place) ||
                    CalculateDistanceToTape(level, thing.place) < thing.room + FreeTape)
                    continue;

                takenPlaces.push_back(TakenPlace{thing.place, thing.room});
                if (const PlantKind* const plant = std::get_if<PlantKind>(&thing.kind); plant != nullptr)
                {
                    contents.plants.push_back(
                        PlantPlace{*plant, thing.place.x, thing.place.y, thing.headingInDegrees, thing.scale});
                    contents.grovesOfPlants.push_back(groveIndex);
                }
                else
                {
                    contents.props.push_back(PropPlace{std::get<PropKind>(thing.kind), thing.place.x, thing.place.y,
                                                       thing.headingInDegrees, thing.scale});
                    contents.grovesOfProps.push_back(groveIndex);
                }
            }
        }

        return contents;
    }
}
