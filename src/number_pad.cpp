#include "bitgui/number_pad.hpp"
#include "bitgui/numeric_hud_menu.hpp"
#include "bitgui/text_edit.hpp"
#include <algorithm>
#include <stdexcept>
#include <cmath>
#include <locale>
#include <sstream>

namespace bitgui {
namespace {
constexpr char keys[] = "789<456-123.0X= ";
constexpr int spareCell = 15;
CalloutRow cell(CalloutRow b, int i) {
    int col = i % 4, row = 3 - i / 4;
    int x = b.x + b.width * col / 4, y = b.y + b.height * row / 4;
    return {x, y, b.x + b.width * (col + 1) / 4 - x, b.y + b.height * (row + 1) / 4 - y};
}
} // namespace
NumberPad::NumberPad(float initial) : text(formatHudNumber(initial)), caret(text.size()) {}
void NumberPad::draw(Canvas &c, CalloutRow b) const {
    for (int i = 0; i < spareCell; ++i) {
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
    if (replace) {
        text.clear();
        caret = 0;
        replace = false;
    }
    if (c == '<') editTextKey(text, caret, SDLK_BACKSPACE);
    else if (text.size() < 64) text.insert(caret++, 1, c);
    return Action::edit;
}
NumberPad::Action NumberPad::press(int x, int y, CalloutRow bounds) {
    for (int i = 0; i < spareCell; ++i)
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

NumberFields::NumberFields(std::string name, std::vector<Field> values, std::string extra)
    : title(std::move(name)), option(std::move(extra)), fields(std::move(values)) {
    if (fields.empty()) throw std::invalid_argument("Expected at least one numeric field");
}

void NumberFields::focus(size_t index) {
    fields.at(index).pad.selectAll();
    active = index;
}

void NumberFields::setRows(std::vector<std::string> labels) {
    if (!labels.empty() && fields.size() % labels.size() != 0)
        throw std::invalid_argument("Numeric rows must have the same number of fields");
    rowLabels = std::move(labels);
}

void NumberFields::draw(Canvas &canvas, int width, int height, std::string_view summary) {
    constexpr int preferredWidth = 368, preferredRow = 42, padRows = 4;
    const int count = int(fields.size());
    const int groups = std::max(1, int(rowLabels.size())), columns = count / groups;
    const int rows = padRows + 1 + groups + int(!summary.empty());
    const int row = std::min(preferredRow, height / rows);
    int labelWidth = 0;
    for (const auto& label : rowLabels)
        labelWidth = std::max(labelWidth, measureBdfLine(canvas.font(),label) + 20);
    const int w = std::min(width, preferredWidth + labelWidth), left = (width - w) / 2;
    labelWidth = std::min(labelWidth, w/3);
    const int fieldWidth = w - labelWidth;
    const int bottom = (height - rows * row) / 2;
    const int top = bottom + (rows - 1) * row;
    const int extra = option.empty() ? 0 : w / 2;
    canvas.rect(left, bottom, w, rows * row, {.055f,.085f,.11f,.95f});
    HudControl({left, top, w - extra, row}).button(canvas, title);
    optionRow = {left+w-extra, top, extra, row};
    if (extra) HudControl(optionRow).disclosure(canvas, option, {});
    for (int i = 0; i < count; ++i) {
        auto &field = fields[i];
        const int group = i / columns, column = i % columns;
        const int y = top - (group + 1) * row;
        if (column == 0 && labelWidth)
            HudControl({left,y,labelWidth,row}).button(canvas,rowLabels[group]);
        const int x = left + labelWidth + column * fieldWidth / columns;
        field.bounds = {x, y, left+labelWidth+(column+1)*fieldWidth/columns-x, row};
        const bool current = size_t(i) == active;
        auto value = field.pad.value();
        if (current && !field.pad.replace) value.insert(field.pad.caret, "|");
        else if (!field.compact.empty() && field.pad.number() == field.initial) value = field.compact;
        const auto text = field.label + "  " + value;
        HudControl(field.bounds).choice(canvas, text, current, current, true,
            count > 1 ? text + "  |  Tab or Shift+Tab to switch fields" : "Type to replace the value");
    }
    if (!summary.empty())
        HudControl({left,bottom+padRows*row,w,row}).button(canvas,summary);
    keypad = {left, bottom, w, padRows * row};
    fields[active].pad.draw(canvas, keypad);
    if (count > 1)
        HudControl(cell(keypad,spareCell)).choice(canvas,"Next",false,true,true,"Next field (Tab)");
}

NumberFields::Action NumberFields::press(int x, int y) {
    if (optionRow.contains(x,y)) return Action::option;
    if (fields.size() > 1 && cell(keypad,spareCell).contains(x,y)) return key(SDLK_TAB,0);
    for (size_t i = 0; i < fields.size(); ++i)
        if (fields[i].bounds.contains(x,y)) {
            focus(i);
            return Action::edit;
        }
    return fields[active].pad.press(x,y,keypad);
}

NumberFields::Action NumberFields::key(SDL_Keycode key, SDL_Keymod mod) {
    if (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) return Action::edit;
    auto &pad = fields[active].pad;
    if (key == SDLK_TAB) {
        const auto step = mod & SDL_KMOD_SHIFT ? fields.size() - 1 : 1;
        focus((active + step) % fields.size());
    } else if (key == SDLK_COMMA || key == SDLK_SPACE) {
        // A comma followed by whitespace is one separator in a typed tuple.
        if (active + 1 < fields.size() && !pad.replace) focus(active + 1);
    } else if (key == SDLK_E) return pad.input('e');
    else if (key == SDLK_PLUS || key == SDLK_KP_PLUS) return pad.input('+');
    else if (key != SDLK_BACKSPACE && editTextKey(pad.text, pad.caret, key)) pad.replace = false;
    else return pad.key(key);
    return Action::edit;
}
} // namespace bitgui
