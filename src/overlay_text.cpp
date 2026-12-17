#include "bitgui/overlay_text.hpp"

#include <SDL3/SDL.h>


#include <algorithm>
#include <limits>
#include <vector>

namespace bitgui {

namespace {
template<class Visit>
int layoutBdfLine(const BdfFont& font, std::string_view text, int x, int right, bool* clipped, Visit visit) {
    if (clipped) *clipped = false;
    const char* utf8 = text.data();
    size_t remaining = text.size();
    while (remaining) {
        const auto* glyph = font.find(SDL_StepUTF8(&utf8, &remaining));
        if (!glyph) continue;
        if (static_cast<std::int64_t>(x) + std::max(glyph->advance, glyph->x + glyph->width) > right) {
            if (clipped) *clipped = true;
            break;
        }
        visit(*glyph, x);
        x += glyph->advance;
    }
    return x;
}

} // namespace

int measureBdfLine(const BdfFont& font, std::string_view text) {
    int width = 0;
    layoutBdfLine(font, text, 0, std::numeric_limits<int>::max(), nullptr, [&](const BdfGlyph& g, int x) {
        width = std::max(width, x + std::max(g.advance, g.x + g.width));
    });
    return width;
}

int drawBdfLine(Canvas& canvas, std::string_view text, int x, int right, int baseline, Color color, bool* clipped) {
    return layoutBdfLine(canvas.font(), text, x, right, clipped, [&](const BdfGlyph& g, int pen) {
        canvas.glyph(g, pen, baseline, color);
    });
}

int drawCalloutColumn(Canvas& canvas, std::initializer_list<std::string_view> lines,
                      int width, int height, int bar, CalloutAnchor anchor, int maxWidth,
                      std::optional<CalloutCaret> caret, bool backdrop, int leftEdge, CalloutRow* lastRow, CalloutPanel* panel) {
    if (panel) panel->bounds = {};
    const auto& font = canvas.font();
    if (lastRow) *lastRow = {};
    constexpr int margin = 12, padding = 4, gap = 3;
    const int lineHeight = font.ascent + font.descent;
    const int textHeight = static_cast<int>(lines.size()) * (lineHeight + gap) - gap;
    const int panelHeight = std::max(textHeight + 2 * padding, panel ? panel->minimumHeight : 0);
    const int topPadding = (panelHeight - textHeight) / 2;
    if (height - bar < 2 * margin + panelHeight || maxWidth <= 2 * padding)
        return width - margin;

    struct Placement { const BdfGlyph* glyph; int x, row; };
    std::vector<Placement> placements;
    std::vector<std::string_view> hints(lines.size());
    int left = 0, right = 0, row = 0, caretX = 0;
    for (auto line : lines) {
        if (caret && row == caret->row) {
            auto prefix = line.substr(0, caret->offset);
            auto text = prefix.data();
            auto remaining = prefix.size();
            int widthBeforeCaret = 0;
            while (remaining)
                if (const auto* glyph = font.find(SDL_StepUTF8(&text, &remaining)))
                    widthBeforeCaret += glyph->advance;
            text = line.data();
            remaining = prefix.size();
            while (remaining && widthBeforeCaret > maxWidth - 2 * padding - 4)
                if (const auto* glyph = font.find(SDL_StepUTF8(&text, &remaining)))
                    widthBeforeCaret -= glyph->advance;
            line.remove_prefix(prefix.size() - remaining);
            caretX = widthBeforeCaret;
        }
        int advance = 0;
        const char* text = line.data();
        size_t remaining = line.size();
        while (remaining) {
            const auto* glyph = font.find(SDL_StepUTF8(&text, &remaining));
            if (!glyph) continue;
            const int nextLeft = std::min(left, advance + glyph->x);
            const int nextRight = std::max(right, advance + std::max(glyph->advance, glyph->x + glyph->width));
            if (nextRight - nextLeft + 2 * padding > maxWidth) {
                hints[row] = line;
                break;
            }
            placements.push_back({glyph, advance, row});
            left = nextLeft;
            right = nextRight;
            advance += glyph->advance;
        }
        ++row;
    }
    if (placements.empty() && !caret) return width - margin;
    if (caret) right = std::max({right, caretX + 1, std::min(64, maxWidth - 2 * padding)});
    const int panelWidth = right - left + 2 * padding;
    const int panelX = anchor == CalloutAnchor::right ? width - margin - panelWidth :
        anchor == CalloutAnchor::center ? (width - panelWidth) / 2 :
        std::clamp(leftEdge, margin, std::max(margin, width - margin - panelWidth));
    const CalloutRow bounds{panelX,height-margin-panelHeight,panelWidth,panelHeight};
    if (panel) panel->bounds = bounds;
    const int textTop = height-margin-topPadding;
    if (lastRow) *lastRow = {panelX,textTop-textHeight,panelWidth,lineHeight+gap};
    int tipY=textTop-lineHeight;
    for (size_t index = 0; index < hints.size(); ++index) {
        canvas.tooltip(panelX,tipY,panelWidth,lineHeight+gap,caret && caret->row==int(index)?"Edit text":hints[index]);
        tipY-=lineHeight+gap;
    }
    const int origin = panelX + padding - left;
    if (backdrop)
        canvas.rect(bounds.x,bounds.y,bounds.width,bounds.height,{.09f, .12f, .16f});
    constexpr Color foreground{.82f, .94f, .98f};
    for (const auto& placement : placements) {
        const auto& glyph = *placement.glyph;
        const int baseline = textTop - font.ascent - placement.row * (lineHeight + gap);
        canvas.glyph(glyph, origin + placement.x, baseline, foreground);
    }
    if (caret) {
        const int baselineTop = textTop - caret->row * (lineHeight + gap);
        const int top = caret->row == 0 ? height - margin : baselineTop + gap;
        const int bottom = caret->row == 0 ? bounds.y :
                                             baselineTop - lineHeight - padding;
        const auto stroke = [&](int x, int y, int w, int h) {
            canvas.rect(x, y, w, h, foreground);
        };
        stroke(panelX, bottom, panelWidth, 1);
        stroke(panelX, top - 1, panelWidth, 1);
        stroke(panelX, bottom, 1, top - bottom);
        stroke(panelX + panelWidth - 1, bottom, 1, top - bottom);
        stroke(std::min(origin + caretX, panelX + panelWidth - 2), baselineTop - lineHeight,
               1, lineHeight);
    }
    return panelX;
}


} // namespace bitgui
