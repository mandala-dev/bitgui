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

CalloutRow placePopup(CalloutRow area, CalloutRow anchor, int width, int height) {
    constexpr int gap = 4;
    width = std::clamp(width,0,std::max(0,area.width));
    height = std::clamp(height,0,std::max(0,area.height));
    const int right = area.x + area.width, top = area.y + area.height;
    const int beside = anchor.x + anchor.width + gap, before = anchor.x - gap - width;
    int x = beside, y = anchor.y + anchor.height - height;
    if (beside + width > right) {
        if (before >= area.x) x = before;
        else {
            // Neither side fits. Drop below the row or open upwards near the bottom.
            x = anchor.x;
            const int below = anchor.y - gap - height, above = anchor.y + anchor.height + gap;
            y = below >= area.y || above + height > top ? below : above;
        }
    }
    return {std::clamp(x,area.x,right-width),std::clamp(y,area.y,top-height),width,height};
}

std::vector<std::string_view> wrapBdfText(const BdfFont& font, std::string_view all, int width) {
    std::vector<std::string_view> lines;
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
    return lines;
}

CalloutRow drawMenuNotice(Canvas& canvas, CalloutRow area, CalloutRow menu, std::string_view text) {
    constexpr int inset = 8, gap = 4, stripe = 3;
    const int line = canvas.font().ascent + canvas.font().descent + 3;
    const int width = std::min(area.width,menu.width);
    if (text.empty() || width <= 2*inset || area.height < line + 2*inset) return {};
    const auto lines = wrapBdfText(canvas.font(),text,width-2*inset);
    const int height = std::min(area.height,int(lines.size())*line + 2*inset);
    const int below = menu.y-gap-height, above = menu.y+menu.height+gap;
    auto box = placePopup(area,menu,width,height);
    if (below >= area.y || above+height <= area.y+area.height) {
        box.x = std::clamp(menu.x,area.x,area.x+area.width-width);
        box.y = below >= area.y ? below : above;
    }
    const Color warm{1,.73f,.42f};
    canvas.rect(box.x,box.y,width,height,{.15f,.105f,.08f,.97f});
    canvas.rect(box.x,box.y,stripe,height,warm);
    int baseline = box.y+height-inset-canvas.font().ascent;
    bool clipped = false;
    for (auto lineText : lines) {
        if (baseline-canvas.font().descent < box.y+inset) { clipped = true; break; }
        drawBdfLine(canvas,lineText,box.x+inset,box.x+width-inset,baseline,warm);
        baseline -= line;
    }
    canvas.tooltip(box.x,box.y,width,height,clipped ? text : std::string_view{});
    return box;
}

int drawCalloutColumn(Canvas& canvas, std::initializer_list<std::string_view> lines,
                      int width, int height, int bar, CalloutAnchor anchor, int maxWidth,
                      std::optional<CalloutCaret> caret, bool backdrop, int leftEdge, CalloutRow* lastRow, CalloutPanel* panel) {
    if (panel) panel->bounds = {};
    const auto& font = canvas.font();
    if (lastRow) *lastRow = {};
    constexpr int margin = 12, verticalPadding = 4, gap = 3;
    const int padding = panel ? CalloutPanel::textInset : verticalPadding;
    const int lineHeight = font.ascent + font.descent;
    const int textHeight = static_cast<int>(lines.size()) * (lineHeight + gap) - gap;
    const int panelHeight = std::max(textHeight + 2 * verticalPadding, panel ? panel->minimumHeight : 0);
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
