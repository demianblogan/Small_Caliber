#include "Audio/SoundMix.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <format>

namespace SmallCaliber::Audio
{
    namespace
    {
        float GetVolume(const SoundMix& mix, Sound sound)
        {
            return mix.volumes[static_cast<std::size_t>(sound)];
        }

        TEST(SoundMixTests, WrittenMixIsReadUnchanged)
        {
            SoundMix mix = CreateDefaultMix();
            mix.volumes[static_cast<std::size_t>(Sound::Engine)] = 0.07f;
            mix.volumes[static_cast<std::size_t>(Sound::Hover)] = 0.0f;

            const auto read = ParseSoundMix(ConvertToJSON(mix));

            ASSERT_TRUE(read.has_value()) << read.error();
            for (std::size_t index = 0; index < Sounds.size(); ++index)
                EXPECT_NEAR(read->volumes[index], mix.volumes[index], 0.0001f) << Sounds[index].name;
        }

        TEST(SoundMixTests, WrongVolumesAreDefaultAndTheOthersAreKept)
        {
            const auto mix = ParseSoundMix(R"({"Shot": 20, "Tracks": 400, "Engine": "loud", "NoSuchSound": 5})");

            ASSERT_TRUE(mix.has_value()) << mix.error();
            EXPECT_FLOAT_EQ(GetVolume(*mix, Sound::Shot), 0.2f);
            EXPECT_FLOAT_EQ(GetVolume(*mix, Sound::Tracks), Describe(Sound::Tracks).volume);
            EXPECT_FLOAT_EQ(GetVolume(*mix, Sound::Engine), Describe(Sound::Engine).volume);
            EXPECT_FLOAT_EQ(GetVolume(*mix, Sound::Star), Describe(Sound::Star).volume);
        }

        TEST(SoundMixTests, TextThatIsNotJSONIsRefused)
        {
            EXPECT_FALSE(ParseSoundMix("Shot = 20").has_value());
            EXPECT_FALSE(ParseSoundMix("[1, 2]").has_value());
        }

        TEST(SoundMixTests, EverySoundOfTheGameHasItsFile)
        {
            for (const SoundDescription& description : Sounds)
                EXPECT_TRUE(std::filesystem::exists(std::filesystem::path(ASSETS_DIRECTORY) / "Sounds" /
                                                    std::format("{}1.wav", description.name)))
                    << description.name;
        }
    }
}
