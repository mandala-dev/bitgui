#include "bitgui/navigation_toolbar.hpp"

#include <algorithm>
#include <cmath>

namespace bitgui {
namespace {
struct Button {
    NavigationTool tool;
    const char* label;
    unsigned icon[11];
};
constexpr Button buttons[] = {
    {NavigationTool::select, "Select", {0x400,0x600,0x700,0x780,0x7c0,0x7e0,0x7f0,0x780,0x4c0,0x060,0x030}},
    {NavigationTool::orbit, "Orbit", {0,0x008,0x1fc,0x30e,0x603,0x431,0x603,0x386,0x1fc,0,0}},
    {NavigationTool::pan, "Pan", {0x020,0x070,0x0a8,0x124,0x222,0x7ff,0x222,0x124,0x0a8,0x070,0x020}},
    {NavigationTool::zoom, "Zoom", {0x1e0,0x210,0x408,0x408,0x408,0x210,0x1f0,0x018,0x00c,0x006,0x003}}
};
}

NavigationToolbar::NavigationToolbar(int width, int height, float displayScale, Layout layout) : layout(layout) {
    const int count = layout == Layout::selectOrbit ? 1 : 4;
    size = std::min({static_cast<int>(std::lround(48 * std::max(1.f, displayScale))), width / count, height / 3});
    left = (width - count * size) / 2;
    bottom = height - size - size / 8;
}

std::optional<NavigationTool> NavigationToolbar::pick(int x, int y, NavigationTool current) const {
    if (size < 16 || y < bottom || y >= bottom + size || x < left || x >= left + (layout == Layout::selectOrbit ? size : 4 * size))
        return {};
    if (layout == Layout::selectOrbit)
        return current == NavigationTool::select ? NavigationTool::orbit : NavigationTool::select;
    return buttons[(x - left) / size].tool;
}

void NavigationToolbar::draw(Canvas& canvas, NavigationTool selected, Color accent) const {
    if (size < 16) return;
    int x = left;
    for (const auto& button : buttons) {
        const bool active = button.tool == selected;
        if (layout == Layout::selectOrbit && !active) continue;
        const Color ink = active ? accent : Color{.86f,.91f,.95f};
        canvas.rect(x, bottom, size - 1, size, active ? Color{.12f,.23f,.27f} : Color{.09f,.12f,.16f});
        if (active) canvas.rect(x, bottom, size - 1, std::max(2, size / 24), accent);

        const int unit = std::max(1, size / 22);
        const int top = bottom + size - (size - 11 * unit) / 6;
        for (int row = 0; row < 11; ++row)
            for (int col = 0; col < 11; ++col)
                if (button.icon[row] & (1u << (10-col)))
                    canvas.rect(x + (size - 11*unit)/2 + col*unit, top - (row+1)*unit, unit, unit, ink);
        int labelWidth = 0;
        for (const char* c = button.label; *c; ++c)
            if (const auto* glyph = canvas.font().find(*c)) labelWidth += glyph->advance;
        canvas.tooltip(x,bottom,size,size,labelWidth > size ? button.label : "");
        const int fontHeight = canvas.font().ascent + canvas.font().descent;
        const int scale = std::max(1, std::min((size - 4) / std::max(1, labelWidth), size / (3 * std::max(1,fontHeight))));
        int penX = x + (size - labelWidth * scale) / 2;
        for (const char* c = button.label; *c; ++c) {
            if (const auto* glyph = canvas.font().find(*c)) {
                canvas.glyph(*glyph, penX, bottom + size/12 + canvas.font().descent * scale, ink, scale);
                penX += glyph->advance * scale;
            }
        }
        x += size;
    }
}
}
