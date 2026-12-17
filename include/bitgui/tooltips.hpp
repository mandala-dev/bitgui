#pragma once
#include "display_space.hpp"
#include "overlay_text.hpp"
#include <SDL3/SDL_events.h>
#include <string>
#include <vector>
#include <utility>

namespace bitgui {
// One instance per window. Register regions in paint order, then draw last.
class Tooltips {
  public:
    class Binding {
      public:
        Binding(Canvas &c, Tooltips &t) : canvas(c), previous(c.setTooltips(&t)) {}
        ~Binding() { canvas.setTooltips(previous); }
        Binding(const Binding &) = delete;

      private:
        Canvas &canvas;
        Tooltips *previous;
    };
    void begin() { regions.clear(); }
    void add(CalloutRow box, std::string_view text);
    void addStroke(float ax, float ay, float bx, float by, float radius, std::string_view text);
    bool observe(const SDL_Event &event, const DisplaySpace &space);
    // Mouse or hovering pen in canvas coordinates. Touch and drags have no hover.
    std::optional<std::pair<int,int>> pointer() const {
        if (x < 0 || y < 0) return {};
        return std::pair{x,y};
    }
    int waitTime(int normal) const;
    bool due() const;
    void draw(Canvas &canvas, int width, int height);

  private:
    struct Stroke {
        float ax, ay, bx, by, radius;
    };
    struct Region {
        CalloutRow box;
        std::string text;
        std::optional<Stroke> stroke;
        bool contains(int x, int y) const;
    };
    std::vector<Region> regions;
    std::optional<Region> target;
    int x = -1, y = -1;
    Uint64 deadline = 0;
    bool shown = false;
    bool resolve();
};
} // namespace bitgui
