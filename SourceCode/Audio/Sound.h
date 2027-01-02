#pragma once

#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace SmallCaliber::Audio
{
    // The player can change the volume of each of them.
    enum class SoundCategory
    {
        Effects, // The battle
        Ambient, // The landscape
        UI,
        Music,
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 4> SoundCategoryNames{"Effects", "Ambient", "UI", "Music"};

    // Everything that can be heard in the game.
    enum class Sound
    {
        // The tank of the player
        Shot,
        Engine,
        Tracks,
        WaterDrive,
        PlayerHit,
        // The enemies
        ScoutShot,
        ScoutEngine,
        ScoutHit,
        // Any tank
        TankDestroyed,
        Fire,
        WreckPush,
        // Where a shell ends
        Explosion,
        Splash,
        HitStone,
        // What breaks
        Fence,
        TreeCrack,
        TreeFall,
        Logs,
        Sandbags,
        Bush,
        Hay,
        Barrel,
        // The landscape
        Brook,
        Wind,
        Grass,
        Leaves,
        Birds,
        // The missions, the report and its buttons
        CrateReward,
        Circle,
        NoteShown,
        NoteHidden,
        MissionCompleted,
        MissionFailed,
        Star,
        Stamp,
        Button,
        Hover,
        // The music of the levels, and of the report at their end
        Level1Music,
        Victory,
        Defeat,
    };

    struct SoundDescription
    {
        // The files are Assets/Sounds/<name>1.wav, <name>2.wav and so on. They are variations of the same sound: one of them
        // is chosen every time, so that a battle does not sound like a machine.
        std::string_view name;

        SoundCategory category = SoundCategory::Effects;
        float volume = 1.0f; // Until somebody chooses another one, see SoundMix
        float reach = 60.0f; // In meters. Farther away it cannot be heard. 0 for a sound that never has a place
        bool isLoop = false; // Begins again when it is over, see SoundLoop

        // If everything plays at once, the more important sounds are left.
        int importance = 0;
        std::size_t maxCount = 4; // How many of them can be heard at the same time
    };

    // In the order of the values of Sound. The reaches are larger than the picture: one hears more than one sees.
    inline constexpr std::array Sounds{
        SoundDescription{.name = "Shot", .volume = 0.80f, .reach = 0.0f, .importance = 3},
        SoundDescription{.name = "Engine", .volume = 0.35f, .reach = 0.0f, .isLoop = true, .maxCount = 2},
        SoundDescription{.name = "Tracks", .volume = 0.20f, .reach = 0.0f, .isLoop = true, .maxCount = 2},
        SoundDescription{.name = "WaterDrive", .volume = 0.50f, .reach = 35.0f, .isLoop = true, .maxCount = 3},
        SoundDescription{.name = "PlayerHit", .volume = 0.85f, .reach = 0.0f, .importance = 4, .maxCount = 3},
        SoundDescription{.name = "ScoutShot", .volume = 0.90f, .reach = 130.0f, .importance = 3},
        SoundDescription{.name = "ScoutEngine", .volume = 0.35f, .reach = 45.0f, .isLoop = true, .maxCount = 4},
        SoundDescription{.name = "ScoutHit", .volume = 0.75f, .reach = 80.0f, .importance = 3},
        SoundDescription{.name = "TankDestroyed", .volume = 1.00f, .reach = 120.0f, .importance = 4, .maxCount = 3},
        SoundDescription{.name = "Fire", .volume = 0.45f, .reach = 30.0f, .isLoop = true, .maxCount = 3},
        SoundDescription{.name = "WreckPush", .volume = 0.50f, .reach = 40.0f, .isLoop = true, .maxCount = 2},
        SoundDescription{.name = "Explosion", .volume = 0.75f, .reach = 80.0f, .importance = 2},
        SoundDescription{.name = "Splash", .volume = 0.70f, .reach = 70.0f, .importance = 2},
        SoundDescription{.name = "HitStone", .volume = 0.70f, .reach = 70.0f, .importance = 2},
        SoundDescription{.name = "Fence", .volume = 0.65f, .reach = 50.0f, .importance = 1, .maxCount = 3},
        SoundDescription{.name = "TreeCrack", .volume = 0.55f, .reach = 55.0f, .importance = 1, .maxCount = 3},
        SoundDescription{.name = "TreeFall", .volume = 0.65f, .reach = 55.0f, .importance = 1, .maxCount = 3},
        SoundDescription{.name = "Logs", .volume = 0.65f, .reach = 50.0f, .importance = 1, .maxCount = 2},
        SoundDescription{.name = "Sandbags", .volume = 0.70f, .reach = 50.0f, .importance = 1, .maxCount = 2},
        SoundDescription{.name = "Bush", .volume = 0.40f, .reach = 30.0f, .maxCount = 3},
        SoundDescription{.name = "Hay", .volume = 0.45f, .reach = 35.0f, .maxCount = 2},
        SoundDescription{.name = "Barrel", .volume = 0.60f, .reach = 50.0f, .importance = 1, .maxCount = 3},
        SoundDescription{.name = "Brook",
                         .category = SoundCategory::Ambient,
                         .volume = 0.30f,
                         .reach = 32.0f,
                         .isLoop = true,
                         .maxCount = 2},
        SoundDescription{
            .name = "Wind", .category = SoundCategory::Ambient, .volume = 0.14f, .reach = 0.0f, .isLoop = true, .maxCount = 1},
        SoundDescription{.name = "Grass",
                         .category = SoundCategory::Ambient,
                         .volume = 0.08f,
                         .reach = 0.0f,
                         .isLoop = true,
                         .maxCount = 1},
        SoundDescription{.name = "Leaves",
                         .category = SoundCategory::Ambient,
                         .volume = 0.11f,
                         .reach = 0.0f,
                         .isLoop = true,
                         .maxCount = 1},
        SoundDescription{.name = "Birds", .category = SoundCategory::Ambient, .volume = 0.40f, .reach = 70.0f, .maxCount = 2},
        SoundDescription{
            .name = "CrateReward", .category = SoundCategory::UI, .volume = 0.50f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "Circle", .category = SoundCategory::UI, .volume = 0.50f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "NoteShown", .category = SoundCategory::UI, .volume = 0.45f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "NoteHidden", .category = SoundCategory::UI, .volume = 0.45f, .reach = 0.0f, .importance = 5},
        SoundDescription{
            .name = "MissionCompleted", .category = SoundCategory::UI, .volume = 0.50f, .reach = 0.0f, .importance = 5},
        SoundDescription{
            .name = "MissionFailed", .category = SoundCategory::UI, .volume = 0.50f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "Star", .category = SoundCategory::UI, .volume = 0.55f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "Stamp", .category = SoundCategory::UI, .volume = 0.65f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "Button", .category = SoundCategory::UI, .volume = 0.30f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "Hover", .category = SoundCategory::UI, .volume = 0.15f, .reach = 0.0f, .importance = 5},
        SoundDescription{.name = "Level1Music",
                         .category = SoundCategory::Music,
                         .volume = 0.35f,
                         .reach = 0.0f,
                         .isLoop = true,
                         .maxCount = 1},
        SoundDescription{.name = "Victory", .category = SoundCategory::Music, .volume = 0.50f, .reach = 0.0f, .maxCount = 1},
        SoundDescription{.name = "Defeat", .category = SoundCategory::Music, .volume = 0.50f, .reach = 0.0f, .maxCount = 1},
    };
    static_assert(Sounds.size() == static_cast<std::size_t>(Sound::Defeat) + 1);

    [[nodiscard]] constexpr const SoundDescription& Describe(Sound sound) noexcept
    {
        return Sounds[static_cast<std::size_t>(sound)];
    }

    // Something has happened that is heard once.
    struct SoundEvent
    {
        Sound sound = Sound::Shot;

        // Empty for what belongs to the player: their tank, the interface and the music. It is equally loud on all sides then.
        std::optional<glm::vec3> place;

        float volume = 1.0f; // A part of the one of the sound
        float pitch = 1.0f;
    };

    // Something that is heard as long as it goes on, such as an engine. A sound that is no loop is heard once then, but ends
    // early if its source does, such as the music of a report.
    struct SoundLoop
    {
        Sound sound = Sound::Engine;
        std::uint32_t source = 0; // Tells two loops of the same sound apart, for example two tanks
        std::optional<glm::vec3> place;
        float volume = 1.0f;
        float pitch = 1.0f;
    };
}
