#include "bitgui/display_space.hpp"
#include <algorithm>
#include <cmath>

namespace bitgui {
DisplaySpace DisplaySpace::fromWindow(SDL_Window* window) {
    DisplaySpace s{};
    SDL_GetWindowSizeInPixels(window, &s.pixelWidth, &s.pixelHeight);
    SDL_GetWindowSize(window, &s.windowWidth, &s.windowHeight);
    float scale = SDL_GetWindowDisplayScale(window);
    if (!(scale > 0) || !std::isfinite(scale))
        scale = s.windowWidth > 0 ? float(s.pixelWidth) / s.windowWidth : 1.f;
    scale = std::max(1.f, scale);
    s.width = std::max(1, int(std::lround(s.pixelWidth / scale)));
    s.height = std::max(1, int(std::lround(s.pixelHeight / scale)));
    return s;
}
int DisplaySpace::inputX(float x) const { return int(std::floor(x * width / std::max(1, windowWidth))); }
int DisplaySpace::inputY(float y) const { return height - 1 - int(std::floor(y * height / std::max(1, windowHeight))); }
int DisplaySpace::framebufferX(int x) const { return int(std::lround(double(x) * pixelWidth / width)); }
int DisplaySpace::framebufferY(int y) const { return int(std::lround(double(y) * pixelHeight / height)); }
}
