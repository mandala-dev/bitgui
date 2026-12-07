#include "bitgui/viewport_bar.hpp"
#include <SDL3/SDL_timer.h>

namespace bitgui {
std::optional<ViewportBar::Button> ViewportBar::hit(int x, int y) const {
    if (x < 0 || x >= width || y < 0 || y >= size) return {};
    if (x < size) return Button::power;
    if (!visible) return {};
    return x < 2 * size + 1 && x > size ? Button::mode : Button::background;
}

void ViewportBar::draw(Canvas& c, bool select, Color accent) const {
    if (!size) return;
    c.rect(0,0,visible ? width : size,size,{.09f,.12f,.16f,.74f});
    constexpr unsigned power[]{0x020,0x020,0x124,0x222,0x421,0x421,0x401,0x202,0x104,0x0f8,0};
    constexpr unsigned pointer[]{0x400,0x600,0x700,0x780,0x7c0,0x7e0,0x7f0,0x780,0x4c0,0x060,0x030};
    constexpr unsigned orbit[]{0,0x008,0x1fc,0x30e,0x603,0x431,0x603,0x386,0x1fc,0,0};
    auto icon = [&](int left,const unsigned* rows, Color color) {
        const int unit=std::max(1,size/19), margin=(size-11*unit)/2;
        for (int row=0; row<11; ++row)
            for (int col=0; col<11; ++col)
                if (rows[row] & (1u<<(10-col)))
                    c.rect(left+margin+col*unit,margin+(10-row)*unit,unit,unit,color);
    };
    icon(0,power,visible ? accent : Color{.8f,.83f,.85f});
    if (visible) {
        c.rect(size,size/5,1,size*3/5,{.5f,.56f,.6f,.8f});
        icon(size+1,select ? pointer : orbit,accent);
    }
}

std::optional<ViewportBarInput::Action> ViewportBarInput::update(const SDL_Event& event, const DisplaySpace& space,
                                                                 const ViewportBar& bar, int& x, int& y) {
    using Button = ViewportBar::Button;
    const bool finger = event.type == SDL_EVENT_FINGER_DOWN || event.type == SDL_EVENT_FINGER_UP ||
                        event.type == SDL_EVENT_FINGER_MOTION || event.type == SDL_EVENT_FINGER_CANCELED;
    const bool motion = event.type == SDL_EVENT_MOUSE_MOTION;
    const bool button = (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
                        event.button.button == SDL_BUTTON_LEFT;
    if (!finger && !motion && !button) return {};
    if (finger && (event.tfinger.touchID == SDL_PEN_TOUCHID || event.tfinger.touchID == SDL_MOUSE_TOUCHID)) return {};
    const Contact owner = finger ? Contact{event.tfinger.touchID, event.tfinger.fingerID}
                                 : Contact{0, motion ? event.motion.which : event.button.which};
    x = finger ? int(event.tfinger.x * space.width) : space.inputX(motion ? event.motion.x : event.button.x);
    y = finger ? space.height - 1 - int(event.tfinger.y * space.height) : space.inputY(motion ? event.motion.y : event.button.y);
    const auto hit = bar.hit(x, y);
    const bool down = event.type == SDL_EVENT_FINGER_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    const bool up = event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_MOUSE_BUTTON_UP;
    if (!finger && owner.second == SDL_TOUCH_MOUSEID && ((down && hit) || (press && press->owner.first)))
        return Action::consumed;
    const auto now = event.common.timestamp;
    if (down) {
        if (press) press->used = true;
        if (hit && !press) press = Press{owner, *hit, now};
        if (hit != Button::mode) lastTap.reset();
        if (hit) return Action::consumed;
    }
    if (!press || press->owner != owner) return {};
    if (!up && event.type != SDL_EVENT_FINGER_CANCELED) return Action::consumed;
    const auto released = *press;
    press.reset();
    if (up && released.button == Button::power && hit == Button::power) return Action::toggleControls;
    if (up && released.button == Button::mode && !released.used) {
        constexpr Uint64 interval = 500 * SDL_NS_PER_MS;
        if (hit == Button::mode && now - released.start < interval) {
            if (lastTap && now - *lastTap < interval) {
                latched = !latched;
                lastTap.reset();
            } else lastTap = now;
            return Action::consumed;
        }
        lastTap.reset();
        if (!hit) return Action::pick;
    }
    lastTap.reset();
    return Action::consumed;
}
}
