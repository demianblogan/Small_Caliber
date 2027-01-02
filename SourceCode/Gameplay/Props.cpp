#include "Gameplay/Props.h"

#include "Gameplay/GameSounds.h"
#include "Gameplay/MissionSigns.h"
#include "Gameplay/ModelLoading.h"
#include "Gameplay/Solid.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Nothing for a thing that stays whole.
        std::optional<Breakage> GetBreakage(PropKind kind)
        {
            constexpr glm::vec3 Wood(0.42f, 0.25f, 0.11f);
            constexpr glm::vec3 FreshWood(0.64f, 0.44f, 0.21f);
            constexpr glm::vec3 WhiteWood(0.66f, 0.62f, 0.54f);
            constexpr glm::vec3 Straw(0.50f, 0.32f, 0.07f);

            switch (kind)
            {
                case PropKind::RailFence:
                case PropKind::RailFencePost:
                case PropKind::Signpost:
                    return Breakage{.splinterColor = Wood, .splinterCount = 4};
                case PropKind::PicketFence:
                case PropKind::PicketFencePost:
                    return Breakage{.splinterColor = WhiteWood, .splinterCount = 4};
                case PropKind::Crate:
                    return Breakage{.splinterColor = Wood, .splinterCount = 1}; // It has many parts
                case PropKind::HayBale:
                    return Breakage{.splinterColor = Straw, .splinterCount = 60};
                case PropKind::LogPile:
                case PropKind::ThickLogs:
                    return Breakage{.splinterColor = Wood, .splinterCount = 2, .hitsToBreak = 2};
                case PropKind::PlankStack:
                    return Breakage{.splinterColor = FreshWood, .splinterCount = 1, .hitsToBreak = 2};
                case PropKind::LogCart: // Too heavy for a tank, but its wheels are weak
                    return Breakage{.splinterColor = Wood, .splinterCount = 3, .hitsToBreak = 1};
                case PropKind::SawShed:
                    return Breakage{.splinterColor = Wood, .splinterCount = 1};
                case PropKind::SawBench:
                    return Breakage{.splinterColor = FreshWood, .splinterCount = 2};
                case PropKind::SandbagWall:
                case PropKind::SandbagArc:
                    return Breakage{.hitsToBreak = 2};
                case PropKind::RidgeTent:
                    return Breakage{.flatShare = 0.16f};
                case PropKind::HayCart:
                    return Breakage{.splinterColor = Straw, .splinterCount = 6, .flatShare = 0.35f}; // It has many parts
                case PropKind::Reeds:
                    return Breakage{.flatShare = 0.24f};
                case PropKind::AmmoBoxes:
                case PropKind::RadioTable:
                case PropKind::Lookout:
                    return Breakage{.splinterColor = Wood, .splinterCount = 2};
                case PropKind::CamouflageNet:
                    return Breakage{.flatShare = 0.24f}; // Still above the grass
                case PropKind::SupplyCrate:
                    return Breakage{.flatShare = 0.30f};
                case PropKind::Barrel:
                case PropKind::BlueBarrel:
                case PropKind::Campfire:
                case PropKind::Mushrooms:
                    return Breakage{};
                default:
                    return std::nullopt;
            }
        }

        // Nothing for a thing that stays whole, and for the crate of the player, which is taken.
        std::optional<Audio::Sound> GetBreakingSound(PropKind kind)
        {
            switch (kind)
            {
                case PropKind::RailFence:
                case PropKind::RailFencePost:
                case PropKind::PicketFence:
                case PropKind::PicketFencePost:
                case PropKind::Signpost:
                case PropKind::Crate:
                case PropKind::AmmoBoxes:
                case PropKind::RadioTable:
                case PropKind::Lookout:
                case PropKind::SawShed:
                case PropKind::SawBench:
                case PropKind::Campfire:
                    return Audio::Sound::Fence;
                case PropKind::LogPile:
                case PropKind::ThickLogs:
                case PropKind::PlankStack:
                case PropKind::LogCart:
                    return Audio::Sound::Logs;
                case PropKind::SandbagWall:
                case PropKind::SandbagArc:
                    return Audio::Sound::Sandbags;
                case PropKind::HayBale:
                case PropKind::HayCart:
                    return Audio::Sound::Hay;
                case PropKind::Barrel:
                case PropKind::BlueBarrel:
                    return Audio::Sound::Barrel;
                case PropKind::RidgeTent:
                case PropKind::CamouflageNet:
                case PropKind::Reeds:
                    return Audio::Sound::Bush;
                default:
                    return std::nullopt;
            }
        }

        Material GetMaterial(PropKind kind)
        {
            switch (kind)
            {
                case PropKind::Boulder:
                case PropKind::FlatBoulder:
                    return Material::Stone;
                case PropKind::SandbagWall:
                case PropKind::SandbagArc:
                    return Material::Sand;
                case PropKind::ArmyTent:
                case PropKind::RidgeTent:
                case PropKind::CamouflageNet:
                    return Material::Cloth;
                case PropKind::Barrel:
                case PropKind::BlueBarrel:
                    return Material::Metal;
                case PropKind::HayBale:
                case PropKind::HayCart:
                    return Material::Straw;
                default:
                    return Material::Wood;
            }
        }

        bool IsFence(PropKind kind)
        {
            return kind == PropKind::RailFence || kind == PropKind::RailFencePost || kind == PropKind::PicketFence ||
                   kind == PropKind::PicketFencePost;
        }

        // Shells fly over what lies on the ground, and through reeds.
        bool CanBeShot(PropKind kind)
        {
            return kind != PropKind::Campfire && kind != PropKind::Mushrooms && kind != PropKind::Reeds;
        }

        std::vector<Physics::BodyHandle> AddObstacles(Physics::PhysicsWorld& physics, const PropPlace& place)
        {
            // A barrel is a little higher, but a shell that flew closely over sandbags would look as if it had missed them.
            constexpr float MinCoverHeight = 1.2f; // In meters
            constexpr float MaxCoverHeight = 1.7f; // The turret of a tank still looks over it

            std::vector<Physics::BodyHandle> bodies;
            for (const FootprintPart& part : PlaceFootprint(place))
            {
                const bool isCover = IsBarrier(place.kind) && part.height <= MaxCoverHeight;
                const Physics::ObstacleHeight height = part.height < MinCoverHeight ? Physics::ObstacleHeight::Low
                                                       : isCover                    ? Physics::ObstacleHeight::Cover
                                                                                    : Physics::ObstacleHeight::High;
                const glm::vec3 position(part.middle.x, 0.0f, part.middle.y);
                if (part.radius > 0.0f)
                    bodies.push_back(physics.AddRoundObstacle(position, part.radius, height));
                else
                    bodies.push_back(physics.AddObstacle(
                        Physics::Box{.position = position, .size = part.size, .heading = part.heading}, height));
            }

            return bodies;
        }
    }

    bool IsBarrier(PropKind kind) noexcept
    {
        const std::optional<Breakage> breakage = GetBreakage(kind);

        return breakage.has_value() && breakage->hitsToBreak > 0;
    }

    std::vector<FootprintPart> PlaceFootprint(const PropPlace& place)
    {
        if (place.scale < MinObstacleScale)
            return {};

        const float heading = glm::radians(place.headingInDegrees);
        const glm::vec2 right(std::cos(heading), -std::sin(heading));
        const glm::vec2 backwards(std::sin(heading), std::cos(heading));
        std::vector<FootprintPart> parts;
        for (const FootprintPart& part : GetFootprint(place.kind))
            parts.push_back(FootprintPart{
                .middle = glm::vec2(place.x, place.z) + (right * part.middle.x + backwards * part.middle.y) * place.scale,
                .radius = part.radius * place.scale,
                .size = part.size * place.scale,
                .heading = heading + part.heading,
                .height = part.height * place.scale,
            });

        return parts;
    }

    std::span<const FootprintPart> GetFootprint(PropKind kind) noexcept
    {
        // The models have these measures, see Tools/Props/MakeProps.py.
        static constexpr std::array Boulder{FootprintPart{.radius = 1.50f, .height = 1.92f}};
        static constexpr std::array FlatBoulder{FootprintPart{.radius = 1.55f, .height = 1.59f}};
        static constexpr std::array LogPile{FootprintPart{.size = glm::vec2(2.4f, 4.1f), .height = 1.48f}};
        static constexpr std::array ThickLogs{
            FootprintPart{.middle = glm::vec2(0.5f, 0.0f), .size = glm::vec2(3.7f, 4.6f), .height = 1.60f}};
        static constexpr std::array PlankStack{FootprintPart{.size = glm::vec2(4.1f, 1.6f), .height = 1.25f}};
        static constexpr std::array LogCart{
            FootprintPart{.middle = glm::vec2(0.0f, -0.1f), .size = glm::vec2(2.1f, 5.0f), .height = 2.04f}};
        static constexpr std::array Stump{FootprintPart{.radius = 0.50f, .height = 0.85f}};
        static constexpr std::array SandbagWall{FootprintPart{.size = glm::vec2(5.4f, 0.55f), .height = 1.27f}};
        static constexpr std::array WoodenBridge{
            FootprintPart{.middle = glm::vec2(0.0f, -2.4f), .size = glm::vec2(12.0f, 0.3f), .height = 1.0f},
            FootprintPart{.middle = glm::vec2(0.0f, 2.4f), .size = glm::vec2(12.0f, 0.3f), .height = 1.0f}};
        static constexpr std::array FallenTrunk{
            FootprintPart{.middle = glm::vec2(0.1f, 0.0f), .size = glm::vec2(5.6f, 0.85f), .height = 0.85f},
            FootprintPart{.middle = glm::vec2(-2.6f, 0.0f), .size = glm::vec2(0.4f, 1.5f), .height = 1.51f}}; // The roots
        static constexpr std::array ArmyTent{FootprintPart{.size = glm::vec2(3.7f, 5.4f), .height = 2.48f}};
        static const std::array SandbagArc = []
        {
            constexpr float Radius = 2.6f;
            constexpr float MiddleZ = -1.7f; // Of the circle
            constexpr float Step = 0.61f;    // In radians
            constexpr glm::vec2 Size(1.7f, 0.55f);

            std::array<FootprintPart, 5> parts;
            for (std::size_t index = 0; index < parts.size(); ++index)
            {
                const float angle = (static_cast<float>(index) - 2.0f) * Step;
                parts[index] = FootprintPart{
                    .middle = glm::vec2(std::sin(angle) * Radius, std::cos(angle) * Radius + MiddleZ),
                    .size = Size,
                    .heading = angle,
                    .height = 1.28f,
                };
            }

            return parts;
        }();

        switch (kind)
        {
            case PropKind::Boulder:
                return Boulder;
            case PropKind::FlatBoulder:
                return FlatBoulder;
            case PropKind::LogPile:
                return LogPile;
            case PropKind::ThickLogs:
                return ThickLogs;
            case PropKind::PlankStack:
                return PlankStack;
            case PropKind::LogCart:
                return LogCart;
            case PropKind::Stump:
            case PropKind::StumpWithAxe:
                return Stump;
            case PropKind::SandbagWall:
                return SandbagWall;
            case PropKind::SandbagArc:
                return SandbagArc;
            case PropKind::ArmyTent:
                return ArmyTent;
            case PropKind::WoodenBridge:
                return WoodenBridge;
            case PropKind::FallenTrunk:
                return FallenTrunk;
            default:
                return {};
        }
    }

    std::expected<PropModels, std::string> LoadProps(Renderer::RenderSystem& renderSystem)
    {
        PropModels props;
        const auto examine = [&](std::size_t index, const Renderer::ModelData& model)
        {
            props.bounds[index] = Renderer::CalculateBounds(model);
            if (GetBreakage(static_cast<PropKind>(index)).has_value())
                props.breakableParts[index] = FindBreakableParts(model);
        };

        const auto handles = LoadModels(renderSystem, PropNames, examine);
        if (!handles.has_value())
            return std::unexpected(handles.error());

        props.handles = *handles;

        return props;
    }

    void AddFence(const FenceRow& row, std::vector<PropPlace>& places, bool hasLastPost)
    {
        assert(row.section == PropKind::RailFence || row.section == PropKind::PicketFence);

        const float heading = glm::radians(row.headingInDegrees);
        const glm::vec2 direction(std::cos(heading), -std::sin(heading));
        const auto add = [&](PropKind kind, float distance)
        {
            places.push_back(PropPlace{.kind = kind,
                                       .x = row.x + direction.x * distance,
                                       .z = row.z + direction.y * distance,
                                       .headingInDegrees = row.headingInDegrees});
        };

        for (int section = 0; section < row.sectionCount; ++section)
            add(row.section, (static_cast<float>(section) + 0.5f) * FenceSectionLength); // Its middle

        if (!hasLastPost)
            return;

        const PropKind post = row.section == PropKind::RailFence ? PropKind::RailFencePost : PropKind::PicketFencePost;
        add(post, static_cast<float>(row.sectionCount) * FenceSectionLength);
    }

    void AddBridge(const PropPlace& place, World::GroundMap& ground)
    {
        assert(place.kind == PropKind::WoodenBridge);

        // As in Tools/Props/MakeProps.py.
        constexpr glm::vec2 PileDistance(2.1f, 2.4f); // From the middle
        constexpr float PileRadius = 0.17f;

        const World::Bridge bridge{.place = glm::vec2(place.x, place.z), .heading = glm::radians(place.headingInDegrees)};
        ground.AddBridge(bridge);

        const glm::vec2 right(std::cos(bridge.heading), -std::sin(bridge.heading));
        const glm::vec2 backwards(std::sin(bridge.heading), std::cos(bridge.heading));
        for (const float along : {-PileDistance.x, PileDistance.x})
            for (const float across : {-PileDistance.y, PileDistance.y})
                ground.AddWaterStone(bridge.place + right * along + backwards * across, PileRadius);
    }

    std::vector<entt::entity> AddProps(entt::registry& registry, Physics::PhysicsWorld& physics, const PropModels& models,
                                       std::span<const PropPlace> places, const World::GroundMap& ground)
    {
        std::vector<entt::entity> props;
        for (const PropPlace& place : places)
        {
            const bool isBridge = place.kind == PropKind::WoodenBridge;
            const glm::vec3 position(place.x, isBridge ? 0.0f : ground.ReadHeight(glm::vec2(place.x, place.z)), place.z);
            const entt::entity prop = props.emplace_back(registry.create());
            registry.emplace<World::Placement>(prop, World::Placement{
                                                         .position = position,
                                                         .heading = glm::radians(place.headingInDegrees),
                                                         .scale = glm::vec3(place.scale),
                                                     });
            World::Appearance appearance{.model = models.handles[std::to_underlying(place.kind)]};
            if (place.kind == PropKind::Reeds)
            {
                // Long stalks that are fixed in the ground: the top of a cattail is 2 m high.
                appearance.windBend = 0.08f;
                appearance.blastBend = 0.18f;
                appearance.leafShift = 0.03f;
            }
            registry.emplace<World::Appearance>(prop, appearance);

            std::vector<Physics::BodyHandle> bodies = AddObstacles(physics, place);
            if (const std::optional<Breakage> breakage = GetBreakage(place.kind))
            {
                const Breakable& thing = registry.emplace<Breakable>(
                    prop, CreateBreakable(models.breakableParts[std::to_underlying(place.kind)], *breakage));
                if (const std::optional<Audio::Sound> sound = GetBreakingSound(place.kind); sound.has_value())
                    registry.emplace<BreakingSound>(prop, BreakingSound{.sound = *sound});
                if (const std::optional<Physics::Box> target = FindTarget(thing, registry.get<World::Placement>(prop));
                    target.has_value() && !IsBarrier(place.kind) && CanBeShot(place.kind))
                    bodies.push_back(physics.AddTarget(*target, IsFence(place.kind) ? Physics::ObstacleHeight::Cover
                                                                                    : Physics::ObstacleHeight::High));
            }
            if (place.kind == PropKind::SupplyCrate)
                registry.emplace<SupplyCrate>(prop); // Its box is the first node of the model
            if (!bodies.empty())
                registry.emplace<Solid>(prop, Solid{.material = GetMaterial(place.kind), .bodies = std::move(bodies)});
        }

        return props;
    }
}
