#pragma once

#include "Audio/Sound.h"
#include "Audio/SoundMix.h"

#include <glm/vec2.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>

namespace SmallCaliber::Audio
{
    enum class SoundOutput
    {
        Speakers,
        None, // Nobody hears it, for pictures and tests. Render() gives the samples instead
    };

    // From 0 to 1. They are multiplied with the volume of every sound.
    struct Volumes
    {
        float master = 1.0f;
        std::array<float, SoundCategoryNames.size()> categories{1.0f, 1.0f, 1.0f, 1.0f}; // In the order of SoundCategory

        [[nodiscard]] bool operator==(const Volumes&) const = default;
    };

    // Plays the sounds of the game. The library miniaudio is hidden behind it, mixes them in a thread of its own and follows
    // the player to other speakers.
    class SoundSystem
    {
    public:
        // Loads all sounds of a folder. Without speakers the game is silent and everything here does nothing. What is missing
        // is silent, too, and the log tells about it.
        [[nodiscard]] static SoundSystem Create(const std::filesystem::path& directory, SoundOutput output);

        SoundSystem(SoundSystem&& other) noexcept;
        SoundSystem& operator=(SoundSystem&& other) noexcept;
        ~SoundSystem();

        void SetVolumes(const Volumes& volumes);
        void SetMix(const SoundMix& mix);

        // Where the player hears from, X and Z. Call it once per frame with the time since the last one in seconds: sounds
        // that play move along, and those that are over are forgotten.
        void Update(glm::vec2 listener, float seconds);

        void Play(const SoundEvent& event);

        // All loops that go on now, once per frame before Update(). One that is new swells, one that is missing fades away,
        // and the others change softly.
        void SetLoops(std::span<const SoundLoop> loops);

        // Whether anything of this sound can be heard now.
        [[nodiscard]] bool IsPlaying(Sound sound) const;

        [[nodiscard]] std::size_t GetPlayingCount() const noexcept;

        static constexpr std::size_t RenderedChannels = 2;
        static constexpr std::size_t RenderedSampleRate = 48000;

        // Only with SoundOutput::None: the next samples, left and right by turns.
        void Render(std::span<float> samples);

    private:
        struct State;

        explicit SoundSystem(std::unique_ptr<State> state) noexcept;

        std::unique_ptr<State> m_state; // Empty if nothing can be heard
    };
}
