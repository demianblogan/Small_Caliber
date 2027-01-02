#include "Editor/LevelFiles.h"

#include "Gameplay/LevelFile.h"

#include <format>
#include <system_error>
#include <utility>
#include <vector>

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

        char MakeLarge(char letter) noexcept
        {
            return letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
        }
    }

    std::string FindFolderName(const std::filesystem::path& directory, std::string_view title)
    {
        std::string name;
        bool isStartOfWord = true;
        for (const char character : title)
        {
            const bool isUsed = IsLetter(character) || (IsDigit(character) && !name.empty());
            if (isUsed)
                name += isStartOfWord ? MakeLarge(character) : character;
            isStartOfWord = !isUsed;
        }
        if (name.empty())
            name = "Level";

        // Windows does not tell large letters from small ones, and neither does this question.
        const auto isThere = [&directory](const std::string& folder)
        {
            std::error_code error;

            return std::filesystem::exists(Gameplay::GetLevelPath(directory, folder).parent_path(), error);
        };
        std::string freeName = name;
        for (int number = 2; isThere(freeName); ++number)
            freeName = std::format("{}{}", name, number);

        return freeName;
    }

    Gameplay::Level CreateNewLevel(std::string_view title)
    {
        constexpr glm::vec2 HalfSize(30.0f, 20.0f);

        Gameplay::Level level;
        level.title = title;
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

    std::expected<void, std::string> ChangeTitle(const std::filesystem::path& directory, std::string_view name,
                                                 std::string title)
    {
        const std::filesystem::path path = Gameplay::GetLevelPath(directory, name);
        std::expected<Gameplay::Level, std::string> level = Gameplay::LoadLevel(path);
        if (!level.has_value())
            return std::unexpected(std::move(level.error()));

        level->title = std::move(title);

        return Gameplay::SaveLevel(path, *level);
    }

    bool CanBeDeleted(const Gameplay::LevelCatalog& catalog, std::string_view name)
    {
        const bool isLast = catalog.campaign.size() == 1 && catalog.campaign.front() == name;

        return !isLast && name != Gameplay::TestLevelName;
    }

    std::expected<void, std::string> DeleteLevel(
        const std::filesystem::path& directory, const Gameplay::LevelCatalog& catalog, std::string_view name,
        const std::function<std::expected<void, std::string>(const std::filesystem::path&)>& removeFolder)
    {
        // The campaign first: with a level that is not there the game would not start.
        std::vector<std::string> campaign = catalog.campaign;
        if (std::erase(campaign, name) > 0)
            if (const auto saved = Gameplay::SaveCampaign(directory, campaign); !saved.has_value())
                return saved;

        return removeFolder(Gameplay::GetLevelPath(directory, name).parent_path());
    }
}
