#pragma once

#include <string>

namespace SmallCaliber::Platform
{
    // Shows a message box and waits until it is closed. Works without SDLLibrary, so also for an error at the start.
    void ShowErrorDialog(const std::string& message);
}
