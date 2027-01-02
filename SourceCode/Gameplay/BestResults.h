#pragma once

#include "Gameplay/LevelResult.h"

#include <filesystem>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // The best of everything that a player has ever reached in a level, perhaps in different tries.
    struct BestResult
    {
        int seconds = 0;
        LevelStars stars;

        [[nodiscard]] bool operator==(const BestResult&) const = default;
    };

    // By the names of the levels. A level that was never won is not there.
    using BestResults = std::map<std::string, BestResult, std::less<>>;

    // Takes what is better than before. Returns false if nothing is, or if the level was lost.
    [[nodiscard]] bool AddResult(BestResults& results, std::string_view level, const LevelResult& result,
                                 const LevelStars& stars);

    // Where the game goes on: the first level that was never won, or the last one. There must be at least one level.
    [[nodiscard]] const std::string& FindLevelToPlay(std::span<const std::string> campaign, const BestResults& results);

    [[nodiscard]] std::string ConvertToJSON(const BestResults& results);

    struct ParsedResults
    {
        BestResults results; // Also if there is a mistake: the levels without one
        std::string mistake; // Empty if there is none
    };

    [[nodiscard]] ParsedResults ParseBestResults(std::string_view JSONText);

    // Keeps the results between two runs of the game. Problems with the file go to the log; the game goes on.
    class BestResultsFile
    {
    public:
        // Reads the file. With an empty path nothing is read or written. A file with a mistake is copied to another name
        // first, because the next victory writes over it.
        explicit BestResultsFile(std::filesystem::path path);

        [[nodiscard]] const BestResults& GetResults() const noexcept;

        // Writes only what is better than before.
        void Add(std::string_view level, const LevelResult& result, const LevelStars& stars);

        // Forgets all of them.
        void Reset();

    private:
        void Save() const;

        std::filesystem::path m_path;
        BestResults m_results;
    };
}
