#include "Audio/SoundSystem.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace SmallCaliber::Audio
{
    namespace
    {
        constexpr std::uint32_t FileSampleRate = 48000;
        constexpr float FrameTime = 1.0f / 60.0f;

        // A hum of a fifth of a second, so that the tests need none of the real sounds.
        void WriteSound(const std::filesystem::path& path)
        {
            std::vector<std::int16_t> samples(FileSampleRate / 5);
            for (std::size_t index = 0; index < samples.size(); ++index)
                samples[index] = static_cast<std::int16_t>(20000.0f * std::sin(static_cast<float>(index) * 0.05f));

            const auto dataSize = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
            std::ofstream file(path, std::ios::binary);
            const auto write = [&file](const auto& value)
            { file.write(reinterpret_cast<const char*>(&value), sizeof(value)); };
            file << "RIFF";
            write(36 + dataSize);
            file << "WAVEfmt ";
            write(std::uint32_t{16}); // Bytes until "data"
            write(std::uint16_t{1});  // Plain samples
            write(std::uint16_t{1});  // Channels
            write(FileSampleRate);
            write(std::uint32_t{FileSampleRate * sizeof(std::int16_t)});
            write(std::uint16_t{sizeof(std::int16_t)});
            write(std::uint16_t{16}); // Bits of a sample
            file << "data";
            write(dataSize);
            file.write(reinterpret_cast<const char*>(samples.data()), dataSize);
        }

        // Everything is in the memory afterwards.
        SoundSystem CreateSystem()
        {
            // The tests run at the same time, so each has a folder of its own.
            const std::filesystem::path folder =
                std::filesystem::temp_directory_path() /
                (std::string("SmallCaliberSounds") + testing::UnitTest::GetInstance()->current_test_info()->name());
            std::filesystem::create_directories(folder);
            for (const char* name : {"Shot1.wav", "ScoutShot1.wav", "Engine1.wav", "Victory1.wav"})
                WriteSound(folder / name);

            SoundSystem system = SoundSystem::Create(folder, SoundOutput::None);
            std::filesystem::remove_all(folder);

            return system;
        }

        // The loudness on the left and on the right.
        glm::vec2 Listen(SoundSystem& system, float seconds)
        {
            std::vector<float> samples(static_cast<std::size_t>(seconds * SoundSystem::RenderedSampleRate) *
                                       SoundSystem::RenderedChannels);
            system.Render(samples);

            glm::vec2 energy(0.0f);
            for (std::size_t index = 0; index < samples.size(); index += SoundSystem::RenderedChannels)
                energy += glm::vec2(samples[index] * samples[index], samples[index + 1] * samples[index + 1]);

            return glm::vec2(std::sqrt(energy.x), std::sqrt(energy.y));
        }

        TEST(SoundSystemTests, NothingIsHeardWithoutEvents)
        {
            SoundSystem system = CreateSystem();

            EXPECT_EQ(Listen(system, 0.1f), glm::vec2(0.0f));
        }

        TEST(SoundSystemTests, ShotOnTheRightIsHeardOnTheRight)
        {
            SoundSystem system = CreateSystem();
            system.Update(glm::vec2(10.0f, 10.0f), FrameTime);
            system.Play({.sound = Sound::ScoutShot, .place = glm::vec3(30.0f, 1.5f, 10.0f)});

            const glm::vec2 heard = Listen(system, 0.3f);

            EXPECT_GT(heard.y, heard.x * 1.5f);
            EXPECT_GT(heard.x, 0.0f); // The other ear is not deaf
        }

        TEST(SoundSystemTests, ShotOnTheLeftIsHeardOnTheLeft)
        {
            SoundSystem system = CreateSystem();
            system.Update(glm::vec2(10.0f, 10.0f), FrameTime);
            system.Play({.sound = Sound::ScoutShot, .place = glm::vec3(-10.0f, 1.5f, 10.0f)});

            const glm::vec2 heard = Listen(system, 0.3f);

            EXPECT_GT(heard.x, heard.y * 1.5f);
        }

        TEST(SoundSystemTests, OwnShotIsHeardInTheMiddle)
        {
            SoundSystem system = CreateSystem();
            system.Update(glm::vec2(10.0f, 10.0f), FrameTime);
            system.Play({.sound = Sound::Shot});

            const glm::vec2 heard = Listen(system, 0.3f);

            EXPECT_GT(heard.x, 0.0f);
            EXPECT_NEAR(heard.x, heard.y, heard.x * 0.01f);
        }

        TEST(SoundSystemTests, VolumeOfCategoryAndMasterSilenceSounds)
        {
            SoundSystem system = CreateSystem();
            Volumes volumes;
            volumes.categories[static_cast<std::size_t>(SoundCategory::Effects)] = 0.0f;
            system.SetVolumes(volumes);
            system.Play({.sound = Sound::Shot});
            EXPECT_EQ(Listen(system, 0.1f), glm::vec2(0.0f));

            volumes = Volumes{.master = 0.0f};
            system.SetVolumes(volumes);
            Listen(system, 0.1f); // The engine changes its volume softly
            EXPECT_EQ(Listen(system, 0.1f), glm::vec2(0.0f));
        }

        TEST(SoundSystemTests, FinishedSoundIsForgotten)
        {
            SoundSystem system = CreateSystem();
            system.Play({.sound = Sound::Shot});
            EXPECT_EQ(system.GetPlayingCount(), 1u);

            Listen(system, 5.0f);
            system.Update(glm::vec2(0.0f), FrameTime);

            EXPECT_EQ(system.GetPlayingCount(), 0u);
        }

        TEST(SoundSystemTests, FarSoundIsNotPlayed)
        {
            SoundSystem system = CreateSystem();
            system.Play({.sound = Sound::ScoutShot, .place = glm::vec3(0.0f, 0.0f, -300.0f)});

            EXPECT_EQ(system.GetPlayingCount(), 0u);
        }

        // Some frames in which these loops go on.
        void PlayLoops(SoundSystem& system, std::span<const SoundLoop> loops, int frameCount)
        {
            for (int frame = 0; frame < frameCount; ++frame)
            {
                system.SetLoops(loops);
                system.Update(glm::vec2(0.0f), FrameTime);
                Listen(system, FrameTime);
            }
        }

        TEST(SoundSystemTests, LoopGoesOnUntilItIsMissing)
        {
            SoundSystem system = CreateSystem();
            const std::vector<SoundLoop> loops{{.sound = Sound::Engine}};

            PlayLoops(system, loops, 120); // Much longer than the file
            EXPECT_TRUE(system.IsPlaying(Sound::Engine));
            EXPECT_GT(Listen(system, 0.1f).x, 0.0f);

            PlayLoops(system, {}, 120);
            EXPECT_FALSE(system.IsPlaying(Sound::Engine));
            EXPECT_EQ(Listen(system, 0.1f), glm::vec2(0.0f));
        }

        TEST(SoundSystemTests, MusicIsReadWhileItPlays)
        {
            const std::filesystem::path folder = std::filesystem::temp_directory_path() / "SmallCaliberMusic";
            std::filesystem::create_directories(folder);
            WriteSound(folder / "Level1Music1.wav");
            {
                SoundSystem system = SoundSystem::Create(folder, SoundOutput::None);
                const std::vector<SoundLoop> music{{.sound = Sound::Level1Music}};

                // Another thread reads the file, and the test mixes much faster than a player listens. So it waits a moment
                // after every frame, like a game.
                constexpr int FrameCount = 1000;
                constexpr int FileFrameCount = 12; // The file is shorter
                int heardCount = 0;
                for (int frame = 0; frame < FrameCount && heardCount <= FileFrameCount; ++frame)
                {
                    system.SetLoops(music);
                    system.Update(glm::vec2(0.0f), FrameTime);
                    if (Listen(system, FrameTime).x > 0.0f)
                        ++heardCount;
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }

                EXPECT_TRUE(system.IsPlaying(Sound::Level1Music));
                EXPECT_GT(heardCount, FileFrameCount); // It has begun again
            }
            std::filesystem::remove_all(folder); // The file is closed again
        }

        TEST(SoundSystemTests, MusicOfReportIsHeardOnce)
        {
            SoundSystem system = CreateSystem();
            const std::vector<SoundLoop> loops{{.sound = Sound::Victory}};

            PlayLoops(system, loops, 5);
            EXPECT_TRUE(system.IsPlaying(Sound::Victory));

            PlayLoops(system, loops, 60); // Much longer than the file
            EXPECT_FALSE(system.IsPlaying(Sound::Victory));
            EXPECT_EQ(Listen(system, 0.1f), glm::vec2(0.0f));
        }

        TEST(SoundSystemTests, LoopFollowsItsVolume)
        {
            SoundSystem system = CreateSystem();
            PlayLoops(system, std::vector<SoundLoop>{{.sound = Sound::Engine}}, 60);
            const float loud = Listen(system, 0.2f).x;

            PlayLoops(system, std::vector<SoundLoop>{{.sound = Sound::Engine, .volume = 0.2f}}, 60);

            EXPECT_LT(Listen(system, 0.2f).x, loud * 0.5f);
        }

        TEST(SoundSystemTests, SoundWithoutVolumeInMixIsNotPlayed)
        {
            SoundSystem system = CreateSystem();
            SoundMix mix = CreateDefaultMix();
            mix.volumes[static_cast<std::size_t>(Sound::Shot)] = 0.0f;
            system.SetMix(mix);
            system.Play({.sound = Sound::Shot});
            system.Play({.sound = Sound::ScoutShot});

            EXPECT_FALSE(system.IsPlaying(Sound::Shot));
            EXPECT_TRUE(system.IsPlaying(Sound::ScoutShot));
        }

        TEST(SoundSystemTests, MissingFolderIsSilent)
        {
            SoundSystem system = SoundSystem::Create("NoSuchFolder", SoundOutput::None);
            system.Play({.sound = Sound::Shot});

            EXPECT_EQ(system.GetPlayingCount(), 0u);
            EXPECT_EQ(Listen(system, 0.1f), glm::vec2(0.0f));
        }
    }
}
