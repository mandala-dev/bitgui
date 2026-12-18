#pragma once
#include "overlay_text.hpp"
#include <SDL3/SDL_events.h>

namespace bitgui {
// Use the same bounds for drawing, pointer capture and hit testing.
class HudControl {
public:
    explicit HudControl(CalloutRow bounds) : box(bounds) {}
    CalloutRow bounds() const { return box; }
    bool contains(int x, int y) const { return box.contains(x, y); }
    void button(Canvas& canvas, std::string_view label) const;
    void disclosure(Canvas& canvas, std::string_view text, std::string_view hint, bool accented = false) const;

    // Fit a single status line to a horizontal band. An action adds a
    // disclosure arrow and a touch target. Return the visible bounds.
    static CalloutRow readout(Canvas& canvas, CalloutRow band, std::string_view text,
                              std::string_view hint, bool accented = false, bool action = false,
                              CalloutAnchor anchor = CalloutAnchor::left);
    struct Field {
        std::string_view label, value, hint = {};
        CalloutRow* action = nullptr;
    };
    // Top-aligned label/value rows. Supplying an action requests a disclosure
    // arrow and receives the visible row bounds for pointer handling.
    static CalloutRow readoutColumn(Canvas& canvas, CalloutRow area, std::initializer_list<Field> fields);
    void choice(Canvas& canvas, std::string_view label, bool highlighted, bool accented = false,
                bool enabled = true, std::string_view hint = {}) const;
    void closeButton(Canvas& canvas, std::string_view hint) const;
    void toggle(Canvas& canvas, std::string_view label, bool on, std::string_view hint = {}) const;
    void slider(Canvas& canvas, std::string_view label, int index, int count, std::string_view hint = {}) const;
    int sliderIndex(int x, int count) const;
private:
    CalloutRow box;
    void background(Canvas& canvas) const;
    bool label(Canvas& canvas, std::string_view text, int y, bool accented = false, bool enabled = true) const;
};

// Capture a primary pointer across a drag. A button activates on release
// over its original target. Sliders can use the target throughout the drag.
template<class Id>
class HudControlPointer {
public:
    struct Action { Id target; bool activate; };
    bool active() const { return target.has_value(); }
    void cancel() { target.reset(); }

    std::optional<Action> update(const SDL_Event& event, std::optional<Id> hit) {
        const bool motion = event.type == SDL_EVENT_MOUSE_MOTION;
        const bool down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        const bool up = event.type == SDL_EVENT_MOUSE_BUTTON_UP;
        if (!motion && (!(up || down) || event.button.button != SDL_BUTTON_LEFT)) return {};
        const auto pointer = motion ? event.motion.which : event.button.which;
        if (down && !target && hit) {
            target = hit;
            owner = pointer;
        }
        if (!target || pointer != owner) return {};
        const Action result{*target, up && hit == target};
        if (up) cancel();
        return result;
    }
private:
    std::optional<Id> target;
    SDL_MouseID owner{};
};
}
