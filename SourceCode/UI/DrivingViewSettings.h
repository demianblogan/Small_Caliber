#pragma once

namespace SmallCaliber::UI
{
    // What the developer sees of the enemies and of the search for ways, and whether the mouse gives orders. Chosen anew after
    // every start of the game.
    struct DrivingViewSettings
    {
        bool isMapVisible = false;
        bool isWayVisible = false;     // From the player to the mouse
        bool areSensesVisible = false; // How far the enemies see and hear
        bool isSending = false; // A click with the right button on an enemy chooses it, one on the ground sends it there
    };
}
