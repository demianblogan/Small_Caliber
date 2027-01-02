#pragma once

#include "Audio/Sound.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Audio
{
    // How loud a sound still is at a distance: 1 at its place, 0 at the end of its reach. Both in meters.
    [[nodiscard]] float CalculateDistanceVolume(float distance, float reach);

    // How much of a sound arrives at the listener, from 0 to 1. Heights do not matter. All of it without a place.
    [[nodiscard]] float CalculateNearness(Sound sound, const std::optional<glm::vec3>& place, glm::vec2 listener);

    // Which loops are heard: of every sound the loudest ones, as many as its description allows. Returns their places in the
    // list. What is too quiet to be heard is left out.
    [[nodiscard]] std::vector<std::size_t> ChooseLoops(std::span<const SoundLoop> loops, glm::vec2 listener);

    // A sound that is playing or wants to.
    struct Voice
    {
        Sound sound = Sound::Shot;
        float volume = 0.0f;
    };

    struct VoiceChoice
    {
        bool isPlayed = false;
        std::optional<std::size_t> stoppedVoice; // Makes room for the new one
    };

    // The processor and the ear can take only so many sounds at once. Decides whether another one is played, and which one
    // ends for it. The playing ones are ordered from the oldest to the newest.
    [[nodiscard]] VoiceChoice ChooseVoice(std::span<const Voice> playing, const Voice& wanted, std::size_t maxCount);
}
