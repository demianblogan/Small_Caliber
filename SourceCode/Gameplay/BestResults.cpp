#include "Gameplay/BestResults.h"

#include "Core/Files/Path.h"
#include "Core/Files/TextFile.h"
#include "Core/Logging/Log.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <system_error>
#include <utility>

namespace SmallCaliber::Gameplay
{
    using namespace Core;
    using JSON = nlohmann::ordered_json;

    namespace
    {
        constexpr const char* TimeKey = "best_seconds";

        struct StarProperty
        {
            const char* key = nullptr;
            bool LevelStars::* value = nullptr;
        };

        constexpr std::array StarProperties{StarProperty{"is_fast", &LevelStars::isFast},
                                            StarProperty{"is_untouched", &LevelStars::isUntouched},
                                            StarProperty{"is_additional_done", &LevelStars::isAdditionalDone}};

        // Nothing if it makes no sense.
        std::optional<BestResult> ReadResult(const JSON& object)
        {
            if (!object.is_object())
                return std::nullopt;

            const auto time = object.find(TimeKey);
            if (time == object.end() || !time->is_number_integer())
                return std::nullopt;

            const auto seconds = time->get<std::int64_t>();
            if (seconds < 0 || seconds > std::numeric_limits<int>::max())
                return std::nullopt;

            BestResult result{.seconds = static_cast<int>(seconds), .stars = {}};
            for (const StarProperty& star : StarProperties)
                if (const auto value = object.find(star.key); value != object.end())
                {
                    if (!value->is_boolean())
                        return std::nullopt;

                    result.stars.*star.value = value->get<bool>();
                }

            return result;
        }
    }

    bool AddResult(BestResults& results, std::string_view level, const LevelResult& result, const LevelStars& stars)
    {
        if (!result.isWon)
            return false;

        const auto known = results.find(level);
        if (known == results.end())
        {
            results.emplace(level, BestResult{.seconds = result.GetSeconds(), .stars = stars});
            return true;
        }

        BestResult best = known->second;
        best.seconds = std::min(best.seconds, result.GetSeconds());
        for (const StarProperty& star : StarProperties)
            best.stars.*star.value = best.stars.*star.value || stars.*star.value;

        return std::exchange(known->second, best) != best;
    }

    const std::string& FindLevelToPlay(std::span<const std::string> campaign, const BestResults& results)
    {
        const auto open = std::ranges::find_if(campaign, [&](const std::string& level) { return !results.contains(level); });

        return open != campaign.end() ? *open : campaign.back();
    }

    std::string ConvertToJSON(const BestResults& results)
    {
        JSON levels = JSON::object();
        for (const auto& [name, result] : results)
        {
            JSON& object = levels[name];
            object[TimeKey] = result.seconds;
            for (const StarProperty& star : StarProperties)
                object[star.key] = result.stars.*star.value;
        }

        JSON root;
        root["levels"] = std::move(levels);

        return root.dump(4) + '\n';
    }

    ParsedResults ParseBestResults(std::string_view JSONText)
    {
        ParsedResults parsed;
        JSON root;
        try
        {
            root = JSON::parse(JSONText);
        }
        catch (const JSON::parse_error& error)
        {
            parsed.mistake = error.what();
            return parsed;
        }

        const auto levels = root.is_object() ? root.find("levels") : root.end();
        if (levels == root.end() || !levels->is_object())
        {
            parsed.mistake = "there are no \"levels\"";
            return parsed;
        }

        for (const auto& [name, object] : levels->items())
            if (const std::optional<BestResult> result = ReadResult(object); result.has_value())
                parsed.results.emplace(name, *result);
            else
                parsed.mistake = std::format("the result of the level \"{}\" makes no sense", name);

        return parsed;
    }

    BestResultsFile::BestResultsFile(std::filesystem::path path)
        : m_path(std::move(path))
    {
        std::error_code error;
        if (m_path.empty() || !std::filesystem::exists(m_path, error))
            return;

        const std::expected<std::string, std::string> text = ReadTextFile(m_path);
        ParsedResults parsed =
            text.has_value() ? ParseBestResults(*text) : ParsedResults{.results = {}, .mistake = text.error()};
        m_results = std::move(parsed.results);
        if (parsed.mistake.empty())
            return;

        std::filesystem::path copy = m_path;
        copy.replace_extension(".broken.json");
        std::filesystem::copy_file(m_path, copy, std::filesystem::copy_options::overwrite_existing, error);
        Log::Write(LogCategory::Gameplay, LogLevel::Warning, "The best results have a mistake, the file is kept as {}: {}",
                   ConvertToUTF8(copy), parsed.mistake);
    }

    const BestResults& BestResultsFile::GetResults() const noexcept
    {
        return m_results;
    }

    void BestResultsFile::Add(std::string_view level, const LevelResult& result, const LevelStars& stars)
    {
        if (!m_path.empty() && AddResult(m_results, level, result, stars))
            Save();
    }

    void BestResultsFile::Reset()
    {
        if (m_path.empty())
            return;

        m_results.clear();
        Save();
        Log::Write(LogCategory::Gameplay, LogLevel::Info, "The best results were reset");
    }

    void BestResultsFile::Save() const
    {
        if (const auto written = WriteTextFile(m_path, ConvertToJSON(m_results)); !written.has_value())
            Log::Write(LogCategory::Gameplay, LogLevel::Error, "The best results are not saved: {}", written.error());
    }
}
