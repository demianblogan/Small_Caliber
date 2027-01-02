#pragma once

#include "Gameplay/EnemyRanges.h"
#include "Gameplay/LevelTexts.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Props.h"
#include "Renderer/SceneLight.h"
#include "World/PaintedGround.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // No level reaches farther from the origin than that along X and Z, in meters.
    constexpr float MaxLevelReach = 250.0f;

    // The limits of what a level may hold. Sizes are in meters.
    constexpr float MinThingScale = 0.05f; // Of plants and props
    constexpr float MaxThingScale = 10.0f;
    constexpr float MinEllipseRadius = 0.5f; // Of groves and patches of the ground
    constexpr float MaxEllipseRadius = 250.0f;
    constexpr float MinBlockSize = 0.1f;
    constexpr float MaxBlockSize = 100.0f;
    constexpr int MaxFenceSectionCount = 250;
    constexpr int MinGroveDensity = 10;
    constexpr int MaxGroveDensity = 200;
    constexpr int MaxGroveSeed = 9999;
    constexpr int MinStarSeconds = 10;
    constexpr int MaxStarSeconds = 3600;

    // A corner of the area where tanks can drive. The next corner of the list is connected with it, the last one with the
    // first.
    struct BorderCorner
    {
        glm::vec2 place{0.0f}; // X and Z

        // On the side to the next corner. Without the tape something else has to show that nobody can drive on, for example a
        // dense forest.
        bool hasTape = true;
    };

    // From the weakest on, see Documentation/ENEMIES.md.
    enum class EnemyKind
    {
        Scout,
        Grunt,
    };

    // In the order of EnemyKind: also the names of the files in Assets/Models.
    inline constexpr std::array<std::string_view, 2> EnemyNames{"Scout", "Grunt"};

    // What an enemy does as long as it does not fight.
    enum class EnemyOrder
    {
        Stand,
        Patrol,
        DriveTo, // Along its route, and there it stays
        Hold,    // Like Stand, but it never leaves its place, also not in a fight: it only turns its turret
    };

    // In the order of EnemyOrder.
    inline constexpr std::array<std::string_view, 4> EnemyOrderNames{"Stand", "Patrol", "DriveTo", "Hold"};

    [[nodiscard]] constexpr bool NeedsRoute(EnemyOrder order) noexcept
    {
        return order == EnemyOrder::Patrol || order == EnemyOrder::DriveTo;
    }

    struct EnemyPlace
    {
        EnemyKind kind = EnemyKind::Scout;
        glm::vec2 place{0.0f};
        float headingInDegrees = 0.0f;

        // The route begins at the place of the tank, which is not one of its points. The tank finds its way between them.
        EnemyOrder order = EnemyOrder::Stand;
        std::vector<glm::vec2> route;
        bool isRouteClosed = false; // A patrol drives from the last point to its place, and not back along the points

        std::optional<EnemyRanges> ownRanges; // Instead of those of its kind
        bool isPursuitEndless = false;        // It chases the player over the whole level

        std::optional<int> id; // For the missions that name this tank. No other enemy of the level has the same
    };

    enum class MissionType
    {
        DestroyTargets, // So far only tanks can be targets
        ReachPlace,     // A main mission of this type counts only when those before it are done
    };

    // In the order of MissionType.
    inline constexpr std::array<std::string_view, 2> MissionTypeNames{"DestroyTargets", "ReachPlace"};

    // In meters.
    inline constexpr float MinMissionRadius = 1.0f;
    inline constexpr float MaxMissionRadius = 50.0f;

    inline constexpr int MaxEnemyID = 9999;

    // What the player has to do. A level is won with all main missions; an additional one only brings an advantage.
    struct Mission
    {
        std::optional<MissionType> type; // Empty: the designer has not decided it yet
        std::string text;                // Its name in Level::texts, or empty
        bool isAdditional = false;
        bool isHidden = false; // The player learns of it when the missions before it are done

        // For DestroyTargets: the ids of the enemies that are meant. Without the list it is every enemy of the level, and an
        // empty list is not finished yet.
        std::optional<std::vector<int>> targets;

        // For ReachPlace. With exactly the place of a supply crate it belongs to this crate.
        glm::vec2 place{0.0f};
        float radius = 5.0f;
    };

    // A road of earth along a smooth curve through the points.
    struct Road
    {
        std::vector<glm::vec2> points;
        float width = 4.4f;
        bool hasGrassStrip = true; // Between the wheel tracks
    };

    enum class PatchKind
    {
        Dirt,
        Sand,
    };

    // In the order of PatchKind.
    inline constexpr std::array<std::string_view, 2> PatchNames{"Dirt", "Sand"};

    // An ellipse of bare ground.
    struct GroundPatch
    {
        PatchKind kind = PatchKind::Dirt;
        glm::vec2 place{0.0f}; // Of its middle
        glm::vec2 radii{1.0f};
        float headingInDegrees = 0.0f;
    };

    enum class StreamKind
    {
        Brook, // A tank can cross it everywhere
        River, // Stops a tank
    };

    // In the order of StreamKind.
    inline constexpr std::array<std::string_view, 2> StreamNames{"Brook", "River"};

    // The water flows along a smooth curve from the first point to the last one.
    struct Stream
    {
        StreamKind kind = StreamKind::Brook;
        std::vector<glm::vec2> points;
        float width = 3.5f;
        std::vector<glm::vec2> fords; // Where a road leads through a brook
        bool hasEdgeStones = true;    // Small ones along both banks
    };

    enum class GroveKind
    {
        BirchGrove,
        FirForest, // With pines
        OldForest, // Oaks above all
        Bushes,
        Rocks,
    };

    // In the order of GroveKind.
    inline constexpr std::array<std::string_view, 5> GroveNames{"BirchGrove", "FirForest", "OldForest", "Bushes", "Rocks"};

    // An ellipse full of plants that belong together. The game places them, see Groves.h.
    struct Grove
    {
        GroveKind kind = GroveKind::BirchGrove;
        glm::vec2 place{0.0f}; // Of its middle
        glm::vec2 radii{10.0f};
        float headingInDegrees = 0.0f;
        int densityInPercent = 100; // 100 is an ordinary forest, 200 a wall of trees
        int seed = 1;               // Another number gives other places
    };

    // A plain box that stops tanks, for trying things out.
    struct Block
    {
        float x = 0.0f;
        float z = 0.0f;
        glm::vec3 size{1.0f};
        float headingInDegrees = 0.0f;
        glm::vec3 color{1.0f}; // In linear numbers
    };

    // The player sees less of the land outside of the border than the smallest one shows.
    inline constexpr int MinLandMargin = 16;
    inline constexpr int UsualLandMargin = 24;
    inline constexpr int MaxLandMargin = 50;

    // Everything that the designer of a level has decided. How it is written to a file is in LevelFile.h.
    struct Level
    {
        std::string title;
        LevelTexts texts; // Have a file of their own
        Renderer::SceneLight light;
        std::vector<BorderCorner> border;
        int landMargin = UsualLandMargin; // How far the land goes on outside of the border, in meters

        glm::vec2 playerPlace{0.0f};
        float playerHeadingInDegrees = 0.0f;
        std::vector<EnemyPlace> enemies;
        SenseConditions senseConditions;
        std::vector<Mission> missions;
        std::optional<int> starSeconds; // Who wins the level in this time gets a star

        std::vector<Road> roads;
        std::vector<GroundPatch> patches;
        World::PaintedGround paintedGround; // Over the patches and the roads. Has a file of its own
        std::vector<Stream> streams;

        std::vector<Grove> groves;
        std::vector<PlantPlace> plants;
        std::vector<PropPlace> props;
        std::vector<FenceRow> fences;
        std::vector<Block> blocks;
    };
}
