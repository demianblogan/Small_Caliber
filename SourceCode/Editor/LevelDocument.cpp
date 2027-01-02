#include "Editor/LevelDocument.h"

#include "Core/Files/TextFile.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelFile.h"

#include <system_error>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;

    void LevelDocument::Open(LevelLocation location, const Level& level)
    {
        m_location = std::move(location);
        m_current = CreateContent(level);
        m_autosavedGround.reset();

        // The times first: if a file changes between both lines, that is noticed later.
        m_fileTimes = ReadFileTimes();
        m_textsTime = ReadTextsTime();
        const std::expected<Level, std::string> savedLevel = Gameplay::LoadLevel(GetPath());
        m_saved = savedLevel.has_value() ? CreateContent(*savedLevel) : Content();
        CompareContents();
    }

    const LevelLocation& LevelDocument::GetLocation() const noexcept
    {
        return m_location;
    }

    bool LevelDocument::IsChanged() const noexcept
    {
        return m_isChanged;
    }

    std::expected<void, std::string> LevelDocument::Update(const Level& level)
    {
        m_current = CreateContent(level);
        CompareContents();
        if (!m_isChanged)
            RemoveAutosave();
        else if (!m_location.autosaveDirectory.empty())
        {
            if (m_autosavedGround != level.paintedGround)
            {
                m_autosavedGround.reset();
                if (const auto saved = Gameplay::SavePaintedGround(GetAutosavePath(m_location), level.paintedGround);
                    !saved.has_value())
                    return saved;

                m_autosavedGround = level.paintedGround;
            }

            return Core::WriteTextFile(GetAutosavePath(m_location), m_current.text);
        }

        return {};
    }

    std::expected<void, std::string> LevelDocument::Save(const Level& level)
    {
        if (const auto written = Gameplay::SaveLevel(GetPath(), level); !written.has_value())
            return written;

        m_fileTimes = ReadFileTimes();
        m_saved = CreateContent(level);
        m_current = m_saved;
        CompareContents();
        RemoveAutosave();

        return {};
    }

    std::expected<std::optional<Level>, std::string> LevelDocument::LoadAutosave() const
    {
        const std::filesystem::path path = GetAutosavePath(m_location);
        std::error_code error;
        if (m_location.autosaveDirectory.empty() || !std::filesystem::is_regular_file(path, error))
            return std::nullopt;

        std::expected<Level, std::string> level = Gameplay::LoadLevel(path);
        if (!level.has_value())
            return std::unexpected(std::move(level.error()));

        // The copy has no texts of its own.
        std::expected<Gameplay::LevelTexts, std::string> texts =
            Gameplay::LoadLevelTexts(Gameplay::GetLevelTextsPath(GetPath()));
        if (!texts.has_value())
            return std::unexpected(std::move(texts.error()));

        level->texts = std::move(*texts);
        const Content content = CreateContent(*level);

        return content == m_current || content == m_saved ? std::nullopt : std::optional(std::move(*level));
    }

    void LevelDocument::RemoveAutosave() noexcept
    {
        m_autosavedGround.reset();
        RemoveAutosave(m_location);
    }

    void LevelDocument::RemoveAutosave(const LevelLocation& location) noexcept
    {
        if (location.autosaveDirectory.empty())
            return;

        const std::filesystem::path path = GetAutosavePath(location);
        std::error_code error; // At worst the editor asks about the copy the next time
        std::filesystem::remove(path, error);
        std::filesystem::remove(Gameplay::GetPaintedGroundPath(path), error);
    }

    std::expected<std::optional<Level>, std::string> LevelDocument::LoadOutsideChange()
    {
        const std::optional<FileTimes> fileTimes = ReadFileTimes();
        if (!fileTimes.has_value() || fileTimes == m_fileTimes) // It may be missing for a moment while Git changes the branch
            return std::nullopt;

        m_fileTimes = fileTimes;
        std::expected<Level, std::string> level = Gameplay::LoadLevel(GetPath());
        if (!level.has_value())
        {
            m_saved = Content(); // The level can be saved over the broken file
            CompareContents();
            return std::unexpected(std::move(level.error()));
        }

        Content content = CreateContent(*level);
        if (content == m_saved)
            return std::nullopt;

        m_saved = std::move(content);
        CompareContents();

        return m_isChanged ? std::optional(std::move(*level)) : std::nullopt;
    }

    std::expected<std::optional<Gameplay::LevelTexts>, std::string> LevelDocument::LoadNewTexts()
    {
        const std::filesystem::file_time_type time = ReadTextsTime();
        if (time == m_textsTime)
            return std::nullopt;

        m_textsTime = time;

        return Gameplay::LoadLevelTexts(Gameplay::GetLevelTextsPath(GetPath()))
            .transform([](Gameplay::LevelTexts texts) { return std::optional(std::move(texts)); });
    }

    std::filesystem::file_time_type LevelDocument::ReadTextsTime() const
    {
        std::error_code error;
        const auto time = std::filesystem::last_write_time(Gameplay::GetLevelTextsPath(GetPath()), error);

        return error ? std::filesystem::file_time_type::min() : time;
    }

    bool LevelDocument::Content::operator==(const Content& other) const
    {
        if (text != other.text)
            return false;
        if (paintedGround == other.paintedGround) // The same picture, or none at all
            return true;

        return paintedGround != nullptr && other.paintedGround != nullptr && *paintedGround == *other.paintedGround;
    }

    LevelDocument::Content LevelDocument::CreateContent(const Level& level)
    {
        return Content{.text = Gameplay::ConvertToJSON(level), .paintedGround = level.paintedGround};
    }

    std::optional<LevelDocument::FileTimes> LevelDocument::ReadFileTimes() const
    {
        const std::filesystem::path path = GetPath();
        std::error_code error;
        FileTimes times{.level = std::filesystem::last_write_time(path, error),
                        .paintedGround = std::filesystem::file_time_type::min()};
        if (error)
            return std::nullopt;

        const auto paintedGroundTime = std::filesystem::last_write_time(Gameplay::GetPaintedGroundPath(path), error);
        if (!error)
            times.paintedGround = paintedGroundTime;

        return times;
    }

    std::filesystem::path LevelDocument::GetPath() const
    {
        return Gameplay::GetLevelPath(m_location.directory, m_location.name);
    }

    std::filesystem::path LevelDocument::GetAutosavePath(const LevelLocation& location)
    {
        const std::u8string name(location.name.begin(), location.name.end()); // UTF-8 and not the code page of Windows

        return location.autosaveDirectory / (name + u8".json");
    }

    void LevelDocument::CompareContents()
    {
        m_isChanged = m_current != m_saved;
    }
}
