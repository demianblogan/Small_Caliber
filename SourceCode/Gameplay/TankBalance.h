#pragma once

#include "Gameplay/EnemySenses.h"
#include "Gameplay/Level.h"
#include "Gameplay/TankDriving.h"

#include <glm/trigonometric.hpp>

#include <array>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // The numbers that decide how the game plays. They are found by trying them out, so they are in a file and not in the
    // code.
    struct TankBalance
    {
        TankHandling player;

        // Both found by the number of the kind.
        std::array<TankHandling, EnemyNames.size()> enemies;
        std::array<SenseRanges, EnemyNames.size()> senses;

        [[nodiscard]] bool operator==(const TankBalance&) const = default;
    };

    // One number of a tank: how it is written to the file and which values make sense.
    template <typename Numbers>
    struct NumberProperty
    {
        std::string_view key;
        float Numbers::* value = nullptr;
        float min = 0.0f;
        float max = 0.0f;

        // The file and the developer console show the value divided by this: angles are in degrees there, shares in percent.
        float unit = 1.0f;
    };

    using HandlingProperty = NumberProperty<TankHandling>;
    using SenseProperty = NumberProperty<SenseRanges>;

    inline constexpr std::array HandlingProperties{
        HandlingProperty{.key = "max_speed", .value = &TankHandling::maxSpeed, .min = 1.0f, .max = 20.0f},
        HandlingProperty{.key = "reverse_speed", .value = &TankHandling::reverseSpeed, .min = 1.0f, .max = 20.0f},
        HandlingProperty{.key = "acceleration", .value = &TankHandling::acceleration, .min = 1.0f, .max = 60.0f},
        HandlingProperty{.key = "braking", .value = &TankHandling::braking, .min = 1.0f, .max = 60.0f},
        HandlingProperty{.key = "turn_speed_degrees",
                         .value = &TankHandling::turnSpeed,
                         .min = 30.0f,
                         .max = 720.0f,
                         .unit = glm::radians(1.0f)},
        HandlingProperty{.key = "turret_turn_speed_degrees",
                         .value = &TankHandling::turretTurnSpeed,
                         .min = 30.0f,
                         .max = 1080.0f,
                         .unit = glm::radians(1.0f)},
        HandlingProperty{.key = "reload_seconds", .value = &TankHandling::reloadTime, .min = 0.1f, .max = 5.0f},
        HandlingProperty{.key = "shell_speed", .value = &TankHandling::shellSpeed, .min = 5.0f, .max = 100.0f},
        HandlingProperty{.key = "shell_range", .value = &TankHandling::shellRange, .min = 5.0f, .max = 40.0f},
        HandlingProperty{
            .key = "pitch_sway_percent", .value = &TankHandling::pitchSway, .min = 0.0f, .max = 300.0f, .unit = 0.01f},
        HandlingProperty{
            .key = "roll_sway_percent", .value = &TankHandling::rollSway, .min = 0.0f, .max = 300.0f, .unit = 0.01f},
        HandlingProperty{.key = "sway_frequency", .value = &TankHandling::swayFrequency, .min = 0.5f, .max = 4.0f},
        HandlingProperty{
            .key = "sway_damping_percent", .value = &TankHandling::swayDamping, .min = 5.0f, .max = 100.0f, .unit = 0.01f},
    };

    inline constexpr std::array SenseProperties{
        SenseProperty{.key = "sight_radius", .value = &SenseRanges::sightRadius, .min = 0.0f, .max = 60.0f},
        SenseProperty{.key = "sight_angle_degrees",
                      .value = &SenseRanges::sightAngle,
                      .min = 10.0f,
                      .max = 360.0f,
                      .unit = glm::radians(1.0f)},
        SenseProperty{.key = "engine_hearing_radius", .value = &SenseRanges::engineRadius, .min = 0.0f, .max = 60.0f},
        SenseProperty{.key = "shot_hearing_radius", .value = &SenseRanges::shotRadius, .min = 0.0f, .max = 100.0f},
    };

    // The balance as JSON and back. A value that is missing or makes no sense becomes the default one and is reported in the
    // log, the others are kept. Returns a message if the text is not JSON at all.
    [[nodiscard]] std::string ConvertToJSON(const TankBalance& balance);
    [[nodiscard]] std::expected<TankBalance, std::string> ParseTankBalance(std::string_view JSONText);

    // The balance on the disk. The game reads the copy that the build puts next to it. A change is saved to that copy and also
    // to the project, from where it gets into Git and into the next build.
    class TankBalanceFile
    {
    public:
        // The path in the project is empty if the game does not run from there.
        TankBalanceFile(std::filesystem::path gamePath, std::filesystem::path projectPath);

        // Without a usable file these are the default numbers, and the log tells why.
        [[nodiscard]] TankBalance Load();

        // Returns a message if a file cannot be written.
        [[nodiscard]] std::expected<void, std::string> Save(const TankBalance& balance);

        // What was loaded or saved last.
        [[nodiscard]] const TankBalance& GetSaved() const noexcept;

    private:
        std::filesystem::path m_gamePath;
        std::filesystem::path m_projectPath;
        TankBalance m_saved;
    };
}
