#include "Audio/SoundMix.h"

#include "Core/Files/TextFile.h"
#include "Core/Logging/Log.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <utility>

namespace SmallCaliber::Audio
{
    using namespace Core;

    // Writes the keys in our order and not by the alphabet.
    using JSON = nlohmann::ordered_json;

    SoundMix CreateDefaultMix()
    {
        SoundMix mix;
        for (std::size_t index = 0; index < Sounds.size(); ++index)
            mix.volumes[index] = Sounds[index].volume;

        return mix;
    }

    std::string ConvertToJSON(const SoundMix& mix)
    {
        JSON root = JSON::object();
        for (std::size_t index = 0; index < Sounds.size(); ++index)
            root[std::string(Sounds[index].name)] = std::lround(mix.volumes[index] * 100.0f);

        constexpr int Indent = 4;

        return root.dump(Indent) + '\n';
    }

    std::expected<SoundMix, std::string> ParseSoundMix(std::string_view JSONText)
    {
        // Without exceptions: a text that is not JSON gives a "discarded" value.
        const JSON root = JSON::parse(JSONText, nullptr, false);
        if (!root.is_object())
            return std::unexpected("The volumes of the sounds are not valid JSON");

        SoundMix mix = CreateDefaultMix();
        for (std::size_t index = 0; index < Sounds.size(); ++index)
        {
            const auto found = root.find(Sounds[index].name);
            const double percent = found != root.end() && found->is_number() ? found->get<double>() : -1.0;
            if (percent >= 0.0 && percent <= 100.0)
                mix.volumes[index] = static_cast<float>(percent / 100.0);
            else
                Log::Write(LogCategory::Audio, LogLevel::Warning,
                           "The sound \"{}\" has no good volume in the file, the default is used", Sounds[index].name);
        }

        return mix;
    }

    SoundMixFile::SoundMixFile(std::filesystem::path gamePath, std::filesystem::path projectPath)
        : m_gamePath(std::move(gamePath))
        , m_projectPath(std::move(projectPath))
        , m_saved(CreateDefaultMix())
    {}

    SoundMix SoundMixFile::Load()
    {
        const std::expected<SoundMix, std::string> mix = ReadTextFile(m_gamePath).and_then(ParseSoundMix);
        if (!mix.has_value())
            Log::Write(LogCategory::Audio, LogLevel::Warning, "The default volumes are used: {}", mix.error());

        m_saved = mix.value_or(CreateDefaultMix());

        return m_saved;
    }

    std::expected<void, std::string> SoundMixFile::Save(const SoundMix& mix)
    {
        const std::string text = ConvertToJSON(mix);
        if (const auto written = WriteTextFile(m_gamePath, text); !written.has_value())
            return written;

        if (!m_projectPath.empty())
            if (const auto written = WriteTextFile(m_projectPath, text); !written.has_value())
                return written;

        m_saved = mix;

        return {};
    }

    const SoundMix& SoundMixFile::GetSaved() const noexcept
    {
        return m_saved;
    }
}
