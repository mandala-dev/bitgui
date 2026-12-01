#pragma once
#include "canvas.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
struct SDL_Cursor;

namespace bitgui {
constexpr int timelineInset = 48;
constexpr int playheadSnapPixels = 9;

struct TimelineView {
    double first = 0, span = 0;
    void zoom(double anchor, double factor, int last);
    void pan(double fraction, int last);
};

struct TimelineScale {
    int left, right, last;
    double first, span;

    TimelineScale(int width, int last, const TimelineView& view)
        : left(std::min(timelineInset, width - 1)), right(std::max(left, width - 12)), last(last),
          first(view.first), span(view.span > 0 ? view.span : last) {}

    int x(int frame) const {
        const double fraction = span > 0 ? (frame - first) / span : 0;
        return left + static_cast<int>(std::round(std::clamp(fraction, -1.0, 2.0) * (right - left)));
    }
    bool visible(int frame) const { return x(frame) >= left && x(frame) <= right; }
    double positionAt(int x) const {
        return first + static_cast<double>(std::clamp(x, left, right) - left) * span /
            std::max(1, right - left);
    }
    int frameAt(int x) const {
        return std::clamp(static_cast<int>(std::round(positionAt(x))), 0, last);
    }
};

constexpr int frameRulerHeight = 18;
constexpr int frameRulerOffset(int height) { return height >= frameRulerHeight + 28 ? frameRulerHeight : 0; }
constexpr int timelineHeight = 38 + frameRulerHeight;
constexpr int keyTrackHeight = 34;
inline int keyTrackBottom(int bar, int row) { return bar - (row + 1) * keyTrackHeight; }
inline int keyTrackCenter(int bar, int row) { return keyTrackBottom(bar, row) + 8; }
inline int keyTrackRowAt(int bar, int y) { return (bar - 1 - y) / keyTrackHeight; }

int timelineStackHeight(int height, int rowCount, int& scroll);
int renderMarkerX(const TimelineScale& scale, int firstFrame, int lastFrame, bool end);
SDL_Cursor* createTimelineMoveCursor(bool strip);
void drawTimelinePlayhead(bitgui::Canvas& canvas, const TimelineScale& scale, int frame, int height);
struct TimelineMarker { int frame; Color color; };
void drawTimeline(const TimelineScale& scale, int width, int bar, int start,
                  bool playing, Canvas& canvas, int firstFrame, int lastFrame,
                  const std::vector<TimelineMarker>& markers, std::optional<int> snap, bool showRange);
void outlineTimelineRow(bitgui::Canvas& canvas, int row, int bar, int width);
void drawStripRow(bitgui::Canvas& canvas, const std::string& name, int row, int bar, int width,
                  const TimelineScale& scale, int first, int last, bool selected,
                  const std::vector<int>& markers = {});

void drawKeyRow(Canvas& canvas, const TimelineScale& scale, int row, int bar, int width,
                std::string_view label, std::optional<std::pair<int,int>> span, std::optional<int> snap);
void drawKeyDiamond(Canvas& canvas, const TimelineScale& scale, int row, int bar, int frame, Color color);
} // namespace bitgui
