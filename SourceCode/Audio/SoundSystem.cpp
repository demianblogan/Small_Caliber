#include "Audio/SoundSystem.h"

#include "Audio/Hearing.h"
#include "Core/Files/Path.h"
#include "Core/Logging/Log.h"
#include "Core/Math/RandomGenerator.h"

#include <miniaudio.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace SmallCaliber::Audio
{
    using namespace Core;

    namespace
    {
        constexpr std::size_t MaxVoiceCount = 32;

        // The listener is above the tank, in meters. So a sound that passes close by moves softly from one side to the other
        // and does not jump.
        constexpr float ListenerHeight = 8.0f;

        // Ends a sound without a click.
        constexpr ma_uint64 FadeMilliseconds = 15;

        // The same sound is never played twice in exactly the same way.
        constexpr float PitchSpread = 0.06f;
        constexpr float VolumeSpread = 0.1f;

        struct SoundDeleter
        {
            void operator()(ma_sound* sound) const
            {
                ma_sound_uninit(sound);
                delete sound;
            }
        };

        // The library keeps pointers to its sounds, so they must not move.
        using SoundPointer = std::unique_ptr<ma_sound, SoundDeleter>;

        struct PlayingSound
        {
            SoundPointer sound;
            SoundEvent event;
            float spread = 1.0f; // Of the volume
            bool isEnding = false;
        };

        struct PlayingLoop
        {
            SoundPointer sound;
            SoundLoop loop; // As it was asked for last
            bool isWanted = true;

            // What is heard now follows the wanted numbers.
            float volume = 0.0f;
            float pitch = 1.0f;
        };

        // The library finds the side from which the sound comes. How loud it is there, CalculateNearness() says, so the
        // distance must change nothing here: that is a rolloff of 0. Without a model the library would not look for the side
        // either.
        void PutAt(ma_sound* sound, const std::optional<glm::vec3>& place)
        {
            ma_sound_set_spatialization_enabled(sound, place.has_value() ? MA_TRUE : MA_FALSE);
            ma_sound_set_attenuation_model(sound, ma_attenuation_model_inverse);
            ma_sound_set_rolloff(sound, 0.0f);
            ma_sound_set_doppler_factor(sound, 0.0f);
            if (place.has_value())
                ma_sound_set_position(sound, place->x, place->y, place->z);
        }
    }

    // Destroyed from the last to the first: the sounds, their groups and then the engine.
    struct SoundSystem::State
    {
        struct EngineDeleter
        {
            void operator()(ma_engine* engine) const
            {
                ma_engine_uninit(engine);
                delete engine;
            }
        };

        std::unique_ptr<ma_engine, EngineDeleter> engine;
        std::array<SoundPointer, SoundCategoryNames.size()> groups; // A group is a sound for the library
        std::array<std::vector<SoundPointer>, Sounds.size()> variations;
        std::array<std::size_t, Sounds.size()> lastVariations{};

        // The music of a level is long, so it is read from the disk while it plays. Everything else is in the memory.
        std::array<std::filesystem::path, Sounds.size()> musicFiles;

        std::vector<PlayingSound> playing; // From the oldest to the newest
        std::vector<PlayingLoop> loops;
        SoundMix mix = CreateDefaultMix();
        glm::vec2 listener{0.0f};
        RandomGenerator random;

        [[nodiscard]] bool LoadVariations(Sound sound, const std::filesystem::path& directory);
        [[nodiscard]] std::size_t ChooseVariation(Sound sound);

        // One more copy of a variation that shares its samples. Empty if there is none or it fails.
        [[nodiscard]] SoundPointer CreateCopy(Sound sound);

        [[nodiscard]] float CalculateVolume(const SoundEvent& event) const;

        void StartLoop(const SoundLoop& loop);
    };

    bool SoundSystem::State::LoadVariations(Sound sound, const std::filesystem::path& directory)
    {
        const auto index = static_cast<std::size_t>(sound);
        if (Describe(sound).category == SoundCategory::Music && Describe(sound).isLoop)
        {
            musicFiles[index] = directory / std::format("{}1.wav", Describe(sound).name);
            return std::filesystem::exists(musicFiles[index]);
        }

        for (int number = 1;; ++number)
        {
            const std::filesystem::path path = directory / std::format("{}{}.wav", Describe(sound).name, number);
            if (!std::filesystem::exists(path))
                return number > 1;

            auto loaded = std::make_unique<ma_sound>();
            const ma_result result =
                ma_sound_init_from_file_w(engine.get(), path.c_str(), MA_SOUND_FLAG_DECODE, nullptr, nullptr, loaded.get());
            if (result != MA_SUCCESS)
            {
                Log::Write(LogCategory::Audio, LogLevel::Warning, "The sound {} cannot be read: {}", ConvertToUTF8(path),
                           ma_result_description(result));
                return number > 1;
            }
            variations[index].emplace_back(loaded.release());
        }
    }

    std::size_t SoundSystem::State::ChooseVariation(Sound sound)
    {
        const auto index = static_cast<std::size_t>(sound);
        const std::size_t count = variations[index].size();
        if (count == 1)
            return 0;

        // Any one but the last.
        const auto step = static_cast<std::size_t>(random.Generate(1.0f, static_cast<float>(count)));
        lastVariations[index] = (lastVariations[index] + std::min(step, count - 1)) % count;

        return lastVariations[index];
    }

    SoundPointer SoundSystem::State::CreateCopy(Sound sound)
    {
        const auto index = static_cast<std::size_t>(sound);
        ma_sound_group* group = groups[static_cast<std::size_t>(Describe(sound).category)].get();
        auto copy = std::make_unique<ma_sound>();
        if (!musicFiles[index].empty())
        {
            if (ma_sound_init_from_file_w(engine.get(), musicFiles[index].c_str(), MA_SOUND_FLAG_STREAM, group, nullptr,
                                          copy.get()) != MA_SUCCESS)
                return nullptr;

            return SoundPointer(copy.release());
        }

        if (variations[index].empty())
            return nullptr;

        if (ma_sound_init_copy(engine.get(), variations[index][ChooseVariation(sound)].get(), 0, group, copy.get()) !=
            MA_SUCCESS)
            return nullptr;

        return SoundPointer(copy.release());
    }

    float SoundSystem::State::CalculateVolume(const SoundEvent& event) const
    {
        return mix.volumes[static_cast<std::size_t>(event.sound)] * event.volume *
               CalculateNearness(event.sound, event.place, listener);
    }

    void SoundSystem::State::StartLoop(const SoundLoop& loop)
    {
        PlayingLoop playingLoop{.sound = CreateCopy(loop.sound), .loop = loop, .pitch = loop.pitch};
        ma_sound* sound = playingLoop.sound.get();
        if (sound == nullptr)
            return;

        // Somewhere in the middle, or two equal tanks would sound like one. But music has a beginning.
        ma_uint64 length = 0;
        if (Describe(loop.sound).category != SoundCategory::Music &&
            ma_sound_get_length_in_pcm_frames(sound, &length) == MA_SUCCESS)
            ma_sound_seek_to_pcm_frame(sound,
                                       static_cast<ma_uint64>(static_cast<float>(length) * random.Generate(0.0f, 0.9f)));
        ma_sound_set_looping(sound, Describe(loop.sound).isLoop ? MA_TRUE : MA_FALSE);
        ma_sound_set_volume(sound, 0.0f);
        ma_sound_set_pitch(sound, loop.pitch);
        PutAt(sound, loop.place);
        if (ma_sound_start(sound) == MA_SUCCESS)
            loops.push_back(std::move(playingLoop));
    }

    SoundSystem SoundSystem::Create(const std::filesystem::path& directory, SoundOutput output)
    {
        ma_engine_config config = ma_engine_config_init();
        if (output == SoundOutput::None)
        {
            config.noDevice = MA_TRUE;
            config.channels = static_cast<ma_uint32>(RenderedChannels);
            config.sampleRate = static_cast<ma_uint32>(RenderedSampleRate);
        }

        auto engine = std::make_unique<ma_engine>();
        if (const ma_result result = ma_engine_init(&config, engine.get()); result != MA_SUCCESS)
        {
            Log::Write(LogCategory::Audio, LogLevel::Warning, "The game is silent: {}", ma_result_description(result));
            return SoundSystem(nullptr);
        }

        auto state = std::make_unique<State>();
        state->engine.reset(engine.release());
        ma_engine_listener_set_position(state->engine.get(), 0, 0.0f, ListenerHeight, 0.0f);

        for (SoundPointer& group : state->groups)
        {
            auto created = std::make_unique<ma_sound_group>();
            if (const ma_result result =
                    ma_sound_group_init(state->engine.get(), MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, created.get());
                result != MA_SUCCESS)
            {
                Log::Write(LogCategory::Audio, LogLevel::Warning, "The game is silent: {}", ma_result_description(result));
                return SoundSystem(nullptr);
            }
            group.reset(created.release());
        }

        for (std::size_t index = 0; index < Sounds.size(); ++index)
            if (!state->LoadVariations(static_cast<Sound>(index), directory))
                Log::Write(LogCategory::Audio, LogLevel::Warning, "There is no sound {}", Sounds[index].name);

        Log::Write(LogCategory::Audio, LogLevel::Info, "The sounds play with {} channels at {} Hz",
                   ma_engine_get_channels(state->engine.get()), ma_engine_get_sample_rate(state->engine.get()));

        return SoundSystem(std::move(state));
    }

    SoundSystem::SoundSystem(std::unique_ptr<State> state) noexcept
        : m_state(std::move(state))
    {}

    SoundSystem::SoundSystem(SoundSystem&& other) noexcept = default;
    SoundSystem& SoundSystem::operator=(SoundSystem&& other) noexcept = default;
    SoundSystem::~SoundSystem() = default;

    void SoundSystem::SetVolumes(const Volumes& volumes)
    {
        if (m_state == nullptr)
            return;

        ma_engine_set_volume(m_state->engine.get(), volumes.master);
        for (std::size_t index = 0; index < volumes.categories.size(); ++index)
            ma_sound_group_set_volume(m_state->groups[index].get(), volumes.categories[index]);
    }

    void SoundSystem::SetMix(const SoundMix& mix)
    {
        if (m_state != nullptr)
            m_state->mix = mix;
    }

    void SoundSystem::SetLoops(std::span<const SoundLoop> loops)
    {
        if (m_state == nullptr)
            return;

        for (PlayingLoop& playing : m_state->loops)
            playing.isWanted = false;
        for (const std::size_t index : ChooseLoops(loops, m_state->listener))
        {
            const SoundLoop& loop = loops[index];
            const auto found =
                std::ranges::find_if(m_state->loops, [&loop](const PlayingLoop& playing)
                                     { return playing.loop.sound == loop.sound && playing.loop.source == loop.source; });
            if (found == m_state->loops.end())
            {
                m_state->StartLoop(loop);
                continue;
            }
            found->loop = loop;
            found->isWanted = true;
        }
    }

    bool SoundSystem::IsPlaying(Sound sound) const
    {
        return m_state != nullptr &&
               (std::ranges::any_of(m_state->playing, [sound](const PlayingSound& playing)
                                    { return playing.event.sound == sound && !playing.isEnding; }) ||
                std::ranges::any_of(
                    m_state->loops, [sound](const PlayingLoop& playing)
                    { return playing.loop.sound == sound && playing.isWanted && !ma_sound_at_end(playing.sound.get()); }));
    }

    void SoundSystem::Update(glm::vec2 listener, float seconds)
    {
        if (m_state == nullptr)
            return;

        m_state->listener = listener;
        ma_engine_listener_set_position(m_state->engine.get(), 0, listener.x, ListenerHeight, listener.y);
        std::erase_if(m_state->playing, [](const PlayingSound& playing)
                      { return ma_sound_at_end(playing.sound.get()) || !ma_sound_is_playing(playing.sound.get()); });
        for (const PlayingSound& playing : m_state->playing)
            ma_sound_set_volume(playing.sound.get(), m_state->CalculateVolume(playing.event) * playing.spread);

        constexpr float FollowTime = 0.08f; // In seconds
        constexpr float Silence = 0.001f;
        constexpr float MusicEndTime = 0.5f;
        for (PlayingLoop& playing : m_state->loops)
        {
            const SoundLoop& loop = playing.loop;
            const bool isMusicEnding = !playing.isWanted && Describe(loop.sound).category == SoundCategory::Music;
            const float share = 1.0f - std::exp(-seconds / (isMusicEnding ? MusicEndTime : FollowTime));
            const float wantedVolume =
                playing.isWanted ? m_state->CalculateVolume({.sound = loop.sound, .place = loop.place, .volume = loop.volume})
                                 : 0.0f;
            playing.volume += (wantedVolume - playing.volume) * share;
            playing.pitch += (loop.pitch - playing.pitch) * share;
            ma_sound_set_volume(playing.sound.get(), playing.volume);
            ma_sound_set_pitch(playing.sound.get(), playing.pitch);
            if (loop.place.has_value())
                ma_sound_set_position(playing.sound.get(), loop.place->x, loop.place->y, loop.place->z);
        }
        std::erase_if(m_state->loops,
                      [](const PlayingLoop& playing) { return !playing.isWanted && playing.volume < Silence; });
    }

    void SoundSystem::Play(const SoundEvent& event)
    {
        if (m_state == nullptr || m_state->variations[static_cast<std::size_t>(event.sound)].empty())
            return;

        std::vector<Voice> voices;
        std::vector<PlayingSound*> playingSounds; // In the same order
        for (PlayingSound& playing : m_state->playing)
            if (!playing.isEnding)
            {
                voices.push_back({.sound = playing.event.sound, .volume = m_state->CalculateVolume(playing.event)});
                playingSounds.push_back(&playing);
            }

        const float volume = m_state->CalculateVolume(event);
        const VoiceChoice choice = ChooseVoice(voices, {.sound = event.sound, .volume = volume}, MaxVoiceCount);
        if (!choice.isPlayed)
            return;
        if (choice.stoppedVoice.has_value())
        {
            PlayingSound& stopped = *playingSounds[*choice.stoppedVoice];
            ma_sound_stop_with_fade_in_milliseconds(stopped.sound.get(), FadeMilliseconds);
            stopped.isEnding = true;
        }

        SoundPointer copy = m_state->CreateCopy(event.sound);
        if (copy == nullptr)
            return;

        // The interface always answers in the same way.
        const float spread = Describe(event.sound).category == SoundCategory::UI ? 0.0f : 1.0f;
        PlayingSound playing{
            .sound = std::move(copy), .event = event, .spread = 1.0f - m_state->random.Generate(0.0f, VolumeSpread) * spread};
        ma_sound* sound = playing.sound.get();
        ma_sound_set_volume(sound, volume * playing.spread);
        ma_sound_set_pitch(sound, event.pitch * (1.0f + m_state->random.Generate(-PitchSpread, PitchSpread) * spread));
        PutAt(sound, event.place);

        if (ma_sound_start(sound) == MA_SUCCESS)
            m_state->playing.push_back(std::move(playing));
    }

    std::size_t SoundSystem::GetPlayingCount() const noexcept
    {
        return m_state != nullptr ? m_state->playing.size() : 0;
    }

    void SoundSystem::Render(std::span<float> samples)
    {
        std::ranges::fill(samples, 0.0f);
        if (m_state == nullptr)
            return;

        assert(ma_engine_get_device(m_state->engine.get()) == nullptr);
        ma_engine_read_pcm_frames(m_state->engine.get(), samples.data(), samples.size() / RenderedChannels, nullptr);
    }
}
