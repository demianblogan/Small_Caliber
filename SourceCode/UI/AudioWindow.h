#pragma once

#include "Audio/Sound.h"
#include "Audio/SoundMix.h"
#include "Audio/SoundSystem.h"
#include "UI/AudioSettings.h"

#include <array>
#include <optional>
#include <string>

namespace SmallCaliber::UI
{
    // A window of the developer console: above the volumes that the player can choose, below a mixer with every sound of the
    // game. A change is heard at once. Save keeps the mixer, Reset goes back to what was saved last; the volumes of the
    // player are saved by themselves.
    class AudioWindow
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(AudioSettings& settings, Audio::SoundMix& mix, Audio::SoundMixFile& file, Audio::SoundSystem& system);

        // The mix without the sounds that are muted here, or only with those that are solo.
        [[nodiscard]] Audio::SoundMix CreateHeardMix(const Audio::SoundMix& mix) const;

        // A sound without an end that was started here.
        [[nodiscard]] std::optional<Audio::SoundLoop> GetPreviewLoop() const;

    private:
        void DrawCategory(Audio::SoundCategory category, Audio::SoundMix& mix, Audio::SoundSystem& system);
        void DrawSound(Audio::Sound sound, Audio::SoundMix& mix, Audio::SoundSystem& system);
        [[nodiscard]] bool IsSearched(Audio::Sound sound) const;

        bool m_isVisible = false;
        std::array<char, 32> m_search{};
        std::array<bool, Audio::Sounds.size()> m_isMuted{};
        std::array<bool, Audio::Sounds.size()> m_isSolo{};
        std::optional<Audio::Sound> m_previewLoop;
        std::string m_saveError; // Empty if the last saving went well
    };
}
