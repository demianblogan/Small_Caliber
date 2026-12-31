#include "Gameplay/FlyingDebris.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <array>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        using Kind = Renderer::DebrisPiece::Kind;

        constexpr float TickTime = 1.0f / 60.0f;

        Renderer::DebrisPiece GetPiece(const FlyingDebris& debris, float interpolationFactor = 1.0f)
        {
            std::vector<Renderer::DebrisPiece> pieces;
            debris.Collect(interpolationFactor, pieces);

            return pieces.at(0);
        }

        void Wait(FlyingDebris& debris, float seconds)
        {
            for (float time = 0.0f; time < seconds; time += TickTime)
                debris.Update(TickTime);
        }
    }

    TEST(FlyingDebrisTests, ClodFallsAndStaysOnTheGround)
    {
        FlyingDebris debris;
        debris.Add(FlyingPiece{.position = {0.0f, 0.1f, 0.0f}, .velocity = {2.0f, 3.0f, 0.0f}, .lifeTime = 10.0f});

        Wait(debris, 0.2f);
        EXPECT_GT(GetPiece(debris).position.y, 0.3f);

        Wait(debris, 3.0f);
        const Renderer::DebrisPiece lying = GetPiece(debris);
        Wait(debris, 1.0f);
        EXPECT_GT(lying.position.x, 1.0f);
        EXPECT_LT(lying.position.y, 0.1f);
        EXPECT_EQ(GetPiece(debris).position, lying.position);
        EXPECT_FLOAT_EQ(GetPiece(debris).turn, lying.turn);
    }

    TEST(FlyingDebrisTests, LeafSinksSlowlyAndStaysOnTopOfTheGrass)
    {
        FlyingDebris debris;
        debris.Add(FlyingPiece{.kind = Kind::Leaf, .position = {0.0f, 3.0f, 0.0f}, .lifeTime = 20.0f, .restHeight = 0.5f});

        Wait(debris, 1.0f);
        EXPECT_GT(GetPiece(debris).position.y, 1.5f);

        Wait(debris, 5.0f);
        EXPECT_FLOAT_EQ(GetPiece(debris).position.y, 0.5f);
    }

    TEST(FlyingDebrisTests, PiecesNeverSinkIntoTheGround)
    {
        FlyingDebris debris;
        debris.Add(FlyingPiece{.kind = Kind::Clod, .velocity = {0.0f, -8.0f, 0.0f}, .lifeTime = 10.0f});

        for (int tick = 0; tick < 120; ++tick)
        {
            debris.Update(TickTime);
            ASSERT_GT(GetPiece(debris).position.y, 0.0f);
        }
    }

    TEST(FlyingDebrisTests, ShredSailsLongerThanAClod)
    {
        const auto fly = [](Kind kind)
        {
            FlyingDebris debris;
            debris.Add(FlyingPiece{.kind = kind, .position = {0.0f, 2.0f, 0.0f}, .lifeTime = 10.0f});
            Wait(debris, 0.5f);

            return GetPiece(debris).position;
        };

        EXPECT_GT(fly(Kind::GrassShred).y, fly(Kind::Clod).y + 0.3f);
        EXPECT_GT(fly(Kind::GrassShred).x, 0.0f); // The wind carries it
        EXPECT_FLOAT_EQ(fly(Kind::Clod).x, 0.0f);
    }

    TEST(FlyingDebrisTests, PieceShrinksBeforeItDisappears)
    {
        FlyingDebris debris;
        debris.Add(FlyingPiece{.radius = 0.1f, .lifeTime = 1.0f});

        debris.Update(0.5f);
        EXPECT_FLOAT_EQ(GetPiece(debris).radius, 0.1f);
        debris.Update(0.4f);
        EXPECT_LT(GetPiece(debris).radius, 0.05f);
        debris.Update(0.2f);
        EXPECT_EQ(debris.GetCount(), 0);
    }

    TEST(FlyingDebrisTests, PictureIsBetweenTheLastTwoTicks)
    {
        FlyingDebris debris;
        debris.Add(
            FlyingPiece{.position = {0.0f, 1.0f, 0.0f}, .velocity = {3.0f, 3.0f, 0.0f}, .lifeTime = 10.0f, .turnSpeed = 2.0f});
        Wait(debris, 0.1f);

        const Renderer::DebrisPiece before = GetPiece(debris, 0.0f);
        const Renderer::DebrisPiece after = GetPiece(debris, 1.0f);
        const Renderer::DebrisPiece middle = GetPiece(debris, 0.5f);
        EXPECT_LT(before.position.x, after.position.x);
        EXPECT_NEAR(middle.position.x, (before.position.x + after.position.x) * 0.5f, 0.0001f);
        EXPECT_NEAR(middle.turn, (before.turn + after.turn) * 0.5f, 0.0001f);
    }

    TEST(FlyingDebrisTests, ClearRemovesEverything)
    {
        FlyingDebris debris;
        debris.Add(FlyingPiece{});
        debris.Clear();

        EXPECT_EQ(debris.GetCount(), 0);
    }

    TEST(FlyingDebrisTests, DropIsGoneWhenItHitsTheGround)
    {
        FlyingDebris debris;
        debris.Add(FlyingPiece{.kind = Kind::Drop, .position = {0.0f, 0.5f, 0.0f}, .lifeTime = 10.0f});

        Wait(debris, 0.1f);
        EXPECT_EQ(debris.GetCount(), 1);
        Wait(debris, 0.5f);
        EXPECT_EQ(debris.GetCount(), 0);
    }

    TEST(FlyingDebrisTests, ClodSinksInWaterButNotOnTheGround)
    {
        constexpr std::array Points{glm::vec2(0.0f, 15.0f), glm::vec2(0.0f, -15.0f)};
        World::GroundMap ground(glm::vec2(20.0f, 40.0f));
        ground.DigBrook(Points, 3.5f, {});

        WaterMotion waterMotion;
        waterMotion.StartTick();
        FlyingDebris debris;
        debris.Add(FlyingPiece{.position = {0.0f, 0.5f, 0.0f}, .lifeTime = 10.0f});
        debris.Add(FlyingPiece{.position = {6.0f, 0.5f, 0.0f}, .lifeTime = 10.0f});
        debris.Sink(ground, waterMotion);
        EXPECT_EQ(debris.GetCount(), 2);

        Wait(debris, 2.0f);
        debris.Sink(ground, waterMotion);
        ASSERT_EQ(debris.GetCount(), 1);
        EXPECT_FLOAT_EQ(GetPiece(debris).position.x, 6.0f);
        EXPECT_TRUE(waterMotion.GetPushes().empty());

        // A sheet of water makes waves where it falls back.
        debris.Add(FlyingPiece{.kind = Kind::Sheet, .position = {0.0f, 0.5f, 0.0f}, .lifeTime = 10.0f});
        for (int tick = 0; tick < 60; ++tick)
        {
            debris.Update(TickTime);
            debris.Sink(ground, waterMotion);
        }
        EXPECT_EQ(debris.GetCount(), 1);
        EXPECT_EQ(waterMotion.GetPushes().size(), 1);
    }

    TEST(FlyingDebrisTests, DelayedPieceWaitsUnseen)
    {
        FlyingDebris debris;
        debris.Add(FlyingPiece{.position = {0.0f, 2.0f, 0.0f}, .lifeTime = 1.0f, .delay = 0.5f});

        std::vector<Renderer::DebrisPiece> pieces;
        Wait(debris, 0.3f);
        debris.Collect(1.0f, pieces);
        EXPECT_TRUE(pieces.empty());

        Wait(debris, 0.3f);
        EXPECT_GT(GetPiece(debris).position.y, 1.5f); // It has just begun to fall
        Wait(debris, 1.0f);
        EXPECT_EQ(debris.GetCount(), 0);
    }
}
