#include "Core/Files/BinaryFile.h"
#include "Core/Files/TextFile.h"
#include "Gameplay/LevelFile.h"
#include "Renderer/ImageData.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Written as LevelFile writes it, with everything that a level can have.
        constexpr std::string_view WholeLevel = R"({
    "title": "The Scouts",
    "light": {
        "sun": {"height_degrees": 45, "heading_degrees": 128, "color": [1, 0.914, 0.786], "brightness": 4.2},
        "sky": {
            "zenith_color": [0.195, 0.275, 0.43],
            "horizon_color": [0.42, 0.47, 0.52],
            "ground_color": [0.08, 0.1, 0.04],
            "brightness": 1
        },
        "cloud_shadow_percent": 30
    },
    "border": [
        {"place": [-20, -40]},
        {"place": [20, -40], "has_tape": false},
        {"place": [20, 10]},
        {"place": [60, 10]},
        {"place": [60, 40]},
        {"place": [-20, 40]}
    ],
    "player": {"place": [0, 35], "heading_degrees": 15.5},
    "sight_percent": 50,
    "enemies": [
        {
            "kind": "Scout",
            "place": [50, 20],
            "heading_degrees": 90,
            "ranges": {
                "sight_radius": 12.5,
                "sight_angle_degrees": 80,
                "engine_hearing_radius": 5,
                "shot_hearing_radius": 20,
                "post_radius": 10,
                "pursuit_radius": 40
            },
            "is_pursuit_endless": true
        },
        {"kind": "Grunt", "id": 2, "place": [0, -30], "order": "Patrol", "route": [[10, -30], [10, -20]], "is_route_closed": true}
    ],
    "missions": [
        {"type": "DestroyTargets", "text": "DestroyScouts"},
        {"type": "ReachPlace", "text": "ReachCamp", "is_hidden": true, "place": [3, -30], "radius": 7.5},
        {"is_additional": true},
        {"type": "DestroyTargets", "text": "DestroyGrunt", "targets": [2]}
    ],
    "star_seconds": 95,
    "roads": [{"width": 4.4, "has_grass_strip": true, "points": [[0, 40], [2.5, 0], [-3, -40]]}],
    "patches": [{"kind": "Dirt", "place": [5, 5], "radii": [6, 4]}],
    "streams": [
        {
            "kind": "Brook",
            "width": 3.5,
            "has_edge_stones": true,
            "points": [[-30, 12], [-12, 14], [10, 11], [30, 15], [70, 12]],
            "fords": [[1, 13]]
        },
        {"kind": "River", "width": 7, "has_edge_stones": false, "points": [[-30, -60], [30, -60]]}
    ],
    "groves": [
        {"kind": "OldForest", "place": [40, 30], "radii": [12, 6], "heading_degrees": 20, "density_percent": 150, "seed": 3},
        {"kind": "Rocks", "place": [-10, 30], "radii": [4, 4]}
    ],
    "objects": [
        {"kind": "Oak", "place": [9.5, -11], "heading_degrees": 20, "scale": 1.1},
        {"kind": "Boulder", "place": [-4, 2]}
    ],
    "fences": [{"kind": "RailFence", "place": [9, -1.8], "heading_degrees": 10, "section_count": 5}],
    "blocks": [{"place": [3, 3], "size": [1, 1.5, 12], "color": [0.3, 0.285, 0.26]}]
}
)";

        // The whole level with one place changed.
        std::string Change(std::string_view from, std::string_view to)
        {
            std::string text(WholeLevel);
            const std::size_t position = text.find(from);
            EXPECT_NE(position, std::string::npos) << from;

            return text.replace(position, from.size(), to);
        }

        std::string GetError(std::string_view text)
        {
            const auto level = ParseLevel(text);

            return level.has_value() ? "" : level.error();
        }
    }

    TEST(LevelFileTests, ReadsEverything)
    {
        const auto level = ParseLevel(WholeLevel);
        ASSERT_TRUE(level.has_value()) << level.error();

        EXPECT_EQ(level->title, "The Scouts");
        EXPECT_FLOAT_EQ(level->light.sun.headingInDegrees, 128.0f);
        EXPECT_FLOAT_EQ(level->light.sky.zenithColor.y, 0.275f);
        EXPECT_EQ(level->light.clouds.shadowStrength, 30);
        ASSERT_EQ(level->border.size(), 6u);
        EXPECT_TRUE(level->border[0].hasTape);
        EXPECT_FALSE(level->border[1].hasTape);
        EXPECT_EQ(level->playerPlace, glm::vec2(0.0f, 35.0f));
        ASSERT_EQ(level->enemies.size(), 2u);
        EXPECT_EQ(level->enemies[0].order, EnemyOrder::Stand);
        EXPECT_EQ(level->enemies[0].ownRanges, (EnemyRanges{.sightRadius = 12.5f,
                                                            .sightAngle = glm::radians(80.0f),
                                                            .engineRadius = 5.0f,
                                                            .shotRadius = 20.0f,
                                                            .postRadius = 10.0f,
                                                            .pursuitRadius = 40.0f}));
        EXPECT_TRUE(level->enemies[0].isPursuitEndless);
        EXPECT_EQ(level->senseConditions, (SenseConditions{.sight = 50, .hearing = 100}));
        EXPECT_FALSE(level->enemies[1].ownRanges.has_value());
        EXPECT_EQ(level->enemies[1].order, EnemyOrder::Patrol);
        EXPECT_EQ(level->enemies[1].route, (std::vector<glm::vec2>{{10.0f, -30.0f}, {10.0f, -20.0f}}));
        EXPECT_TRUE(level->enemies[1].isRouteClosed);
        EXPECT_EQ(level->starSeconds, 95);
        ASSERT_EQ(level->missions.size(), 4u);
        EXPECT_FALSE(level->missions[0].targets.has_value());
        EXPECT_EQ(level->missions[3].targets, std::vector{2});
        EXPECT_EQ(level->enemies[1].id, 2);
        EXPECT_EQ(level->missions[0].type, MissionType::DestroyTargets);
        EXPECT_FALSE(level->missions[0].isAdditional);
        EXPECT_EQ(level->missions[1].type, MissionType::ReachPlace);
        EXPECT_EQ(level->missions[1].text, "ReachCamp");
        EXPECT_TRUE(level->missions[1].isHidden);
        EXPECT_EQ(level->missions[1].place, glm::vec2(3.0f, -30.0f));
        EXPECT_FLOAT_EQ(level->missions[1].radius, 7.5f);
        EXPECT_TRUE(level->missions[2].isAdditional);
        EXPECT_FALSE(level->missions[2].type.has_value()); // Not finished, but no mistake
        EXPECT_TRUE(level->missions[2].text.empty());
        ASSERT_EQ(level->roads.size(), 1u);
        EXPECT_EQ(level->roads[0].points[1], glm::vec2(2.5f, 0.0f));
        ASSERT_EQ(level->patches.size(), 1u);
        EXPECT_EQ(level->patches[0].kind, PatchKind::Dirt);
        ASSERT_EQ(level->streams.size(), 2u);
        EXPECT_EQ(level->streams[0].fords.size(), 1u);
        EXPECT_EQ(level->streams[1].kind, StreamKind::River);
        ASSERT_EQ(level->groves.size(), 2u);
        EXPECT_EQ(level->groves[0].kind, GroveKind::OldForest);
        EXPECT_EQ(level->groves[0].densityInPercent, 150);
        EXPECT_EQ(level->groves[0].seed, 3);
        EXPECT_EQ(level->groves[1].densityInPercent, 100);
        ASSERT_EQ(level->fences.size(), 1u);
        EXPECT_EQ(level->fences[0].sectionCount, 5);
        ASSERT_EQ(level->blocks.size(), 1u);
        EXPECT_FLOAT_EQ(level->blocks[0].size.z, 12.0f);
    }

    TEST(LevelFileTests, PlantsAndPropsAreOneListInTheFile)
    {
        const auto level = ParseLevel(WholeLevel);
        ASSERT_TRUE(level.has_value()) << level.error();

        ASSERT_EQ(level->plants.size(), 1u);
        EXPECT_EQ(level->plants[0].kind, PlantKind::Oak);
        EXPECT_FLOAT_EQ(level->plants[0].scale, 1.1f);
        ASSERT_EQ(level->props.size(), 1u);
        EXPECT_EQ(level->props[0].kind, PropKind::Boulder);
        EXPECT_FLOAT_EQ(level->props[0].z, 2.0f);
        EXPECT_FLOAT_EQ(level->props[0].scale, 1.0f);
    }

    TEST(LevelFileTests, WritesWhatItHasRead)
    {
        const auto level = ParseLevel(WholeLevel);
        ASSERT_TRUE(level.has_value()) << level.error();

        EXPECT_EQ(ConvertToJSON(*level), WholeLevel);
    }

    TEST(LevelFileTests, MessageNamesTheLineAndTheMistake)
    {
        const std::string text = Change("\"Oak\"", "\"Oakk\"");
        const auto line = std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(text.find("Oakk")), '\n') + 1;

        EXPECT_EQ(GetError(text), std::format("Line {}: there is no kind \"Oakk\" here", line));
    }

    TEST(LevelFileTests, MistakesAreReported)
    {
        EXPECT_NE(GetError(Change("\"scale\"", "\"scael\"")).find("\"scael\" is not known"), std::string::npos);
        EXPECT_NE(GetError(Change("\"section_count\": 5", "\"section_count\": 0")).find("section_count"), std::string::npos);
        EXPECT_NE(GetError(Change("\"density_percent\": 150", "\"density_percent\": 500")).find("from 10 to 200"),
                  std::string::npos);
        EXPECT_NE(GetError(Change("\"sight_percent\": 50", "\"sight_percent\": 5")).find("from 10 to 200"), std::string::npos);
        EXPECT_NE(GetError(Change("\"post_radius\"", "\"radius\"")).find("\"post_radius\" is missing"), std::string::npos);
        EXPECT_NE(GetError(Change("[9.5, -11]", "[9.5]")).find("[x, z]"), std::string::npos);
        EXPECT_NE(GetError(Change("[9.5, -11]", "[9.5, -1100]")).find("from -250 to 250"), std::string::npos);
        EXPECT_NE(GetError(Change("[2.5, 0]", "[0, 40]")).find("the same"), std::string::npos);
        EXPECT_NE(GetError(Change("\"Brook\"", "\"River\"")).find("bridge"), std::string::npos);
        EXPECT_NE(GetError(Change("\"RailFence\"", "\"Crate\"")).find("PicketFence"), std::string::npos);
        EXPECT_NE(GetError(Change("\"title\": \"The Scouts\",", "")).find("\"title\" is missing"), std::string::npos);
    }

    TEST(LevelFileTests, OrderAndRouteHaveToFit)
    {
        EXPECT_NE(GetError(Change("\"Patrol\"", "\"Sleep\"")).find("Sleep"), std::string::npos);
        EXPECT_NE(GetError(Change("\"order\": \"Patrol\", ", "")).find("needs the \"order\""), std::string::npos);
        EXPECT_NE(GetError(Change("[[10, -30], [10, -20]]", "[]")).find("at least one point"), std::string::npos);
        EXPECT_NE(GetError(Change("\"Patrol\"", "\"DriveTo\"")).find("only the route of a patrol"), std::string::npos);
    }

    TEST(LevelFileTests, MistakesInMissionsAreReported)
    {
        EXPECT_NE(GetError(Change("\"star_seconds\": 95", "\"star_seconds\": 0")), "");
        EXPECT_NE(GetError(Change("\"DestroyTargets\"", "\"Destroy\"")), "");
        EXPECT_NE(GetError(Change(", \"radius\": 7.5", "")), "");
        EXPECT_NE(GetError(Change("[2]", "[3]")).find("no enemy"), std::string::npos);
        EXPECT_NE(GetError(Change("\"kind\": \"Scout\",", "\"kind\": \"Scout\", \"id\": 2,")).find("another enemy"),
                  std::string::npos);
        EXPECT_NE(GetError(Change("\"is_additional\": true", "\"radius\": 5")), "");
    }

    TEST(LevelFileTests, TextThatIsNotALevelIsReported)
    {
        EXPECT_NE(GetError("").find("not valid JSON"), std::string::npos);
        EXPECT_NE(GetError(Change("\"border\": [", "\"border\": ")).find("line "), std::string::npos);
        EXPECT_FALSE(ParseLevel("[1, 2]").has_value());
        EXPECT_FALSE(ParseLevel("{}").has_value());
    }

    TEST(LevelFileTests, BorderHasToBeOneClosedLine)
    {
        // The corner inside of the zigzag is moved beyond the opposite side.
        EXPECT_NE(GetError(Change("[20, 10]", "[-30, 10]")).find("crosses itself"), std::string::npos);
        EXPECT_NE(GetError(Change("[-20, 40]}", "[-20, -40]}")).find("do not repeat"), std::string::npos);
        EXPECT_NE(GetError(Change("[60, 40]", "[60, 10]")).find("the same"), std::string::npos);
    }

    TEST(LevelFileTests, BorderHasNoTinySidesAndSharpCorners)
    {
        EXPECT_NE(GetError(Change("[60, 40]", "[60, 12]")).find("shorter than 3 m"), std::string::npos);
        EXPECT_NE(GetError(Change("[60, 40]", "[200, 40]")).find("sharper than 45 degrees"), std::string::npos);
    }

    TEST(LevelFileTests, SavedLevelIsLoaded)
    {
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "SmallCaliberLevelFileTests";
        const auto level = ParseLevel(WholeLevel);
        ASSERT_TRUE(level.has_value()) << level.error();

        const auto saved = SaveLevel(folder / "Level.json", *level);
        const auto loaded = LoadLevel(folder / "Level.json");
        const auto missing = LoadLevel(folder / "Missing.json");
        std::filesystem::remove_all(folder);

        ASSERT_TRUE(saved.has_value()) << saved.error();
        ASSERT_TRUE(loaded.has_value()) << loaded.error();
        EXPECT_EQ(ConvertToJSON(*loaded), WholeLevel);
        ASSERT_FALSE(missing.has_value());
        EXPECT_NE(missing.error().find("Missing.json"), std::string::npos);
    }

    TEST(LevelFileTests, UnusualLandMarginIsSaved)
    {
        auto level = ParseLevel(WholeLevel);
        ASSERT_TRUE(level.has_value()) << level.error();
        EXPECT_EQ(level->landMargin, UsualLandMargin);

        level->landMargin = MaxLandMargin;
        const auto loaded = ParseLevel(ConvertToJSON(*level));

        ASSERT_TRUE(loaded.has_value()) << loaded.error();
        EXPECT_EQ(loaded->landMargin, MaxLandMargin);
    }

    TEST(LevelFileTests, BrokenPictureOfTheGroundIsReported)
    {
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "SmallCaliberPaintedLevelTests";
        const auto level = ParseLevel(WholeLevel);
        ASSERT_TRUE(level.has_value()) << level.error();
        ASSERT_TRUE(SaveLevel(folder / "Level.json", *level).has_value());

        ASSERT_TRUE(Core::WriteTextFile(folder / "LevelGround.png", "no picture").has_value());
        const auto broken = LoadLevel(folder / "Level.json");
        const Renderer::ImageData odd{.width = 3, .height = 2, .pixels = std::vector<std::byte>(24)};
        ASSERT_TRUE(Core::WriteBinaryFile(folder / "LevelGround.png", *Renderer::EncodeImage(odd)).has_value());
        const auto uneven = LoadLevel(folder / "Level.json");
        std::filesystem::remove_all(folder);

        ASSERT_FALSE(broken.has_value());
        EXPECT_NE(broken.error().find("LevelGround.png"), std::string::npos);
        ASSERT_FALSE(uneven.has_value());
        EXPECT_NE(uneven.error().find("even"), std::string::npos);
    }
}
