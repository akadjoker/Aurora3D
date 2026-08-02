#include "SDLClipboardProvider.h"
#include <SDL2/SDL.h>

namespace Aurora
{
namespace Platform
{

std::string SDLClipboardProvider::getText()
{
    if (!SDL_HasClipboardText())
        return "";

    char* text = SDL_GetClipboardText();
    std::string result = text ? text : "";
    SDL_free(text);
    return result;
}

void SDLClipboardProvider::setText(const std::string& text)
{
    SDL_SetClipboardText(text.c_str());
}

} // namespace Platform
} // namespace Aurora
