#pragma once

#include "canvas.hpp"
#include <optional>

namespace bitgui {

enum class NavigationTool { select, orbit, pan, zoom };

// Centered at the top of the framebuffer. Drawing and picking share the layout.
class NavigationToolbar {
public:
    enum class Layout { allTools, selectOrbit };
    NavigationToolbar(int width, int height, float displayScale, Layout layout = Layout::allTools);
    std::optional<NavigationTool> pick(int x, int y, NavigationTool current = NavigationTool::select) const;
    void draw(Canvas& canvas, NavigationTool selected, Color accent) const;
private:
    Layout layout;
    int left, bottom, size;
};

}
