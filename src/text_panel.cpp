#include "bitgui/text_panel.hpp"
#include <bitgui/overlay_text.hpp>

#include <algorithm>
#include <stdexcept>

namespace bitgui {

TextPanel::TextPanel(std::string_view contents) {
    size_t start = contents.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0;
    for (size_t i = start; i < contents.size(); ++i) {
        if (contents[i] == '\t') text += "    ";
        else if (contents[i] != '\r') text += contents[i];
        else if (i + 1 == contents.size() || contents[i + 1] != '\n') text += '\n';
    }
    if (text.empty()) throw std::runtime_error("Project text is empty");
}

void TextPanel::wrap(const bitgui::BdfFont& font, int width) {
    columns = width;
    lines.clear();
    const std::string_view all(text);
    size_t start = 0;
    while (start < all.size()) {
        const size_t newline = all.find('\n', start);
        auto line = all.substr(start, newline == all.npos ? all.npos : newline - start);
        if (line.empty()) lines.push_back(line);
        while (!line.empty()) {
            const auto* cursor = line.data();
            size_t remaining = line.size(), fit = 0, space = line.npos;
            int x = 0;
            while (remaining) {
                const size_t offset = line.size() - remaining;
                const auto ch = SDL_StepUTF8(&cursor, &remaining);
                const auto* glyph = font.find(ch);
                if (glyph && x + std::max(glyph->advance, glyph->x + glyph->width) > width && offset)
                    break;
                if (ch == ' ' && offset) space = offset;
                if (glyph) x += glyph->advance;
                fit = line.size() - remaining;
            }
            const size_t end = fit < line.size() && space != line.npos ? space : fit;
            lines.push_back(line.substr(0, end));
            line.remove_prefix(end);
            if (end < fit || end == space) {
                const auto next = line.find_first_not_of(' ');
                line.remove_prefix(next == line.npos ? line.size() : next);
            }
        }
        if (newline == all.npos) break;
        start = newline + 1;
    }
}

void TextPanel::scroll(int rows) {
    first = std::clamp(first + rows, 0, std::max(0, static_cast<int>(lines.size()) - page));
}

bool TextPanel::key(SDL_Keycode key) {
    switch (key) {
    case SDLK_UP: scroll(-1); break;
    case SDLK_DOWN: scroll(1); break;
    case SDLK_PAGEUP: scroll(-page); break;
    case SDLK_PAGEDOWN: scroll(page); break;
    case SDLK_HOME: first = 0; break;
    case SDLK_END: first = std::max(0, static_cast<int>(lines.size()) - page); break;
    default: return false;
    }
    return true;
}

void TextPanel::wheel(float delta) {
    wheelRows -= std::clamp(delta, -100.0f, 100.0f) * 3;
    const int rows = static_cast<int>(wheelRows);
    scroll(rows);
    wheelRows -= rows;
}

void TextPanel::draw(bitgui::Canvas& canvas, int width, int height) {
    const auto& font = canvas.font();
    constexpr int padding = 16, rail = 8;
    const int textWidth = width - 2 * padding - rail;
    const int lineHeight = font.ascent + font.descent + 4;
    const int usable = height * 2 / 3 - 2 * padding;
    panelBottom = height;
    if (textWidth < 1 || lineHeight < 1 || usable < lineHeight) return;
    if (columns != textWidth || wrappedFontId != canvas.fontId()) {
        wrap(font, textWidth);
        wrappedFontId = canvas.fontId();
    }
    page = std::min(static_cast<int>(lines.size()), usable / lineHeight);
    scroll(0);
    const int panelHeight = 2 * padding + page * lineHeight;
    panelBottom = height - panelHeight;
    canvas.tooltip(0,panelBottom,width,panelHeight,"Scroll text");
    canvas.rect(0, panelBottom, width, panelHeight, {.06f, .085f, .12f, .84f});
    if (page < static_cast<int>(lines.size())) {
        const int track = panelHeight - 2 * padding;
        const int thumb = std::max(5, static_cast<int>(track * (double(page) / lines.size())));
        const int offset = static_cast<int>((track - thumb) * (double(first) / (lines.size() - page)));
        canvas.rect(width - padding, height - padding - offset - thumb, 3, thumb, {.43f, .74f, .8f, .85f});
    }
    constexpr bitgui::Color ink{.85f, .94f, .97f};
    for (int row = 0; row < page; ++row)
        drawBdfLine(canvas, lines[first + row], padding, padding + textWidth,
                    height - padding - font.ascent - row * lineHeight, ink);
}

} // namespace bitgui
