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
    enum class Button { power, mode, focus, gamepad, background, move, rotate, scale, transform, undo, redo, more, axisX, axisY, axisZ, accept, cancel, keyPose, pause, resume, step, restart, keep, discard, save, window, previousCamera, cameraLabel, nextCamera, bake, vertexEdit, deleteObject, left, up, down, right, project, object, physics, recording, zoomExtents, multiSelect };
    static int height(int available) { return std::clamp(available / 3, 0, 48); }
    ViewportBar(int width, int available, bool visible, bool interactive = false, int minimumSlots = 1,
                std::optional<bool> multiSelect = {});
    void setMirrored(bool value) { mirrored = value; }
    void clearTools(bool showGamepad);
    int availableSlots() const;
    bool contains(Button button) const {
        return std::any_of(slots.begin(), slots.begin()+count, [button](const Slot& s){ return s.button==button; });
    }
    void append(Button button, bool divider = false, bool enabled = true, bool active = false);
    // Reserve a slot at the gamepad end, before later calls to append().
    void appendTrailing(Button button, bool divider = false, bool enabled = true, bool active = false);
    CalloutRow pullUpRow(Button anchor, int panelWidth, int rowHeight, int rowFromBottom) const;
    std::optional<Button> hit(int x, int y) const;
    struct Help { std::string_view caption, description; };
    // Call after adding tools, with the same caption provider used for drawing.
    void reserveLabels(const BdfFont&, bool select, Help (*describe)(Button) = nullptr);
    int occupiedHeight() const { return size + labelHeight; }
    void draw(Canvas& canvas, bool select, Color accent, bool labels = false,
              Help (*describe)(Button) = nullptr) const;
private:
    int layoutCaptions(Canvas*, const BdfFont&, bool select, bool labels, Help (*describe)(Button)) const;
    int width, size, pitch, labelHeight = 0;
    struct Slot { Button button; bool divider, enabled, active; };
    std::array<Slot, 32> slots{};
    int count = 0, trailing = 0;
    bool mirrored = false;
    int screenX(int x, int w) const { return mirrored ? width - x - w : x; }
    int logicalLeft(int index) const;
    bool visible, interactive, gamepad;
};

// Captures the bar contact independently so a second pointer can still pick.
class ViewportBarInput {
public:
    enum class Action { consumed, toggleControls, focus, toggleInteractive, command, clearSelection };
    // Opt in to double-tap deselection. Poll takeFocus() for the deferred single tap.
    bool focusDoubleTap = false;
    bool takeFocus(Uint64 now);
    std::optional<Action> update(const SDL_Event& event, const DisplaySpace& space,
                                 const ViewportBar& bar, int& x, int& y);
    bool selecting() const { return pickMode; }
    void select(bool value) { pickMode = value; reset(); }
    void reset() { press.reset(); focusDeadline.reset(); }
private:
    using Contact = std::pair<Uint64, Uint64>;
    struct Press { Contact owner; ViewportBar::Button button; bool used = false; };
    std::optional<Press> press;
    std::optional<Uint64> focusDeadline;
    bool pickMode = true;
};
}
