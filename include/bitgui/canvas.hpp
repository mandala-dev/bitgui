#pragma once
#include "bdf_font.hpp"
#include <cstdint>
#include <memory>
#include <string_view>

namespace bitgui {
struct DisplaySpace;
class Tooltips;
struct Color { float r, g, b, a = 1.f; };

// Coordinates start at the bottom left. Flush with a DisplaySpace for density-scaled units.
class Canvas {
public:
    explicit Canvas(BdfFont font);
    ~Canvas();
    const BdfFont& font() const;
    std::uint64_t fontId() const;
    Tooltips* setTooltips(Tooltips* tips);
    void tooltip(int x,int y,int width,int height,std::string_view text);
    void strokeTooltip(float ax,float ay,float bx,float by,float radius,std::string_view text);
    void setVerticalOrigin(int y);
    void line(float x1,float y1,float x2,float y2,float thickness,Color color);
    void smoothLine(float x1,float y1,float x2,float y2,float thickness,Color color);
    void rect(int x, int y, int width, int height, Color color);
    void glyph(const BdfGlyph& glyph, int x, int baseline, Color color, int scale = 1);
    void flush(const DisplaySpace& space);
    void flush(int viewportWidth, int viewportHeight);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
