#pragma once

#include "Gameplay/Level.h"

namespace SmallCaliber::Gameplay
{
    // --battle: a level in which many Scouts stand around the start of the player and attack at once. It shows how fast the
    // game is in a large battle, and is no part of the game.
    //
    // Everything that would be in their way is removed there, but the landscape and the things farther away stay.
    [[nodiscard]] Level CreateBattle(Level level);
}
