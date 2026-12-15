#pragma once
#include "canvas.hpp"

#include <array>
#include <optional>
#include <SDL3/SDL.h>

namespace bitgui {

using Swatch = std::array<float, 4>;
using ColorPalette = std::array<std::optional<Swatch>, 12>;
struct PickerValue { int components; Swatch values; };

class ColorPicker {
public:
    enum class Action { none, apply, store, clear, cancel };
    ColorPicker(PickerValue initial, const ColorPalette& palette);
    size_t slot = 0;
    PickerValue value;
    void draw(bitgui::Canvas& canvas, int width, int height) const;
    Action press(int x, int y, const bitgui::BdfFont& font, int width, int height);
    void drag(int x, int width);
    void release() { dragging = false; }
    Action key(SDL_Keycode key);
private:
    const ColorPalette* projectPalette;
    std::array<float,3> hsv{};
    bool useHsv = true;
    int channel = 0;
    void readRgb();
    void recall();
    void adjust(float component);
    float current() const;
    bool dragging = false;
};

} // namespace bitgui
