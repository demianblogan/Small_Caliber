#include "Audio/Hearing.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <functional>
#include <tuple>
#include <utility>

namespace SmallCaliber::Audio
{
    namespace
    {
        // Nobody hears anything quieter in a battle.
        constexpr float QuietestVolume = 0.01f;

        bool IsLessImportant(const Voice& first, const Voice& second)
        {
            return std::tuple(Describe(first.sound).importance, first.volume) <
                   std::tuple(Describe(second.sound).importance, second.volume);
        }
    }

    float CalculateDistanceVolume(float distance, float reach)
    {
        const float nearness = std::clamp(1.0f - distance / reach, 0.0f, 1.0f);

        return nearness * nearness; // Falls fast at first, as in nature, but ends at 0
    }

    float CalculateNearness(Sound sound, const std::optional<glm::vec3>& place, glm::vec2 listener)
    {
        if (!place.has_value())
            return 1.0f;

        const float reach = Describe(sound).reach;
        assert(reach > 0.0f);

        return CalculateDistanceVolume(glm::distance(glm::vec2(place->x, place->z), listener), reach);
    }

    std::vector<std::size_t> ChooseLoops(std::span<const SoundLoop> loops, glm::vec2 listener)
    {
        std::vector<std::pair<float, std::size_t>> candidates;
        for (std::size_t index = 0; index < loops.size(); ++index)
        {
            const SoundLoop& loop = loops[index];
            const float volume = loop.volume * CalculateNearness(loop.sound, loop.place, listener);
            if (volume >= QuietestVolume)
                candidates.emplace_back(volume, index);
        }
        std::ranges::stable_sort(candidates, std::greater(), &std::pair<float, std::size_t>::first);

        std::array<std::size_t, Sounds.size()> counts{};
        std::vector<std::size_t> chosen;
        for (const auto& [volume, index] : candidates)
            if (counts[static_cast<std::size_t>(loops[index].sound)]++ < Describe(loops[index].sound).maxCount)
                chosen.push_back(index);

        return chosen;
    }

    VoiceChoice ChooseVoice(std::span<const Voice> playing, const Voice& wanted, std::size_t maxCount)
    {
        if (wanted.volume < QuietestVolume)
            return {};

        const auto isSame = [&wanted](const Voice& voice) { return voice.sound == wanted.sound; };
        const bool areSameFull =
            static_cast<std::size_t>(std::ranges::count_if(playing, isSame)) >= Describe(wanted.sound).maxCount;
        if (!areSameFull && playing.size() < maxCount)
            return {.isPlayed = true};

        // Of two equal ones the older one, which is nearly over.
        std::optional<std::size_t> weakest;
        for (std::size_t index = 0; index < playing.size(); ++index)
            if ((!areSameFull || isSame(playing[index])) &&
                (!weakest.has_value() || IsLessImportant(playing[index], playing[*weakest])))
                weakest = index;

        if (!weakest.has_value() || IsLessImportant(wanted, playing[*weakest]))
            return {};

        return {.isPlayed = true, .stoppedVoice = weakest};
    }
}
