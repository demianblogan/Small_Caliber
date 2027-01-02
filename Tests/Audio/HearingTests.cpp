#include "Audio/Hearing.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace SmallCaliber::Audio
{
    namespace
    {
        constexpr std::size_t MaxCount = 32;

        TEST(HearingTests, SoundGetsQuieterUntilItsReachEnds)
        {
            EXPECT_FLOAT_EQ(CalculateDistanceVolume(0.0f, 60.0f), 1.0f);
            EXPECT_GT(CalculateDistanceVolume(10.0f, 60.0f), CalculateDistanceVolume(30.0f, 60.0f));
            EXPECT_GT(CalculateDistanceVolume(59.0f, 60.0f), 0.0f);
            EXPECT_FLOAT_EQ(CalculateDistanceVolume(60.0f, 60.0f), 0.0f);
            EXPECT_FLOAT_EQ(CalculateDistanceVolume(500.0f, 60.0f), 0.0f);
        }

        TEST(HearingTests, SoundWithoutPlaceIsHeardCompletely)
        {
            EXPECT_FLOAT_EQ(CalculateNearness(Sound::Shot, std::nullopt, glm::vec2(900.0f, -900.0f)), 1.0f);
        }

        TEST(HearingTests, HeightOfSoundDoesNotMatter)
        {
            const float low = CalculateNearness(Sound::ScoutShot, glm::vec3(5.0f, 0.0f, 0.0f), glm::vec2(0.0f));
            const float high = CalculateNearness(Sound::ScoutShot, glm::vec3(5.0f, 40.0f, 0.0f), glm::vec2(0.0f));

            EXPECT_FLOAT_EQ(low, high);
            EXPECT_LT(low, 1.0f);
        }

        TEST(HearingTests, OnlyNearestLoopsOfSoundAreHeard)
        {
            std::vector<SoundLoop> loops;
            for (std::uint32_t source = 0; source < 10; ++source)
                loops.push_back({.sound = Sound::ScoutEngine,
                                 .source = source,
                                 .place = glm::vec3(30.0f - 3.0f * static_cast<float>(source), 0.0f, 0.0f)});
            loops.push_back({.sound = Sound::Engine});

            const std::vector<std::size_t> chosen = ChooseLoops(loops, glm::vec2(0.0f));

            ASSERT_EQ(chosen.size(), Describe(Sound::ScoutEngine).maxCount + 1);
            EXPECT_TRUE(std::ranges::contains(chosen, 9u));  // The nearest enemy
            EXPECT_FALSE(std::ranges::contains(chosen, 0u)); // The farthest one
            EXPECT_TRUE(std::ranges::contains(chosen, 10u)); // Another sound has room of its own
        }

        TEST(HearingTests, SilentLoopIsLeftOut)
        {
            const std::vector<SoundLoop> loops{{.sound = Sound::Tracks, .volume = 0.0f}};

            EXPECT_TRUE(ChooseLoops(loops, glm::vec2(0.0f)).empty());
        }

        TEST(HearingTests, SoundPlaysWhileThereIsRoom)
        {
            const VoiceChoice choice = ChooseVoice({}, Voice{.sound = Sound::Shot, .volume = 0.5f}, MaxCount);

            EXPECT_TRUE(choice.isPlayed);
            EXPECT_FALSE(choice.stoppedVoice.has_value());
        }

        TEST(HearingTests, SilentSoundIsNotPlayed)
        {
            EXPECT_FALSE(ChooseVoice({}, Voice{.sound = Sound::Shot, .volume = 0.001f}, MaxCount).isPlayed);
        }

        TEST(HearingTests, TooManyEqualSoundsEndQuietestOfThem)
        {
            std::vector<Voice> playing(Describe(Sound::Shot).maxCount, Voice{.sound = Sound::Shot, .volume = 0.6f});
            playing[2].volume = 0.2f;
            playing.insert(playing.begin(), Voice{.sound = Sound::Explosion, .volume = 0.1f});

            const VoiceChoice choice = ChooseVoice(playing, Voice{.sound = Sound::Shot, .volume = 0.5f}, MaxCount);

            EXPECT_TRUE(choice.isPlayed);
            EXPECT_EQ(choice.stoppedVoice, 3u); // The explosion is quieter, but ending it would not help
        }

        TEST(HearingTests, OldestOfEquallyLoudSoundsEnds)
        {
            const std::vector<Voice> playing(Describe(Sound::Shot).maxCount, Voice{.sound = Sound::Shot, .volume = 0.5f});

            EXPECT_EQ(ChooseVoice(playing, Voice{.sound = Sound::Shot, .volume = 0.5f}, MaxCount).stoppedVoice, 0u);
        }

        TEST(HearingTests, QuietSoundDoesNotEndLouderOnes)
        {
            const std::vector<Voice> playing(Describe(Sound::Shot).maxCount, Voice{.sound = Sound::Shot, .volume = 0.6f});

            EXPECT_FALSE(ChooseVoice(playing, Voice{.sound = Sound::Shot, .volume = 0.3f}, MaxCount).isPlayed);
        }

        TEST(HearingTests, FullMixEndsWeakestOfAllSounds)
        {
            const std::vector<Voice> playing{{.sound = Sound::Shot, .volume = 0.6f},
                                             {.sound = Sound::Explosion, .volume = 0.1f},
                                             {.sound = Sound::Shot, .volume = 0.4f}};

            EXPECT_EQ(ChooseVoice(playing, Voice{.sound = Sound::Shot, .volume = 0.5f}, playing.size()).stoppedVoice, 1u);
        }
    }
}
