#pragma once
#include "canvas.hpp"

#include <SDL3/SDL.h>

#include <string>
#include <string_view>
#include <vector>

namespace bitgui {

class TextPanel {
public:
    explicit TextPanel(std::string_view contents);
    // Wrapped rows reference the text owned by this panel.
    TextPanel(const TextPanel&) = delete;
    TextPanel& operator=(const TextPanel&) = delete;
    bool key(SDL_Keycode key);
    void wheel(float delta);
    int bottom() const { return panelBottom; }
    void draw(bitgui::Canvas& canvas, int width, int height);

private:
    void wrap(const bitgui::BdfFont& font, int width);
    void scroll(int rows);

    std::string text;
    std::vector<std::string_view> lines;
    std::uint64_t wrappedFontId = 0;
    int columns = 0, first = 0, page = 1;
    int panelBottom = 0;
    float wheelRows = 0;
};

} // namespace bitgui
