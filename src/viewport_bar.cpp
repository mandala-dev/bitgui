#include "bitgui/viewport_bar.hpp"
#include <SDL3/SDL_timer.h>
#include "bitgui/overlay_text.hpp"

namespace bitgui {
ViewportBar::ViewportBar(int width, int available, bool visible, bool interactive, int minimumSlots, std::optional<bool> multiSelect)
    : width(width), size(height(available)), pitch(std::min(size, std::max(1, width / std::max(1, minimumSlots)))), visible(visible), interactive(interactive), gamepad(visible || interactive) {
    if (!interactive) {
        append(Button::power);
        if (visible) {
            append(Button::mode, true);
            if (multiSelect) append(Button::multiSelect, false, true, *multiSelect);
            append(Button::focus);
        }
    }
}

void ViewportBar::clearTools(bool showGamepad) {
    count = trailing = 0;
    gamepad = visible && showGamepad;
    append(Button::power);
}

int ViewportBar::availableSlots() const {
    return pitch ? std::max(0, std::min(int(slots.size()), width / pitch - int(gamepad)) - count) : 0;
}

void ViewportBar::append(Button button, bool divider, bool enabled, bool active) {
    if (!availableSlots()) return;
    auto first = slots.begin() + count - trailing;
    std::move_backward(first, slots.begin() + count, slots.begin() + count + 1);
    *first = {button, divider, enabled, active};
    ++count;
}

void ViewportBar::appendTrailing(Button button, bool divider, bool enabled, bool active) {
    if (!availableSlots()) return;
    slots[count++] = {button, divider, enabled, active};
    ++trailing;
}

int ViewportBar::logicalLeft(int index) const {
    return index < count - trailing ? index * pitch : width - (count - index + int(gamepad)) * pitch;
}

CalloutRow ViewportBar::pullUpRow(Button anchor, int panelWidth, int rowHeight, int rowFromBottom) const {
    for (int i = 0; i < count; ++i) {
        if (slots[i].button != anchor) continue;
        const int w = std::min(width, panelWidth);
        return {screenX(std::min(logicalLeft(i), width - w), w), occupiedHeight() + rowHeight * rowFromBottom, w, rowHeight};
    }
    return {};
}

std::optional<ViewportBar::Button> ViewportBar::hit(int x, int y) const {
    if (x < 0 || x >= width || y < 0 || y >= occupiedHeight()) return {};
    if (y >= size) return Button::background;
    x = screenX(x, 1);
    if (gamepad && x >= width-pitch) return Button::gamepad;
    for (int i = 0; i < count; ++i) {
        const int offset = x - logicalLeft(i);
        if (offset >= 0 && offset < pitch) return slots[i].enabled ? slots[i].button : Button::background;
    }
    if (visible && (!interactive || count)) return Button::background;
    return {};
}

void ViewportBar::reserveLabels(const BdfFont& font, bool select, Help (*describe)(Button)) {
    labelHeight = size ? layoutCaptions(nullptr,font,select,true,describe) : 0;
}

int ViewportBar::layoutCaptions(Canvas* canvas, const BdfFont& font, bool select, bool labels,
                                Help (*describe)(Button)) const {
    const Color plate{.09f,.12f,.16f,.74f}, idle{.8f,.83f,.85f};
    const int h=font.ascent+font.descent+4;
    std::vector<int> rowEnds;
    auto caption = [&](Button button, int left, bool enabled) {
        static constexpr std::string_view names[]{"Controls","Pick / Orbit","Focus","Interactive","",
            "Move","Rotate","Scale","Transform","Undo","Redo","More","X axis","Y axis","Z axis","Confirm","Cancel",
            "Add key","Pause","Resume","Step","Restart","Keep","Discard","Save","Window","Previous camera","Cameras",
            "Next camera","Bake","Edit vertices","Delete","Left","Up","Down","Right","Project","Object","Physics","Recording","Zoom extents","Multi-select"};
        static_assert(std::size(names)==size_t(Button::multiSelect)+1);
        auto name=names[size_t(button)];
        if (button==Button::mode) name=select?"Pick":"Orbit";
        if (button==Button::gamepad && interactive) name="Exit run";
        const auto help=describe?describe(button):Help{};
        if(!help.caption.empty()) name=help.caption;
        auto hint=help.description.empty()?name:help.description;
        if(canvas && !enabled) canvas->tooltip(left,0,pitch,size,std::string(hint)+" (unavailable)");
        else if(canvas) canvas->tooltip(left,0,pitch,size,labels && hint == name ? std::string_view{} : hint);
        if (!labels) return;
        const int advance = measureBdfLine(font, name);
        const int w=std::min(width,advance+8), x=std::clamp(left+(pitch-w)/2,0,width-w);
        size_t row=0;
        while(row<rowEnds.size() && rowEnds[row]>x) ++row;
        if(row==rowEnds.size()) rowEnds.push_back(0);
        rowEnds[row]=x+w+1;
        if (!canvas) return;
        const int y=size+int(row)*h;
        canvas->rect(x,y,w,h,plate);
        drawBdfLine(*canvas,name,x+4,x+w,y+2+font.descent,idle);
    };
    if (mirrored && gamepad) caption(Button::gamepad,0,true);
    for (int n=0; n<count; ++n) {
        const int i = mirrored ? count-1-n : n;
        caption(slots[i].button,screenX(logicalLeft(i),pitch),slots[i].enabled);
    }
    if (!mirrored && gamepad) caption(Button::gamepad,width-pitch,true);
    return int(rowEnds.size())*h;
}

void ViewportBar::draw(Canvas& c, bool select, Color accent, bool labels, Help (*describe)(Button)) const {
    if (!size) return;
    const Color plate{.09f,.12f,.16f,.74f}, idle{.8f,.83f,.85f}, line{.5f,.56f,.6f,.8f};
    if (count) c.rect(visible ? 0 : screenX(0,pitch),0,visible ? width : pitch,size,plate);
    if (gamepad) {
        if (!count) c.rect(screenX(width-pitch,pitch),0,pitch,size,plate);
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
        const int unit = std::max(1, pitch/22);
        const int left = screenX(width-pitch,pitch)+(pitch-19*unit)/2;
        const int bottom = (size-10*unit)/2;
        const Color ink = interactive ? accent : Color{.8f,.83f,.85f};
        for (int row=0; row<10; ++row)
            for (int col=0; col<19; ++col)
                if (pad[row][col]=='#') c.rect(left+col*unit,bottom+(9-row)*unit,unit,unit,ink);
        c.rect(screenX(width-pitch,1),size/5,1,size*3/5,line);
    }
    constexpr unsigned power[]{0x020,0x020,0x124,0x222,0x421,0x421,0x401,0x202,0x104,0x0f8,0};
    constexpr unsigned pointer[]{0x400,0x600,0x700,0x780,0x7c0,0x7e0,0x7f0,0x580,0x4c0,0x060,0x020};
    constexpr unsigned multiSelect[]{0x7f0,0x410,0x410,0x410,0x47f,0x441,0x7c1,0x041,0x041,0x041,0x07f};
    constexpr unsigned orbit[]{0,0x008,0x1fc,0x30e,0x603,0x431,0x603,0x386,0x1fc,0,0};
    constexpr unsigned zoomExtents[]{0x78f,0x603,0x505,0x489,0x050,0,0x050,0x489,0x505,0x603,0x78f};
    constexpr unsigned focus[]{0x707,0x401,0x401,0,0x020,0x070,0x020,0,0x401,0x401,0x707};
    auto icon = [&](int left,const unsigned* rows, Color color) {
        const int unit=std::max(1,pitch/19), margin=(size-11*unit)/2;
        for (int row=0; row<11; ++row)
            for (int col=0; col<11; ++col)
                if (rows[row] & (1u<<(10-col)))
                    c.rect(left+(pitch-11*unit)/2+col*unit,margin+(10-row)*unit,unit,unit,color);
    };
    constexpr unsigned move[]{0x020,0x070,0x0a8,0x020,0x222,0x7ff,0x222,0x020,0x0a8,0x070,0x020};
    constexpr unsigned rotate[]{0x0f8,0x104,0x202,0x402,0x407,0x402,0x400,0x201,0x102,0x07c,0};
    constexpr unsigned scale[]{0x01f,0x003,0x005,0x009,0x010,0x020,0x040,0x480,0x500,0x600,0x7c0};
    constexpr unsigned undo[]{0,0x080,0x100,0x3f8,0x704,0x382,0x102,0x082,0x004,0x038,0};
    constexpr unsigned redo[]{0,0x008,0x004,0x0fe,0x107,0x20e,0x204,0x208,0x100,0x0e0,0};
    constexpr unsigned floppy[]{0x7fc,0x646,0x645,0x645,0x7fd,0x401,0x5f5,0x515,0x515,0x515,0x7ff};
    constexpr unsigned windowFrame[]{0,0x7ff,0x607,0x7ff,0x401,0x401,0x401,0x401,0x401,0x7ff,0};
    constexpr unsigned cameraGlyph[]{0,0,0x7f0,0x418,0x41b,0x41f,0x41b,0x418,0x7f0,0,0};
    constexpr unsigned previous[]{0,0x010,0x020,0x040,0x080,0x100,0x080,0x040,0x020,0x010,0};
    constexpr unsigned next[]{0,0x040,0x020,0x010,0x008,0x004,0x008,0x010,0x020,0x040,0};
    constexpr unsigned vertices[]{0x700,0x500,0x700,0x080,0x040,0x020,0x010,0x008,0x007,0x005,0x007};
    constexpr unsigned trash[]{0x070,0x1fc,0x3fe,0x104,0x154,0x154,0x154,0x154,0x104,0x0f8,0};
    constexpr unsigned keyGlyph[]{0x000,0x380,0x6c0,0x440,0x6ff,0x3ff,0x00b,0x00b,0x000,0x000,0x000};
    constexpr unsigned oven[]{0x088,0x110,0x088,0x000,0x7ff,0x409,0x7ff,0x401,0x4f9,0x401,0x7ff};
    constexpr unsigned folder[]{0,0x3c0,0x420,0x7fe,0x402,0x402,0x402,0x402,0x7fe,0,0};
    constexpr unsigned cube[]{0x020,0x0d8,0x306,0x603,0x529,0x471,0x421,0x621,0x326,0x0f8,0x020};
    constexpr unsigned bounce[]{0x380,0x440,0x440,0x380,0x080,0x081,0x08a,0x094,0x0a0,0x040,0x7ff};
    constexpr unsigned record[]{0,0x0f8,0x1fc,0x3fe,0x3fe,0x3fe,0x3fe,0x3fe,0x1fc,0x0f8,0};
    constexpr unsigned more[]{0,0,0,0,0x666,0x666,0,0,0,0,0};
    constexpr unsigned accept[]{0,0,0x001,0x002,0x004,0x408,0x210,0x120,0x0c0,0,0};
    constexpr unsigned cancel[]{0,0x202,0x104,0x088,0x050,0x020,0x050,0x088,0x104,0x202,0};
    for (int i=0; i<count; ++i) {
        const auto& slot = slots[i];
        const int left = screenX(logicalLeft(i),pitch);
        if (slot.divider) c.rect(screenX(logicalLeft(i),1),size/5,1,size*3/5,line);
        const bool active = slot.active;
        const Color ink = !slot.enabled ? Color{.39f,.42f,.45f} : active ? accent : idle;
        if (active) c.rect(left,0,pitch,std::max(2,size/16),accent);
        const unsigned* bitmap = nullptr;
        std::string_view text;
        switch (slot.button) {
        case Button::power: icon(left,power,visible ? accent : idle); continue;
        case Button::mode: icon(left,select ? pointer : orbit,accent); continue;
        case Button::multiSelect: bitmap=multiSelect; break;
        case Button::zoomExtents: bitmap=zoomExtents; break;
        case Button::focus: bitmap=focus; break;
        case Button::left: bitmap=previous; break;
        case Button::right: bitmap=next; break;
        case Button::up: {
            static constexpr unsigned up[]{0,0x20,0x70,0xf8,0x1fc,0x3fe,0x7ff,0,0,0,0};
            bitmap=up; break;
        }
        case Button::down: {
            static constexpr unsigned down[]{0,0,0,0,0x7ff,0x3fe,0x1fc,0xf8,0x70,0x20,0};
            bitmap=down; break;
        }
        case Button::move: bitmap=move; break;
        case Button::rotate: bitmap=rotate; break;
        case Button::scale: bitmap=scale; break;
        case Button::undo: bitmap=undo; break;
        case Button::redo: bitmap=redo; break;
        case Button::save: bitmap=floppy; break;
        case Button::window: bitmap=windowFrame; break;
        case Button::previousCamera: bitmap=previous; break;
        case Button::cameraLabel: bitmap=cameraGlyph; break;
        case Button::nextCamera: bitmap=next; break;
        case Button::vertexEdit: bitmap=vertices; break;
        case Button::deleteObject: bitmap=trash; break;
        case Button::bake: bitmap=oven; break;
        case Button::project: bitmap=folder; break;
        case Button::object: bitmap=cube; break;
        case Button::physics: bitmap=bounce; break;
        case Button::recording: bitmap=record; break;
        case Button::more: bitmap=more; break;
        case Button::accept: bitmap=accept; break;
        case Button::cancel: bitmap=cancel; break;
        case Button::transform: text="M/R/S"; break;
        case Button::axisX: text="X"; break;
        case Button::axisY: text="Y"; break;
        case Button::axisZ: text="Z"; break;
        case Button::keyPose: bitmap=keyGlyph; break;
        case Button::pause: text="Pause"; break;
        case Button::resume: text="Resume"; break;
        case Button::step: text="Step"; break;
        case Button::restart: text="Restart"; break;
        case Button::keep: text="Keep"; break;
        case Button::discard: text="Discard"; break;
        default: break;
        }
        if (bitmap) icon(left,bitmap,ink);
        else {
            const auto& font=c.font();
            const int advance = measureBdfLine(font, text);
            drawBdfLine(c,text,left+std::max(1,(pitch-advance)/2),left+pitch,
                        (size-font.ascent+font.descent)/2,ink);
        }
    }
    layoutCaptions(&c,c.font(),select,labels,describe);
}

bool ViewportBarInput::takeFocus(Uint64 now) {
    if (!focusDeadline || now < *focusDeadline) return false;
    focusDeadline.reset();
    return true;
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
        if (hit && !press) press = Press{owner, *hit};
        if (hit != Button::focus || (press && press->used)) focusDeadline.reset();
        if (hit) return Action::consumed;
    }
    if (!press || press->owner != owner) return {};
    if (!up && event.type != SDL_EVENT_FINGER_CANCELED) return Action::consumed;
    const auto released = *press;
    press.reset();
    if (up && !released.used && hit == released.button) {
        if (hit == Button::power) return Action::toggleControls;
        if (hit == Button::gamepad) return Action::toggleInteractive;
        if (hit == Button::focus) {
            if (!focusDoubleTap) return Action::focus;
            if (focusDeadline && now < *focusDeadline) {
                focusDeadline.reset();
                return Action::clearSelection;
            }
            focusDeadline = now + 350 * SDL_NS_PER_MS;
            return Action::consumed;
        }
        if (hit == Button::mode) pickMode = !pickMode;
        if (hit && *hit > Button::background) return Action::command;
    }
    return Action::consumed;
}
}
