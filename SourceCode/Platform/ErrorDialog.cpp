#include "Platform/ErrorDialog.h"

#include <SDL3/SDL.h>

namespace SmallCaliber::Platform
{
    void ShowErrorDialog(const std::string& message)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Small Caliber", message.c_str(), nullptr);
    }
}
