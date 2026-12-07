#pragma once
#include <SDL3/SDL_video.h>

namespace bitgui {
// Layout and input use bottom-left logical units. The GL viewport stays in pixels.
struct DisplaySpace {
    int pixelWidth, pixelHeight, windowWidth, windowHeight, width, height;
    static DisplaySpace fromWindow(SDL_Window* window);
    int inputX(float x) const;
    int inputY(float y) const;
    int framebufferX(int x) const;
    int framebufferY(int y) const;
};
}
