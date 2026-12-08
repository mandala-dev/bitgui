#pragma once
#include "hud_control.hpp"
#include <SDL3/SDL_keycode.h>
#include <optional>
#include <string>

namespace bitgui {
// A compact decimal keypad with identical physical-key and pointer actions.
class NumberPad {
  public:
    enum class Action { edit, accept, cancel };
    explicit NumberPad(float initial);
    void draw(Canvas &canvas, CalloutRow bounds) const;
    Action press(int x, int y, CalloutRow bounds);
    Action key(SDL_Keycode key);
    std::optional<float> number() const;
    const std::string &value() const { return text; }

  private:
    std::string text;
    bool replace = true;
    Action input(char c);
};
} // namespace bitgui
