#pragma once
#include "canvas.hpp"
#include <functional>
#include <SDL3/SDL.h>

namespace bitgui {

struct ConsoleReply { std::string text; bool incomplete; };
using Submit = std::function<ConsoleReply(const std::string&)>;

class Console {
    std::vector<std::string> transcript, history;
    std::string input, draft;
    size_t cursor = 0, historyIndex = 0;
    int offset = 0;

  public:
    bool open = false;
    void append(std::string_view text);
    void scroll(int lines);
    void key(SDL_Keycode key, SDL_Keymod modifiers, const Submit& submit);
    void draw(bitgui::Canvas& canvas, int width, int height, const std::string& title);
};

} // namespace bitgui
