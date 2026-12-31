#pragma once

namespace SmallCaliber::UI
{
    // What the developer sees of the search for ways. Chosen anew after every start of the game.
    struct DrivingViewSettings
    {
        bool isMapVisible = false;
        bool isWayVisible = false; // From the player to the mouse
    };
}
