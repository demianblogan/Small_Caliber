#include "Editor/LevelDocument.h"

#include "Core/Files/TextFile.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelFile.h"

#include <format>
#include <system_error>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;

    void LevelDocument::Open(LevelLocation location, const Level& level)
    {
        m_location = std::move(location);
        m_currentText = Gameplay::ConvertToJSON(level);

        // The time first: if the file changes between both lines, that is noticed later.
        const std::filesystem::path path = Gameplay::GetLevelPath(m_location.directory, m_location.name);
        std::error_code error;
        m_fileTime = std::filesystem::last_write_time(path, error);
        const std::expected<Level, std::string> savedLevel = Gameplay::LoadLevel(path);
        m_savedText = savedLevel.has_value() ? Gameplay::ConvertToJSON(*savedLevel) : std::string();
    }

    const LevelLocation& LevelDocument::GetLocation() const noexcept
    {
        return m_location;
    }

    bool LevelDocument::IsChanged() const noexcept
    {
        return m_currentText != m_savedText;
    }

    std::expected<void, std::string> LevelDocument::Update(const Level& level)
    {
        m_currentText = Gameplay::ConvertToJSON(level);
        if (!IsChanged())
            RemoveAutosave();
        else if (!m_location.autosaveDirectory.empty())
            return Core::WriteTextFile(GetAutosavePath(), m_currentText);

        return {};
    }

    std::expected<void, std::string> LevelDocument::Save(const Level& level)
    {
        const std::filesystem::path path = Gameplay::GetLevelPath(m_location.directory, m_location.name);
        std::string text = Gameplay::ConvertToJSON(level);
        if (const auto written = Core::WriteTextFile(path, text); !written.has_value())
            return written;

        std::error_code error;
        m_fileTime = std::filesystem::last_write_time(path, error);
        m_savedText = std::move(text);
        m_currentText = m_savedText;
        RemoveAutosave();

        return {};
    }

    std::expected<void, std::string> LevelDocument::Rename(std::string name, const Level& level)
    {
        RemoveAutosave();
        m_location.name = std::move(name);

        return Update(level);
    }

    std::expected<std::optional<Level>, std::string> LevelDocument::LoadAutosave() const
    {
        const std::filesystem::path path = GetAutosavePath();
        std::error_code error;
        if (m_location.autosaveDirectory.empty() || !std::filesystem::is_regular_file(path, error))
            return std::nullopt;

        std::expected<Level, std::string> level = Gameplay::LoadLevel(path);
        if (!level.has_value())
            return std::unexpected(std::move(level.error()));

        const std::string text = Gameplay::ConvertToJSON(*level);

        return text == m_currentText || text == m_savedText ? std::nullopt : std::optional(std::move(*level));
    }

    void LevelDocument::RemoveAutosave() const noexcept
    {
        std::error_code error; // At worst the editor asks about the copy the next time
        if (!m_location.autosaveDirectory.empty())
            std::filesystem::remove(GetAutosavePath(), error);
    }

    std::expected<std::optional<Level>, std::string> LevelDocument::LoadOutsideChange()
    {
        const std::filesystem::path path = Gameplay::GetLevelPath(m_location.directory, m_location.name);
        std::error_code error;
        const std::filesystem::file_time_type fileTime = std::filesystem::last_write_time(path, error);
        if (error || fileTime == m_fileTime) // The file may be missing for a moment while Git changes the branch
            return std::nullopt;

        m_fileTime = fileTime;
        std::expected<Level, std::string> level = Gameplay::LoadLevel(path);
        if (!level.has_value())
        {
            m_savedText.clear(); // The level can be saved over the broken file
            return std::unexpected(std::move(level.error()));
        }

        std::string text = Gameplay::ConvertToJSON(*level);
        if (text == m_savedText)
            return std::nullopt;

        m_savedText = std::move(text);

        return IsChanged() ? std::optional(std::move(*level)) : std::nullopt;
    }

    std::filesystem::path LevelDocument::GetAutosavePath() const
    {
        const std::u8string name(m_location.name.begin(), m_location.name.end()); // UTF-8 and not the code page of Windows

        return m_location.autosaveDirectory / (name + u8".json");
    }
}
