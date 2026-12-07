#include "bitgui/viewport_bar.hpp"
#include <SDL3/SDL_timer.h>

namespace bitgui {
std::optional<ViewportBar::Button> ViewportBar::hit(int x, int y) const {
    if (x < 0 || x >= width || y < 0 || y >= size) return {};
    if ((visible || interactive) && x >= width - size) return Button::gamepad;
    if (interactive) return {};
    if (x < size) return Button::power;
    if (!visible) return {};
    if (x == size) return Button::background;
    const int slot = (x - size - 1) / size;
    if (slot == 0) return Button::mode;
    if (permanentSelect && slot == 1) return Button::shift;
    if (slot == (permanentSelect ? 2 : 1)) return Button::focus;
    return Button::background;
}

void ViewportBar::draw(Canvas& c, bool select, Color accent, bool shift) const {
    if (!size) return;
    const Color plate{.09f,.12f,.16f,.74f};
    c.rect(interactive ? width-size : 0, 0, visible && !interactive ? width : size, size, plate);
    if (visible || interactive) {
        // Two grips, a cutout D-pad and two separate face buttons.
        constexpr const char* pad[] = {
            "   #####   #####   ",
            "  ###############  ",
            "  ###.#######.###  ",
            " ###...########### ",
            " ####.#########.## ",
            " ################# ",
            " #####       ##### ",
            "#####         #####",
            "####           ####",
            " ##             ## "
        };
        const int unit = std::max(1, size/22);
        const int left = width-size+(size-19*unit)/2;
        const int bottom = (size-10*unit)/2;
        const Color ink = interactive ? accent : Color{.8f,.83f,.85f};
        for (int row=0; row<10; ++row)
            for (int col=0; col<19; ++col)
                if (pad[row][col]=='#') c.rect(left+col*unit,bottom+(9-row)*unit,unit,unit,ink);
        if (!interactive) c.rect(width-size,size/5,1,size*3/5,{.5f,.56f,.6f,.8f});
    }
    if (interactive) return;
    constexpr unsigned power[]{0x020,0x020,0x124,0x222,0x421,0x421,0x401,0x202,0x104,0x0f8,0};
    constexpr unsigned pointer[]{0x400,0x600,0x700,0x780,0x7c0,0x7e0,0x7f0,0x780,0x4c0,0x060,0x030};
    constexpr unsigned orbit[]{0,0x008,0x1fc,0x30e,0x603,0x431,0x603,0x386,0x1fc,0,0};
    constexpr unsigned shiftArrow[]{0x020,0x050,0x088,0x104,0x202,0x777,0x050,0x050,0x070,0,0};
    constexpr unsigned focus[]{0x707,0x401,0x401,0,0x020,0x070,0x020,0,0x401,0x401,0x707};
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
        const Color idle{.8f,.83f,.85f};
        if (permanentSelect) {
            const int left = 2 * size + 1;
            if (shift) c.rect(left, 0, size, std::max(2, size/16), accent);
            icon(left, shiftArrow, shift ? accent : idle);
        }
        icon((permanentSelect ? 3 : 2) * size + 1, focus, idle);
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
    if (up && !released.used && hit == released.button) {
        if (hit == Button::power) return Action::toggleControls;
        if (hit == Button::gamepad) return Action::toggleInteractive;
        if (hit == Button::focus) return Action::focus;
        if (hit == Button::shift && latched) shift = !shift;
    }
    if (up && released.button == Button::mode && !released.used) {
        constexpr Uint64 interval = 500 * SDL_NS_PER_MS;
        if (hit == Button::mode && now - released.start < interval) {
            if (lastTap && now - *lastTap < interval) {
                select(!latched);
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
