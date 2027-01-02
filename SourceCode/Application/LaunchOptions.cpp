#include "Application/LaunchOptions.h"

#include "Core/Files/Path.h"

#include <cstddef>
#include <format>
#include <string_view>

namespace SmallCaliber
{
    std::expected<LaunchOptions, std::string> ParseLaunchOptions(std::span<const wchar_t* const> arguments)
    {
        LaunchOptions options;
        for (std::size_t index = 0; index < arguments.size(); ++index)
        {
            const std::wstring_view argument = arguments[index];
            if (argument == L"--measure")
            {
                options.isMeasuring = true;
                continue;
            }

            if (argument == L"--editor")
            {
                options.isEditorOpen = true;
                continue;
            }

            if (argument == L"--picture")
            {
                options.isTakingPicture = true;
                continue;
            }

            if (argument == L"--heavy-scene")
            {
                options.isSceneHeavy = true;
                continue;
            }

            if (argument == L"--shooting")
            {
                options.isShooting = true;
                continue;
            }

            if (argument == L"--battle")
            {
                options.isBattle = true;
                continue;
            }

            if (argument == L"--near")
            {
                options.isCameraNear = true;
                continue;
            }

            if (argument == L"--level")
            {
                ++index;
                if (index == arguments.size())
                    return std::unexpected("The launch option --level needs the name of a level");

                options.levelName = Core::ConvertToUTF8(arguments[index]);
                continue;
            }

            if (argument == L"--mode")
            {
                ++index;
                if (index == arguments.size())
                    return std::unexpected("The launch option --mode needs the name of a mode");

                options.measuredMode = Core::ConvertToUTF8(arguments[index]);
                continue;
            }

            if (argument != L"--settings")
                return std::unexpected(std::format("Unknown launch option: {}", Core::ConvertToUTF8(argument)));

            ++index;
            if (index == arguments.size())
                return std::unexpected("The launch option --settings needs the path of a file");

            options.settingsPath = arguments[index];
        }

        if (options.isMeasuring && options.isTakingPicture)
            return std::unexpected("The launch options --measure and --picture cannot be used together");

        if (!options.measuredMode.empty() && !options.isMeasuring)
            return std::unexpected("The launch option --mode works only together with --measure");

        if (options.isShooting && !options.isMeasuring)
            return std::unexpected("The launch option --shooting works only together with --measure");

        if (options.isCameraNear && !options.isMeasuring)
            return std::unexpected("The launch option --near works only together with --measure");

        if (options.isBattle && (options.isSceneHeavy || options.isEditorOpen))
            return std::unexpected("The launch option --battle cannot be used together with --heavy-scene or --editor");

        if (options.isEditorOpen && (options.isMeasuring || options.isTakingPicture))
            return std::unexpected("The launch option --editor cannot be used together with --measure or --picture");

        if (options.isMeasuring && !options.settingsPath.empty())
            return std::unexpected("The launch options --measure and --settings cannot be used together");

        return options;
    }
}
