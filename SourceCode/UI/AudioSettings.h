#pragma once

namespace SmallCaliber::UI
{
    // How loud the player wants the game, in percent. The last four are parts of the first one. How loud the single sounds
    // are compared to each other is not chosen by the player, see Audio::SoundMix.
    struct AudioSettings
    {
        int master = 100;
        int effects = 100;
        int ambient = 100;
        int UI = 100;
        int music = 100;

        bool operator==(const AudioSettings&) const = default;
    };
}
