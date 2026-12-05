#pragma once
#include "bdf_font.hpp"
#include <memory>

namespace bitgui {
struct Color { float r, g, b, a = 1.f; };

// Coordinates are framebuffer pixels measured from the viewport's bottom left.
class Canvas {
public:
    explicit Canvas(BdfFont font);
    ~Canvas();
    const BdfFont& font() const;
    void rect(int x, int y, int width, int height, Color color);
    void glyph(const BdfGlyph& glyph, int x, int baseline, Color color, int scale = 1);
    void flush(int viewportWidth, int viewportHeight);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
