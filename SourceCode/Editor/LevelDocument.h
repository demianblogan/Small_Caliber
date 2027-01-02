#pragma once

#include "Gameplay/Level.h"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace SmallCaliber::Editor
{
    struct LevelLocation
    {
        std::filesystem::path directory;         // With the folders of all levels
        std::filesystem::path autosaveDirectory; // Empty if nothing should be saved by itself
        std::string name;
    };

    // The files of the level that is being edited: the text and the picture of the painted ground. It knows if the level
    // differs from them, and as long as it does, a copy of the level lies in another folder: nothing is lost if the game or
    // the computer stops.
    class LevelDocument
    {
    public:
        // Reads the files to compare the level with it. A copy that an earlier run has left stays.
        void Open(LevelLocation location, const Gameplay::Level& level);

        [[nodiscard]] const LevelLocation& GetLocation() const noexcept;

        // The level is not the same as in its files. Undoing everything makes it the same again.
        [[nodiscard]] bool IsChanged() const noexcept;

        // Called after every change of the level. Writes the copy, or removes it if nothing is left to be saved.
        [[nodiscard]] std::expected<void, std::string> Update(const Gameplay::Level& level);

        [[nodiscard]] std::expected<void, std::string> Save(const Gameplay::Level& level);

        // The copy with changes that were never saved, if there is one and it differs from the level.
        [[nodiscard]] std::expected<std::optional<Gameplay::Level>, std::string> LoadAutosave() const;
        void RemoveAutosave() noexcept;

        // The same for a level that is not open.
        static void RemoveAutosave(const LevelLocation& location) noexcept;

        // What another program has written into the files since the last call, if it differs from the level. From then on the
        // level counts as changed.
        [[nodiscard]] std::expected<std::optional<Gameplay::Level>, std::string> LoadOutsideChange();

        // The texts of the level after another program has written their file, once.
        [[nodiscard]] std::expected<std::optional<Gameplay::LevelTexts>, std::string> LoadNewTexts();

    private:
        // What a level consists of, to compare it with another one.
        struct Content
        {
            std::string text; // As the game writes it, so that spaces and the order of the lines make no difference
            World::PaintedGround paintedGround;

            [[nodiscard]] bool operator==(const Content& other) const;
        };

        struct FileTimes
        {
            std::filesystem::file_time_type level;
            std::filesystem::file_time_type paintedGround; // The smallest possible one without such a file

            [[nodiscard]] bool operator==(const FileTimes&) const = default;
        };

        [[nodiscard]] static Content CreateContent(const Gameplay::Level& level);

        // Nothing if the level has no file.
        [[nodiscard]] std::optional<FileTimes> ReadFileTimes() const;

        // The smallest possible one without such a file.
        [[nodiscard]] std::filesystem::file_time_type ReadTextsTime() const;

        [[nodiscard]] std::filesystem::path GetPath() const;
        [[nodiscard]] static std::filesystem::path GetAutosavePath(const LevelLocation& location);

        // Comparing pictures takes too long for every frame.
        void CompareContents();

        LevelLocation m_location;

        Content m_saved;
        Content m_current;
        bool m_isChanged = false;

        // The one in the copy, if this run has written it: the picture is written again only after it was changed.
        std::optional<World::PaintedGround> m_autosavedGround;

        std::optional<FileTimes> m_fileTimes;
        std::filesystem::file_time_type m_textsTime;
    };
}
