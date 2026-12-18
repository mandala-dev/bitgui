#pragma once

#include "canvas.hpp"

#include <initializer_list>
#include <optional>
#include <string_view>
#include <vector>

namespace bitgui {
int measureBdfLine(const BdfFont& font, std::string_view text);
int drawBdfLine(Canvas& canvas, std::string_view text, int x, int right, int baseline, Color color, bool* clipped = nullptr);

enum class CalloutAnchor { left, center, right };

struct CalloutRow {
    int x = 0, y = 0, width = 0, height = 0;
    bool contains(int px, int py) const { return px >= x && px < x+width && py >= y && py < y+height; }
};

// Place a child beside its invoking row, keeping it inside the available area.
CalloutRow placePopup(CalloutRow area, CalloutRow anchor, int width, int height);
// Returned lines borrow the original text.
std::vector<std::string_view> wrapBdfText(const BdfFont& font, std::string_view text, int width);
CalloutRow drawMenuNotice(Canvas& canvas, CalloutRow area, CalloutRow menu, std::string_view text);

// A neighbouring control can share the entire column's bounds, including
// padding. The minimum height keeps a one-line column tall enough for touch.
struct CalloutPanel {
    // Match the text origin of HUD controls stacked above or below a panel.
    static constexpr int textInset = 8;
    int minimumHeight = 0;
    CalloutRow bounds{};
};

struct CalloutCaret { size_t offset; int row = 0; };

int drawCalloutColumn(Canvas& canvas, std::initializer_list<std::string_view> lines,
                      int width, int height, int bar, CalloutAnchor anchor, int maxWidth,
                      std::optional<CalloutCaret> caret = std::nullopt, bool backdrop = true, int leftEdge = 12, CalloutRow* lastRow = nullptr,
                      CalloutPanel* panel = nullptr);

} // namespace bitgui
