#include "Editor/LevelFiles.h"

#include "Gameplay/LevelCatalog.h"

#include <algorithm>
#include <format>
#include <system_error>

namespace SmallCaliber::Editor
{
    namespace
    {
        bool IsLetter(char character) noexcept
        {
            return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
        }

        bool IsDigit(char character) noexcept
        {
            return character >= '0' && character <= '9';
        }

        std::filesystem::path GetLevelFolder(const std::filesystem::path& directory, std::string_view name)
        {
            return Gameplay::GetLevelPath(directory, name).parent_path();
        }
    }

    std::expected<void, std::string> CheckNewLevelName(const std::filesystem::path& directory, std::string_view name)
    {
        if (name.empty() || !IsLetter(name.front()) ||
            !std::ranges::all_of(name, [](char character) { return IsLetter(character) || IsDigit(character); }))
            return std::unexpected("The name needs English letters and digits only, and a letter at its beginning");

        // Windows does not tell large letters from small ones, and neither does this question.
        std::error_code error;
        if (std::filesystem::exists(GetLevelFolder(directory, name), error) || error)
            return std::unexpected(std::format("There is a level \"{}\" already", name));

        return {};
    }

    Gameplay::Level CreateNewLevel(std::string_view name)
    {
        constexpr glm::vec2 HalfSize(30.0f, 20.0f);

        Gameplay::Level level;
        level.title = name;
        level.light = Renderer::SceneLight{
            .sun = {.heightInDegrees = 45.0f, .headingInDegrees = 128.0f, .color = {1.0f, 0.914f, 0.786f}, .brightness = 4.2f},
            .sky = {.zenithColor = {0.195f, 0.275f, 0.43f},
                    .horizonColor = {0.42f, 0.47f, 0.52f},
                    .groundColor = {0.08f, 0.1f, 0.04f},
                    .brightness = 1.0f},
            .clouds = {.shadowStrength = 30},
        };
        for (const glm::vec2 side :
             {glm::vec2(-1.0f, 1.0f), glm::vec2(-1.0f, -1.0f), glm::vec2(1.0f, -1.0f), glm::vec2(1.0f, 1.0f)})
            level.border.push_back(Gameplay::BorderCorner{.place = side * HalfSize});

        return level;
    }

    std::expected<void, std::string> RenameLevel(const std::filesystem::path& directory,
                                                 const std::vector<std::string>& campaign, std::string_view name,
                                                 std::string_view newName)
    {
        if (const auto checked = CheckNewLevelName(directory, newName); !checked.has_value())
            return checked;

        const std::filesystem::path folder = GetLevelFolder(directory, name);
        const std::filesystem::path newFolder = GetLevelFolder(directory, newName);
        std::error_code error;
        std::filesystem::rename(folder, newFolder, error);
        if (error)
            return std::unexpected(std::format("The folder of the level \"{}\" could not be renamed", name));

        std::vector<std::string> newCampaign = campaign;
        std::ranges::replace(newCampaign, name, std::string(newName));
        if (newCampaign == campaign)
            return {};

        const auto saved = Gameplay::SaveCampaign(directory, newCampaign);
        if (!saved.has_value())
            std::filesystem::rename(newFolder, folder, error);

        return saved;
    }
}
