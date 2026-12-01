#pragma once
#include <SDL3/SDL.h>
#include <string>

namespace bitgui {
// Caret is a UTF-8 byte offset on a code point boundary.
inline bool editTextKey(std::string& text, size_t& caret, SDL_Keycode key) {
    auto next = caret;
    if (key == SDLK_LEFT || key == SDLK_BACKSPACE) {
        const char* pos = text.data() + caret;
        SDL_StepBackUTF8(text.data(), &pos);
        next = static_cast<size_t>(pos - text.data());
    } else if (key == SDLK_RIGHT || key == SDLK_DELETE) {
        const char* pos = text.data() + caret;
        size_t remaining = text.size() - caret;
        if (remaining) SDL_StepUTF8(&pos, &remaining);
        next = static_cast<size_t>(pos - text.data());
    } else if (key == SDLK_HOME) {
        next = 0;
    } else if (key == SDLK_END) {
        next = text.size();
    } else return false;
    if (key == SDLK_BACKSPACE) text.erase(next, caret - next);
    if (key == SDLK_DELETE) text.erase(caret, next - caret);
    else caret = next;
    return true;
}
} // namespace bitgui
