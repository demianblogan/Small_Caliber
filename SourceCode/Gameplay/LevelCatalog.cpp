#include "Gameplay/LevelCatalog.h"

#include "Core/Files/Path.h"
#include "Core/Files/TextFile.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cassert>
#include <format>
#include <iterator>
#include <optional>
#include <system_error>
#include <utility>

namespace SmallCaliber::Gameplay
{
    using JSON = nlohmann::json;

    namespace
    {
        // Only the title, because the whole level is large. A level with a mistake is called by its folder.
        std::string ReadTitle(const std::filesystem::path& path, const std::string& name)
        {
            const std::expected<std::string, std::string> text = Core::ReadTextFile(path);
            const JSON root = text.has_value() ? JSON::parse(*text, nullptr, false) : JSON();
            const auto title = root.is_object() ? root.find("title") : root.end();

            return title != root.end() && title->is_string() ? title->get<std::string>() : name;
        }
    }

    std::string GetTitleWithNumber(const LevelCatalog& catalog, std::string_view name)
    {
        const auto found = catalog.titles.find(name);
        const std::string title = found != catalog.titles.end() ? found->second : std::string(name);
        const auto level = std::ranges::find(catalog.campaign, name);

        return level != catalog.campaign.end() ? std::format("Level {}. {}", level - catalog.campaign.begin() + 1, title)
                                               : title;
    }

    std::optional<std::string> FindNextLevel(const LevelCatalog& catalog, std::string_view name)
    {
        const auto level = std::ranges::find(catalog.campaign, name);
        if (level == catalog.campaign.end() || std::next(level) == catalog.campaign.end())
            return std::nullopt;

        return *std::next(level);
    }

    std::expected<std::vector<std::string>, std::string> ParseCampaign(std::string_view JSONText)
    {
        const JSON root = JSON::parse(JSONText, nullptr, false);
        if (root.is_discarded())
            return std::unexpected("The campaign is not valid JSON");

        const auto levels = root.is_object() ? root.find("levels") : root.end();
        if (levels == root.end() || !levels->is_array() || levels->empty())
            return std::unexpected("The campaign needs a list \"levels\" with at least one level");

        std::vector<std::string> names;
        for (const JSON& level : *levels)
        {
            if (!level.is_string() || level.get_ref<const std::string&>().empty())
                return std::unexpected("A level of the campaign has to be the name of its folder in quotation marks");

            std::string name = level.get<std::string>();
            if (std::ranges::contains(names, name))
                return std::unexpected(std::format("The level \"{}\" is in the campaign twice", name));

            names.push_back(std::move(name));
        }

        return names;
    }

    std::expected<LevelCatalog, std::string> LoadLevelCatalog(const std::filesystem::path& directory)
    {
        const std::filesystem::path campaignPath = directory / "Campaign.json";
        const std::expected<std::string, std::string> text = Core::ReadTextFile(campaignPath);
        if (!text.has_value())
            return std::unexpected(text.error());

        std::expected<std::vector<std::string>, std::string> campaign = ParseCampaign(*text);
        if (!campaign.has_value())
            return std::unexpected(std::format("{}: {}", Core::ConvertToUTF8(campaignPath), campaign.error()));

        LevelCatalog catalog{.campaign = std::move(*campaign)};
        std::error_code error;
        for (const std::string& name : catalog.campaign)
            if (!std::filesystem::is_regular_file(GetLevelPath(directory, name), error))
                return std::unexpected(std::format("{}: there is no level \"{}\"", Core::ConvertToUTF8(campaignPath), name));

        // Without exceptions: a folder that disappears meanwhile only ends the search.
        for (std::filesystem::directory_iterator entry(directory, error), end; !error && entry != end; entry.increment(error))
        {
            std::error_code fileError;
            const std::string name = Core::ConvertToUTF8(entry->path().filename());
            if (std::filesystem::is_regular_file(entry->path() / "Level.json", fileError) &&
                !std::ranges::contains(catalog.campaign, name))
                catalog.otherLevels.push_back(name);
        }
        std::ranges::sort(catalog.otherLevels);

        for (const std::vector<std::string>* names : {&catalog.campaign, &catalog.otherLevels})
            for (const std::string& name : *names)
                catalog.titles.emplace(name, ReadTitle(GetLevelPath(directory, name), name));

        return catalog;
    }

    std::expected<void, std::string> SaveCampaign(const std::filesystem::path& directory,
                                                  const std::vector<std::string>& campaign)
    {
        assert(!campaign.empty());

        constexpr int Indent = 4;

        return Core::WriteTextFile(directory / "Campaign.json", JSON{{"levels", campaign}}.dump(Indent) + '\n');
    }

    std::filesystem::path GetLevelPath(const std::filesystem::path& directory, std::string_view name)
    {
        // The names are UTF-8, but a path made of a std::string would take them for the code page of Windows.
        return directory / std::filesystem::path(std::u8string(name.begin(), name.end())) / "Level.json";
    }
}
