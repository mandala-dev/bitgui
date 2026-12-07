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
    enum class Button { power, mode, shift, focus, gamepad, background };
    static int height(int available) { return std::clamp(available / 3, 0, 48); }
    ViewportBar(int width, int available, bool visible, bool permanentSelect = false, bool interactive = false)
        : width(width), size(height(available)), visible(visible), permanentSelect(permanentSelect), interactive(interactive) {}
    std::optional<Button> hit(int x, int y) const;
    void draw(Canvas& canvas, bool select, Color accent, bool shift = false) const;
private:
    int width, size;
    bool visible, permanentSelect, interactive;
};

// Captures the bar contact independently so a second pointer can still pick.
class ViewportBarInput {
public:
    enum class Action { consumed, toggleControls, pick, focus, toggleInteractive };
    std::optional<Action> update(const SDL_Event& event, const DisplaySpace& space,
                                 const ViewportBar& bar, int& x, int& y);
    bool selecting() const { return latched || holdingMode(); }
    bool holdingMode() const { return press && press->button == ViewportBar::Button::mode; }
    bool permanentSelect() const { return latched; }
    bool extending() const { return shift; }
    void select(bool value) { latched = value; if (!value) shift = false; reset(); }
    void reset() { press.reset(); lastTap.reset(); }
private:
    using Contact = std::pair<Uint64, Uint64>;
    struct Press { Contact owner; ViewportBar::Button button; Uint64 start; bool used = false; };
    std::optional<Press> press;
    std::optional<Uint64> lastTap;
    bool latched = false, shift = false;
};
}
