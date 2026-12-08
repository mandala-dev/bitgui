#include "bitgui/number_pad.hpp"
#include "bitgui/numeric_hud_menu.hpp"
#include <cmath>
#include <locale>
#include <sstream>

namespace bitgui {
namespace {
constexpr char keys[] = "789<456-123.0X= ";
CalloutRow cell(CalloutRow b, int i) {
    int col = i % 4, row = 3 - i / 4;
    int x = b.x + b.width * col / 4, y = b.y + b.height * row / 4;
    return {x, y, b.x + b.width * (col + 1) / 4 - x, b.y + b.height * (row + 1) / 4 - y};
}
} // namespace
NumberPad::NumberPad(float initial) : text(formatHudNumber(initial)) {}
void NumberPad::draw(Canvas &c, CalloutRow b) const {
    for (int i = 0; i < 15; ++i) {
        char k = keys[i];
        HudControl(cell(b, i))
            .button(c, k == '='   ? "OK"
                       : k == 'X' ? "Cancel"
                       : k == '<' ? "Back"
                                  : std::string(1, k));
    }
}
NumberPad::Action NumberPad::input(char c) {
    if (c == '=')
        return Action::accept;
    if (c == 'X')
        return Action::cancel;
    if (c == '<') {
        if (replace)
            text.clear();
        else if (!text.empty())
            text.pop_back();
    } else if (c != ' ') {
        if (replace)
            text.clear();
        if (text.size() < 20)
            text += c;
    }
    replace = false;
    return Action::edit;
}
NumberPad::Action NumberPad::press(int x, int y, CalloutRow bounds) {
    for (int i = 0; i < 15; ++i)
        if (cell(bounds, i).contains(x, y))
            return input(keys[i]);
    return Action::edit;
}
NumberPad::Action NumberPad::key(SDL_Keycode k) {
    if (k >= SDLK_0 && k <= SDLK_9)
        return input(char(k));
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9)
        return input(char('1' + k - SDLK_KP_1));
    switch (k) {
    case SDLK_KP_0:
        return input('0');
    case SDLK_PERIOD:
    case SDLK_KP_DECIMAL:
    case SDLK_KP_PERIOD:
        return input('.');
    case SDLK_MINUS:
    case SDLK_KP_MINUS:
        return input('-');
    case SDLK_BACKSPACE:
        return input('<');
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return Action::accept;
    case SDLK_ESCAPE:
        return Action::cancel;
    default:
        return Action::edit;
    }
}
std::optional<float> NumberPad::number() const {
    std::istringstream in(text);
    in.imbue(std::locale::classic());
    float v;
    if (in >> v && (in >> std::ws).eof() && std::isfinite(v))
        return v;
    return {};
}
} // namespace bitgui
