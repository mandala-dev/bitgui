#pragma once
#include "bdf_font.hpp"
#include <memory>

namespace bitgui {
struct DisplaySpace;
struct Color { float r, g, b, a = 1.f; };

// Coordinates start at the bottom left. Flush with a DisplaySpace for density-scaled units.
class Canvas {
public:
    explicit Canvas(BdfFont font);
    ~Canvas();
    const BdfFont& font() const;
    void setVerticalOrigin(int y);
    void rect(int x, int y, int width, int height, Color color);
    void glyph(const BdfGlyph& glyph, int x, int baseline, Color color, int scale = 1);
    void flush(const DisplaySpace& space);
    void flush(int viewportWidth, int viewportHeight);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
