#pragma once

#include "Audio/Sound.h"

#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

namespace SmallCaliber::Audio
{
    // How loud every sound of the game is compared to the others. It is found by listening, so it is in a file of the project
    // and not in the code. What the player chooses for all sounds of a category is something else, see Volumes.
    struct SoundMix
    {
        std::array<float, Sounds.size()> volumes{}; // From 0 to 1, in the order of Sound

        [[nodiscard]] bool operator==(const SoundMix&) const = default;
    };

    // The volumes from the descriptions.
    [[nodiscard]] SoundMix CreateDefaultMix();

    // The mix as JSON and back, in percent. A volume that is missing or makes no sense becomes the default one and is reported
    // in the log, the others are kept. Returns a message if the text is not JSON at all.
    [[nodiscard]] std::string ConvertToJSON(const SoundMix& mix);
    [[nodiscard]] std::expected<SoundMix, std::string> ParseSoundMix(std::string_view JSONText);

    // The mix on the disk. The game reads the copy that the build puts next to it. A change is saved to that copy and also to
    // the project, from where it gets into Git and into the next build.
    class SoundMixFile
    {
    public:
        // The path in the project is empty if the game does not run from there.
        SoundMixFile(std::filesystem::path gamePath, std::filesystem::path projectPath);

        // Without a usable file these are the default volumes, and the log tells why.
        [[nodiscard]] SoundMix Load();

        // Returns a message if a file cannot be written.
        [[nodiscard]] std::expected<void, std::string> Save(const SoundMix& mix);

        // What was loaded or saved last.
        [[nodiscard]] const SoundMix& GetSaved() const noexcept;

    private:
        std::filesystem::path m_gamePath;
        std::filesystem::path m_projectPath;
        SoundMix m_saved;
    };
}
