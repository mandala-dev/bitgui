#include "bitgui/timeline.hpp"
#include "bitgui/overlay_text.hpp"
#include <SDL3/SDL.h>

namespace bitgui {
int timelineStackHeight(int height, int rowCount, int& scroll) {
    const int base = std::clamp(height - 1, 0, timelineHeight);
    const int visible = std::min(rowCount, std::max(0, (height / 2 - base) / keyTrackHeight));
    scroll = std::clamp(scroll, 0, rowCount - visible);
    return base + visible * keyTrackHeight;
}

void TimelineView::zoom(double anchor, double factor, int last) {
    if (last < 1) return;
    const double old = span > 0 ? span : last;
    span = std::clamp(old / factor, 1.0, static_cast<double>(last));
    first = std::clamp(anchor - (anchor - first) * span / old, 0.0, last - span);
}

void TimelineView::pan(double fraction, int last) {
    if (span > 0) first = std::clamp(first + fraction * span, 0.0, last - span);
}

int renderMarkerX(const TimelineScale& scale, int firstFrame, int lastFrame, bool end) {
    const int x = scale.x(end ? lastFrame : firstFrame);
    if (!end && scale.x(lastFrame) - x < 9) return x - 5;
    if (end && x - scale.x(firstFrame) < 9) return x + 5;
    return x;
}

namespace {
int labelWidth(const bitgui::BdfFont& font, std::string_view label) {
    int width = 0;
    for (unsigned char c : label)
        if (const auto* glyph = font.find(c)) width += glyph->advance;
    return width;
}

int frameTickStep(const TimelineScale& scale, int spacing) {
    const double minimum = spacing * scale.span / std::max(1, scale.right - scale.left);
    int power = 1;
    while (power * 10 < minimum && power < 1000000) power *= 10;
    for (int multiplier : {1, 2, 5})
        if (multiplier * power >= minimum) return multiplier * power;
    return 10 * power;
}
}

namespace {
constexpr SDL_Color activeStripColor{31, 184, 199, 255};

constexpr bitgui::Color transportWhite{.89f, .92f, .96f};
}

SDL_Cursor* createTimelineMoveCursor(bool strip) {
    constexpr const char* arrow[] = {
        "    #           #    ",
        "   ##           ##   ",
        "  ###           ###  ",
        " ################### ",
        "#####################",
        " ################### ",
        "  ###           ###  ",
        "   ##           ##   ",
        "    #           #    "
    };
    SDL_Surface* surface = SDL_CreateSurface(23, 11, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    SDL_FillSurfaceRect(surface, nullptr, SDL_MapSurfaceRGBA(surface, 0, 0, 0, 0));
    const auto color = strip ? activeStripColor : SDL_Color{255, 255, 255, 255};
    for (const int padding : {1, 0}) {
        const auto ink = padding ? SDL_MapSurfaceRGBA(surface, 0, 0, 0, 255) :
                                   SDL_MapSurfaceRGBA(surface, color.r, color.g, color.b, 255);
        for (int y = 0; y < 9; ++y) {
            for (int x = 0; arrow[y][x]; ++x) {
                if (arrow[y][x] != '#') continue;
                const SDL_Rect pixel{x+1-padding, y+1-padding, 1+2*padding, 1+2*padding};
                SDL_FillSurfaceRect(surface, &pixel, ink);
            }
        }
    }
    SDL_Cursor* cursor = SDL_CreateColorCursor(surface, 11, 5);
    SDL_DestroySurface(surface);
    return cursor;
}

void drawTimelinePlayhead(bitgui::Canvas& canvas, const TimelineScale& scale, int frame, int height) {
    if (height < 28 || !scale.visible(frame)) return;
    const int footer = frameRulerOffset(std::min(height, timelineHeight));
    const int bottom = footer ? footer - 3 : 4;
    const int top = footer ? height : height - 4;
    canvas.tooltip(scale.x(frame)-3,bottom,7,top-bottom,"Drag playhead");
    canvas.rect(scale.x(frame), bottom, 2, top-bottom, transportWhite);
}

void drawTimeline(const TimelineScale& scale, int width, int bar, int start,
                  bool playing, Canvas& canvas, int firstFrame, int lastFrame,
                  const std::vector<TimelineMarker>& markers, std::optional<int> snap, bool showRange) {
    const int left = scale.left, right = scale.right;
    const int footer = frameRulerOffset(bar);
    const auto& font = canvas.font();
    bitgui::Color ink{};
    auto rect = [&](int x, int y, int w, int h) {
        canvas.rect(x, y + footer, w, h, ink);
    };
    if(bar>=28) {canvas.tooltip(left,0,right-left+1,bar,"Scrub timeline");canvas.tooltip(0,0,left,bar,playing?"Pause playback":"Play timeline");}
    bar -= footer;
    if (bar >= 28) {
        ink = {0.36f, 0.40f, 0.47f};
        rect(left, bar / 2, right - left + 1, 2);
        int spacing = 32;
        if (!canvas.font().glyphs.empty()) {
            const auto firstLabel = std::to_string(start + scale.frameAt(left));
            const auto lastLabel = std::to_string(start + scale.frameAt(right));
            int digit = 0;
            for (char c : std::string_view("0123456789-"))
                if (const auto* glyph = font.find(c)) digit = std::max(digit, glyph->advance);
            spacing = std::max(spacing, static_cast<int>(std::max(firstLabel.size(), lastLabel.size())) * digit + 12);
        }
        const int interval = frameTickStep(scale, spacing);
        const auto firstTick = static_cast<long long>(std::ceil((start + scale.first) / interval)) * interval;
        for (auto tick = firstTick; tick <= static_cast<long long>(start) + scale.last; tick += interval) {
            const int index = static_cast<int>(tick - start);
            if (!scale.visible(index)) break;
            const int x = scale.x(index);
            ink = {.36f, .40f, .47f};
            rect(x, footer ? -3 : bar / 2 - 5, 1, footer ? 4 : 12);
            if (footer && !font.glyphs.empty()) {
                const auto label = std::to_string(tick);
                const int labelPixels = labelWidth(font, label);
                if (labelPixels > width - left) continue;
                int pen = std::clamp(x - labelPixels / 2, left, width - labelPixels);
                drawBdfLine(canvas, label, pen, width, 2, {.73f, .81f, .87f});
            }
        }
        if (snap) {
            ink = {.34f, .87f, .46f};
            rect(scale.x(*snap), 12, 1, bar - 15);
        }
        for (const auto& marker : markers) {
            if (!scale.visible(marker.frame)) continue;
            const int x = scale.x(marker.frame);
            ink = marker.color;
            canvas.tooltip(x-4,footer+bar-13,9,10,"Timeline marker");
            rect(x - 2, bar - 9, 5, 5);
            rect(x, bar - 12, 1, 3);
        }
        ink = {.56f, .38f, .16f};
        const int segmentLeft = std::max(left, scale.x(firstFrame));
        const int segmentRight = std::min(right, scale.x(lastFrame));
        if (showRange && segmentRight >= segmentLeft) rect(segmentLeft, 6, segmentRight - segmentLeft + 1, 2);
        ink = {1, .73f, .30f};
        if (showRange) for (bool end : {false, true}) {
            if (!scale.visible(end ? lastFrame : firstFrame)) continue;
            const int x = renderMarkerX(scale, firstFrame, lastFrame, end);
            canvas.tooltip(x-6,footer+5,13,9,end?"Render range end":"Render range start");
            for (int row = 0; row <= 5; ++row)
                rect(x - (5 - row), 7 + row, 11 - 2 * row, 1);
        }
        ink = transportWhite;
        if (playing) {
            rect(14, bar / 2 - 7, 4, 14);
            rect(23, bar / 2 - 7, 4, 14);
        } else {
            for (int x = 0; x < 12; ++x)
                rect(15 + x, bar / 2 - (12 - x) / 2, 1, 13 - x);
        }
    }
}

void outlineTimelineRow(bitgui::Canvas& canvas, int row, int bar, int width) {
    if (width < 4) return;
    const int bottom = keyTrackBottom(bar, row) + 1;
    const int height = keyTrackHeight - 2;
    constexpr bitgui::Color ink{1, 1, 1};
    auto edge = [&](int x, int y, int w, int h) {
        canvas.rect(x, y, w, h, ink);
    };
    edge(1, bottom, width-2, 1);
    edge(1, bottom+height-1, width-2, 1);
    edge(1, bottom, 1, height);
    edge(width-2, bottom, 1, height);
}

void drawStripRow(bitgui::Canvas& canvas,const std::string& name,int row,int bar,int width,
                  const TimelineScale& scale,int first,int last,bool selected,const std::vector<int>& markers) {
    canvas.tooltip(0,keyTrackBottom(bar,row),width,keyTrackHeight,name);
    const int y=keyTrackCenter(bar,row);
    const int left=std::max(scale.left,scale.x(first)),right=std::min(scale.right,scale.x(last));
    if (!canvas.font().glyphs.empty()) drawCalloutColumn(canvas,{name},width,keyTrackBottom(bar,row)+keyTrackHeight+11,0,
                                bitgui::CalloutAnchor::left,width-24,std::nullopt,false);
    bitgui::Color ink{};
    if (right>=left) {
        if (selected) ink = {activeStripColor.r/255.f, activeStripColor.g/255.f, activeStripColor.b/255.f};
        else ink = {.12f,.43f,.52f};
        canvas.rect(left,y-4,std::max(3,right-left+1),9, ink);
    }
    ink = {.86f,.95f,.97f};
    for(int at:markers) if(scale.visible(at)) {
        canvas.tooltip(scale.x(at)-5,y-5,11,11,"Animation key");
        for (int dy=-4;dy<=4;++dy) {
            const int radius=4-std::abs(dy);
            canvas.rect(scale.x(at)-radius,y+dy,2*radius+1,1, ink);
        }
    }
}

void drawKeyRow(Canvas& canvas, const TimelineScale& scale, int row, int bar, int width,
                std::string_view label, std::optional<std::pair<int,int>> span, std::optional<int> snap) {
    const int bottom = keyTrackBottom(bar, row), y = keyTrackCenter(bar, row);
    drawCalloutColumn(canvas, {label}, width, bottom + keyTrackHeight + 11, 0,
                      CalloutAnchor::left, width - 24, std::nullopt, false);
    canvas.tooltip(0,bottom,width,keyTrackHeight,label);
    if (span) {
        const int left = std::max(scale.left, scale.x(span->first));
        const int right = std::min(scale.right, scale.x(span->second));
        canvas.rect(left, y - 7, right - left + 1, 2, {.28f,.70f,.60f});
    }
    canvas.rect(scale.left, y, scale.right-scale.left+1, 1, {.36f,.40f,.47f});
    if (snap) canvas.rect(scale.x(*snap), bottom, 1, keyTrackHeight, {.34f,.87f,.46f});
}

void drawKeyDiamond(Canvas& canvas, const TimelineScale& scale, int row, int bar, int frame, Color color) {
    if (!scale.visible(frame)) return;
    canvas.tooltip(scale.x(frame)-5,keyTrackCenter(bar,row)-5,11,11,"Animation key");
    const int x = scale.x(frame), y = keyTrackCenter(bar,row);
    for (int dy=-4; dy<=4; ++dy) {
        const int radius=4-std::abs(dy);
        canvas.rect(x-radius,y+dy,2*radius+1,1,color);
    }
}
} // namespace bitgui
