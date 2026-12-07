#pragma once
#include "canvas.hpp"
#include <algorithm>
#include <optional>
#include <utility>
#include <SDL3/SDL_events.h>
#include "display_space.hpp"

namespace bitgui {

class ViewportBar {
public:
    enum class Button { power, mode, background };
    static int height(int available) { return std::clamp(available / 3, 0, 48); }
    ViewportBar(int width, int available, bool visible)
        : width(width), size(height(available)), visible(visible) {}
    std::optional<Button> hit(int x, int y) const;
    void draw(Canvas& canvas, bool select, Color accent) const;
private:
    int width, size;
    bool visible;
};

// Captures the bar contact independently so a second pointer can still pick.
class ViewportBarInput {
public:
    enum class Action { consumed, toggleControls, pick };
    std::optional<Action> update(const SDL_Event& event, const DisplaySpace& space,
                                 const ViewportBar& bar, int& x, int& y);
    bool selecting() const { return latched || (press && press->button == ViewportBar::Button::mode); }
    void select(bool value) { latched = value; reset(); }
    void reset() { press.reset(); lastTap.reset(); }
private:
    using Contact = std::pair<Uint64, Uint64>;
    struct Press { Contact owner; ViewportBar::Button button; Uint64 start; bool used = false; };
    std::optional<Press> press;
    std::optional<Uint64> lastTap;
    bool latched = false;
};
}
