#pragma once

#include "canvas.hpp"
#include <optional>

namespace bitgui {

enum class NavigationTool { select, orbit, pan, zoom };

// Centered at the top of the framebuffer. Drawing and picking share the layout.
class NavigationToolbar {
public:
    NavigationToolbar(int width, int height, float displayScale);
    std::optional<NavigationTool> pick(int x, int y) const;
    void draw(Canvas& canvas, NavigationTool selected, Color accent) const;
private:
    int left, bottom, size;
};

}
