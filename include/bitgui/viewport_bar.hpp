#pragma once
#include "overlay_text.hpp"
#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <SDL3/SDL_events.h>
#include "display_space.hpp"

namespace bitgui {

class ViewportBar {
public:
    enum class Button { power, mode, shift, focus, gamepad, background, move, rotate, scale, transform, undo, redo, more, axisX, axisY, axisZ, accept, cancel, keyPose, pause, resume, step, restart, keep, discard, save, window, previousCamera, cameraLabel, nextCamera, bake, vertexEdit, deleteObject, left, up, down, right, project, object, physics, recording };
    static int height(int available) { return std::clamp(available / 3, 0, 48); }
    ViewportBar(int width, int available, bool visible, bool permanentSelect = false, bool interactive = false, int minimumSlots = 1);
    // Custom layouts keep Power on the left. The optional gamepad stays on the right.
    void clearTools(bool showGamepad);
    int availableSlots() const;
    bool contains(Button button) const {
        return std::any_of(slots.begin(), slots.begin()+count, [button](const Slot& s){ return s.button==button; });
    }
    void append(Button button, bool divider = false, bool enabled = true, bool active = false);
    CalloutRow pullUpRow(Button anchor, int panelWidth, int rowHeight, int rowFromBottom) const;
    std::optional<Button> hit(int x, int y) const;
    struct Help { std::string_view caption, description; };
    void draw(Canvas& canvas, bool select, Color accent, bool shift = false, bool labels = false,
              Help (*describe)(Button) = nullptr) const;
private:
    int width, size, pitch;
    struct Slot { Button button; bool divider, enabled, active; };
    std::array<Slot, 32> slots{};
    int count = 0;
    bool visible, interactive, gamepad;
};

// Captures the bar contact independently so a second pointer can still pick.
class ViewportBarInput {
public:
    enum class Action { consumed, toggleControls, pick, focus, toggleInteractive, command, clearSelection };
    // Opt in to double-tap deselection. Poll takeFocus() for the deferred single tap.
    bool focusDoubleTap = false;
    bool takeFocus(Uint64 now);
    std::optional<Action> update(const SDL_Event& event, const DisplaySpace& space,
                                 const ViewportBar& bar, int& x, int& y);
    // A separate stylus digitizer can cancel the touchscreen contact at pen-down.
    void observePen(const SDL_Event& event);
    bool selecting() const { return latched != holdingMode(); }
    bool holdingMode() const { return modifierPen || (press && press->button == ViewportBar::Button::mode); }
    bool permanentSelect() const { return latched; }
    bool extending() const { return shift; }
    void select(bool value) { latched = value; if (!value) shift = false; reset(); }
    void reset() { press.reset(); focusDeadline.reset(); lastTap.reset(); canceledMode.reset(); modifierPen = 0; }
private:
    using Contact = std::pair<Uint64, Uint64>;
    struct Press { Contact owner; ViewportBar::Button button; Uint64 start; bool used = false; };
    std::optional<Press> press;
    std::optional<Uint64> lastTap, canceledMode, focusDeadline;
    SDL_PenID modifierPen = 0;
    bool latched = false, shift = false;
};
}
