#include "bitgui/tooltips.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

namespace bitgui {
void Tooltips::add(CalloutRow box, std::string_view text) {
    if (box.width > 0 && box.height > 0)
        regions.push_back({box, std::string(text)});
}
void Tooltips::addStroke(float ax, float ay, float bx, float by, float radius, std::string_view text) {
    const int left = int(std::floor(std::min(ax, bx) - radius)),
              bottom = int(std::floor(std::min(ay, by) - radius));
    const int right = int(std::ceil(std::max(ax, bx) + radius)),
              top = int(std::ceil(std::max(ay, by) + radius));
    regions.push_back({{left, bottom, right - left + 1, top - bottom + 1},
                       std::string(text),
                       Stroke{ax, ay, bx, by, radius}});
}
bool Tooltips::Region::contains(int x, int y) const {
    if (!box.contains(x, y))
        return false;
    if (!stroke)
        return true;
    const auto &s = *stroke;
    float dx = s.bx - s.ax, dy = s.by - s.ay;
    float t = std::clamp(((x - s.ax) * dx + (y - s.ay) * dy) / std::max(.0001f, dx * dx + dy * dy), 0.f, 1.f);
    return std::hypot(x - s.ax - t * dx, y - s.ay - t * dy) <= s.radius;
}
bool Tooltips::resolve() {
    const Region *next = nullptr;
    if (x >= 0 && y >= 0) {
        for (auto it = regions.rbegin(); it != regions.rend(); ++it) {
            if (!it->contains(x, y))
                continue;
            if (!it->text.empty())
                next = &*it;
            break;
        }
    }
    if (!target && !next)
        return false;
    if (target && next && target->text == next->text && target->box.x == next->box.x &&
        target->box.y == next->box.y && target->box.width == next->box.width &&
        target->box.height == next->box.height)
        return false;
    bool erase = shown;
    shown = false;
    target.reset();
    if (next) {
        target = *next;
        deadline = SDL_GetTicks() + 500;
    }
    return erase;
}
bool Tooltips::observe(const SDL_Event &e, const DisplaySpace &s) {
    switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION:
        if (e.motion.which == SDL_TOUCH_MOUSEID || e.motion.which == SDL_PEN_MOUSEID)
            return false;
        if (!e.motion.state) {
            x = s.inputX(e.motion.x);
            y = s.inputY(e.motion.y);
            return resolve();
        }
        break;
    case SDL_EVENT_PEN_MOTION:
        if (!(e.pmotion.pen_state & SDL_PEN_INPUT_DOWN)) {
            x = s.inputX(e.pmotion.x);
            y = s.inputY(e.pmotion.y);
            return resolve();
        }
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_WINDOW_HIDDEN:
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
    case SDL_EVENT_PEN_PROXIMITY_OUT:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_WHEEL:
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_PEN_DOWN:
    case SDL_EVENT_FINGER_DOWN:
        break;
    default:
        return false;
    }
    x = y = -1;
    return resolve();
}
bool Tooltips::due() const { return target && !shown && SDL_GetTicks() >= deadline; }
int Tooltips::waitTime(int normal) const {
    if (!target || shown)
        return normal;
    auto now = SDL_GetTicks();
    int delay = deadline > now ? int(deadline - now) : 0;
    return normal < 0 ? delay : std::min(normal, delay);
}
void Tooltips::draw(Canvas &c, int w, int h) {
    resolve();
    if (!target || (!shown && !due()))
        return;
    shown = true;
    const auto &font = c.font();
    const int lineHeight = font.ascent + font.descent + 2;
    if (w < 16 || h < lineHeight + 8)
        return;
    std::vector<std::string_view> lines;
    std::string_view rest = target->text;
    int longest = 0;
    while (!rest.empty() && int(lines.size() + 1) * lineHeight + 8 <= h) {
        const char *p = rest.data();
        size_t remaining = rest.size(), end = 0, space = 0;
        int length = 0, beforeSpace = 0;
        while (remaining) {
            const auto code = SDL_StepUTF8(&p, &remaining);
            const auto *glyph = font.find(code);
            const int advance = glyph ? glyph->advance : 0;
            if (code == ' ') {
                space = end;
                beforeSpace = length;
            }
            if (length + advance > w - 12 && end) {
                if (space) {
                    end = space;
                    length = beforeSpace;
                }
                break;
            }
            length += advance;
            end = rest.size() - remaining;
        }
        lines.push_back(rest.substr(0, end));
        longest = std::max(longest, length);
        rest.remove_prefix(end);
        while (!rest.empty() && rest.front() == ' ')
            rest.remove_prefix(1);
    }
    int width = std::min(w, longest + 12), height = int(lines.size()) * lineHeight + 8;
    const auto &b = target->box;
    int left = std::clamp(b.x + (b.width - width) / 2, 0, w - width);
    int bottom = b.y + b.height + 4;
    if (bottom + height > h)
        bottom = b.y - height - 4;
    bottom = std::clamp(bottom, 0, h - height);
    c.rect(left, bottom, width, height, {.08f, .1f, .13f, .98f});
    c.rect(left, bottom, 2, height, {.22f, .93f, 1});
    int baseline = bottom + height - 4 - font.ascent;
    for (auto line : lines) {
        drawBdfLine(c, line, left + 6, left + width - 4, baseline, {.88f, .94f, .98f});
        baseline -= lineHeight;
    }
}
} // namespace bitgui
