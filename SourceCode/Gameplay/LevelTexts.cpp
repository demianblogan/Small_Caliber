#include "Gameplay/LevelTexts.h"

#include "Core/Files/Path.h"
#include "Core/Files/TextFile.h"

#include <nlohmann/json.hpp>

#include <format>
#include <system_error>
#include <utility>

namespace SmallCaliber::Gameplay
{
    using JSON = nlohmann::json;

    std::expected<LevelTexts, std::string> ParseLevelTexts(std::string_view JSONText)
    {
        constexpr const char* Language = "english";

        JSON root;
        try
        {
            root = JSON::parse(JSONText);
        }
        catch (const JSON::parse_error& error)
        {
            return std::unexpected(std::format("The texts are not valid JSON: {}", error.what())); // Names the line
        }
        if (!root.is_object())
            return std::unexpected("The texts have to be in curly brackets");

        LevelTexts texts;
        for (const auto& [name, languages] : root.items())
        {
            const auto text = languages.is_object() ? languages.find(Language) : languages.end();
            if (text == languages.end() || !text->is_string() || text->get_ref<const std::string&>().empty())
                return std::unexpected(std::format("The text \"{}\" needs \"{}\": \"...\"", name, Language));

            texts.emplace(name, text->get<std::string>());
        }

        return texts;
    }

    std::filesystem::path GetLevelTextsPath(const std::filesystem::path& levelPath)
    {
        return levelPath.parent_path() / "Texts.json";
    }

    std::expected<LevelTexts, std::string> LoadLevelTexts(const std::filesystem::path& path)
    {
        std::error_code error;
        if (!std::filesystem::exists(path, error))
            return LevelTexts();

        const std::expected<std::string, std::string> file = Core::ReadTextFile(path);
        if (!file.has_value())
            return std::unexpected(file.error());

        std::expected<LevelTexts, std::string> texts = ParseLevelTexts(*file);
        if (!texts.has_value())
            return std::unexpected(std::format("{}: {}", Core::ConvertToUTF8(path), texts.error()));

        return texts;
    }
}
