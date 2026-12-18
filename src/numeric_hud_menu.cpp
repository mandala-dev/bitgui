#include "bitgui/numeric_hud_menu.hpp"
#include <bitgui/overlay_text.hpp>

#include <SDL3/SDL.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <utility>

namespace bitgui {

std::string formatHudNumber(float value) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
    return std::string(buffer, result.ptr);
}

NumericHudMenu::NumericHudMenu(std::string_view title, std::vector<Row> rows, std::string_view hint)
    : title(title), hint(hint), rows(std::move(rows)) {
    while (active + 1 < this->rows.size() && !this->rows[active].selectable) ++active;
}

void NumericHudMenu::highlight(std::string_view name) {
    for (size_t i=0; i<rows.size(); ++i) if (rows[i].label==name) active=i;
}

namespace {
struct MenuLayout {
    int line, width, height, left, top, first, count;
    MenuLayout(const bitgui::BdfFont& font, int w, int h, int rows, int selected, int& scroll, CalloutRow anchor, int inset) {
        line = font.ascent + font.descent + 6;
        width = std::min(420,w-24);
        const int bottom = anchor.width > 0 ? std::clamp(inset,0,std::max(0,h-3*line-16)) : 0;
        count = std::clamp((h-bottom-16)/line-2,0,rows);
        height = (count+2)*line+16;
        first = std::clamp(std::clamp(scroll, selected-std::max(0,count-1), selected),0,rows-count);
        scroll = first;
        left = (w-width)/2;
        top = (h-height)/2+height-8;
        if (anchor.width > 0 && width > 0 && height <= h) {
            auto box = placePopup({0,bottom,w,h-bottom},anchor,width,height);
            left = box.x;
            top = box.y + height - 8;
        }
    }
};
}

CalloutRow NumericHudMenu::selectedBounds() const {
    auto row = firstRow;
    row.y -= (int(active)-firstVisible)*row.height;
    return row;
}

bool NumericHudMenu::pick(int x, int y, const bitgui::BdfFont& font, int width, int height) {
    const MenuLayout layout(font,width,height,static_cast<int>(rows.size()),static_cast<int>(active),firstVisible,anchor,bottomInset);
    firstRow = {layout.left,layout.top-2*layout.line,layout.width,layout.line};
    const int offset=layout.top-layout.line-1-y;
    if (layout.width<100 || x<layout.left || x>=layout.left+layout.width ||
        offset<0 || offset>=layout.count*layout.line) return false;
    if (!rows[layout.first+offset/layout.line].selectable) return false;
    if (!commit()) return false;
    active=layout.first+offset/layout.line;
    return true;
}

bool NumericHudMenu::commit() {
    if (!draft) return true;
    float value;
    std::istringstream input(*draft);
    input.imbue(std::locale::classic());
    invalid = !(input >> std::noskipws >> value) || !input.eof() || !std::isfinite(value) || value <= 0;
    if (invalid) return false;
    *rows[active].value = value;
    draft.reset();
    return true;
}

void NumericHudMenu::key(SDL_Keycode key, SDL_Keymod modifiers) {
    if (rows.empty() || (modifiers & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI))) return;
    if (key == SDLK_UP || key == SDLK_DOWN) {
        if (commit()) {
            const auto start = active;
            do { active = (active + (key == SDLK_DOWN ? 1 : rows.size() - 1)) % rows.size(); }
            while (!rows[active].selectable && active != start);
        }
    } else if (choosing()) return;
    else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        commit();
    } else if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
        if (!draft) draft = formatHudNumber(*rows[active].value);
        if (key == SDLK_DELETE) draft->clear();
        else if (!draft->empty()) draft->pop_back();
        invalid = false;
    } else {
        char digit = 0;
        if (key >= SDLK_0 && key <= SDLK_9) digit = static_cast<char>(key);
        if (key == SDLK_KP_0) digit = '0';
        if (key >= SDLK_KP_1 && key <= SDLK_KP_9) digit = static_cast<char>('1' + key - SDLK_KP_1);
        if (key == SDLK_PERIOD || key == SDLK_KP_PERIOD || key == SDLK_KP_DECIMAL) digit = '.';
        if (!digit) return;
        if (!draft) draft.emplace();
        if (draft->size() < 60 && (digit != '.' || draft->find('.') == std::string::npos))
            *draft += digit;
        invalid = false;
    }
}

void NumericHudMenu::draw(bitgui::Canvas& canvas, int width, int height, Color accent) const {
    const auto& font = canvas.font();
    if (rows.empty()) return;
    const MenuLayout layout(font,width,height,static_cast<int>(rows.size()),static_cast<int>(active),firstVisible,anchor,bottomInset);
    firstRow = {layout.left,layout.top-2*layout.line,layout.width,layout.line};
    if (layout.width<100 || !layout.count) return;
    const int line=layout.line, panelWidth=layout.width, panelHeight=layout.height;
    const int left=layout.left, top=layout.top, bottom=top+8-panelHeight;
    const int activeY=top-(static_cast<int>(active)-layout.first+2)*line;
    canvas.tooltip(left,bottom,panelWidth,panelHeight,{});
    canvas.rect(left, bottom, panelWidth, panelHeight, {.055f, .085f, .11f, .88f});
    canvas.rect(left + 6, activeY, panelWidth - 12, line, {.12f, .51f, .59f, .52f});

    bitgui::Color ink{};
    auto text = [&](std::string_view value, int x, int end, int baseline) {
        return drawBdfLine(canvas, value, x, end, baseline, ink);
    };
    const int right = left + panelWidth - 12;
    const int valueX = left + panelWidth * 2 / 3;
    const int firstBaseline = top - font.ascent - 3;
    ink = {.69f, .94f, .98f};
    text(title, left + 12, right, firstBaseline);
    for (int row=0; row<layout.count; ++row) {
        const size_t i=layout.first+row;
        const int baseline=firstBaseline-(row+1)*line;
        const bool focused = i == active;
        if (focused) ink = accent;
        else ink = {.86f, .94f, .97f};
        bool clipped;
        drawBdfLine(canvas, rows[i].label, left + 12 + 14 * rows[i].indent, choosing() ? right : valueX - 8, baseline, ink, &clipped);
        if (clipped) canvas.tooltip(left,top-(row+2)*line,panelWidth,line,rows[i].label);
        if (choosing()) continue;
        auto value = focused && draft ? *draft : formatHudNumber(*rows[i].value);
        const int caret = text(value, valueX, right, baseline);
        if (focused && caret < right) {
            canvas.rect(caret, baseline - 1, 1, font.ascent + 1, ink);
        }
    }
    if (invalid) ink = {1, .65f, .35f};
    else ink = {.62f, .74f, .79f};
    text(!hint.empty() ? hint : choosing() ? "Up/Down choose   Enter add   Esc cancel" : invalid ? "Enter a positive number" : "Up/Down choose   Enter save   Esc close",
         left + 12, right, bottom + 8 + font.descent);
}

} // namespace bitgui
