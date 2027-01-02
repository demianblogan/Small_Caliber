#pragma once

#include <expected>
#include <filesystem>
#include <span>
#include <string>

namespace SmallCaliber
{
    // What is written after the name of the program when it is started.
    struct LaunchOptions
    {
        // --settings <file>: settings to use instead of those of the player, for example for a test. Empty if not given.
        std::filesystem::path settingsPath;

        // --level <name>: the level to play, the name of a folder in Assets/Levels. Empty if not given.
        std::string levelName;

        // --editor: opens the editor of the levels at once. See LevelEditor.
        bool isEditorOpen = false;

        // --picture: takes a picture of the whole level from above and closes, see LevelPicture. With the default settings.
        bool isTakingPicture = false;

        // --measure: the game plays by itself, writes down how fast it is and closes, see MeasuringRun. It uses the default
        // settings, so --settings cannot be given, too.
        bool isMeasuring = false;

        // --mode <name>: measures only the modes whose names begin like that, for example Off or "FSR Quality". Empty if not
        // given: then all of them. Only together with --measure.
        std::string measuredMode;

        // --heavy-scene: the test ground with hundreds of things, see HeavyScene.h. Also together with --measure.
        bool isSceneHeavy = false;

        // --shooting: the tank fires as fast as it can while it is measured, for the speed in a battle. Only together with
        // --measure.
        bool isShooting = false;

        // --battle: many tanks fight around the player at the start of the level, see BattleScene.h. Also together with
        // --measure, then some of them explode one after the other.
        bool isBattle = false;

        // --near: the camera is as near as the player can have it. Fire and smoke fill most of the picture then. Only
        // together with --measure.
        bool isCameraNear = false;
    };

    // The arguments are those of wmain() without the first one, the name of the program. Returns a message if one of them
    // is not understood: starting with other settings than the wanted ones would be worse.
    [[nodiscard]] std::expected<LaunchOptions, std::string> ParseLaunchOptions(std::span<const wchar_t* const> arguments);
}
