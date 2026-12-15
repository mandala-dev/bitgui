#include "bitgui/text_pad.hpp"
#include "bitgui/text_edit.hpp"

#include <algorithm>

namespace bitgui {
void TextPad::draw(Canvas& canvas, int width, int height, std::string_view title,
                   std::string_view text, size_t caret, std::string_view accept, Layout layout) {
    buttons.clear();
    const bool native = layout == Layout::native;
    const bool show = expanded && !native;
    const int rows = show ? 6 : 1;
    const int w = std::min(width, show ? 480 : 320);
    const int header = 2 * (canvas.font().ascent + canvas.font().descent) + 32;
    const int h = std::clamp((height-header)/rows, 1, 42);
    const int left = (width-w)/2, bottom = std::max(0,(height-header-rows*h)/2);
    drawCalloutColumn(canvas,{title,text},width,bottom+rows*h+header,0,
                      CalloutAnchor::center,w,CalloutCaret{caret,1});
    canvas.rect(left,bottom,w,rows*h,{.035f,.055f,.07f,.94f});
    auto button = [&](int row, int i, int count, Key key, std::string_view label, char ch = 0) {
        const int x = left + w*i/count;
        const CalloutRow box{x,bottom+h*row,left+w*(i+1)/count-x,h};
        buttons.push_back({box,key,ch});
        canvas.rect(x+1,box.y+1,box.width-1,h-1,{.09f,.12f,.16f});
        const bool accent = key==Key::accept || (key==Key::caps && caps);
        const int center = x + std::max(0,box.width-measureBdfLine(canvas.font(),label))/2;
        const int baseline = box.y+(h-canvas.font().ascent+canvas.font().descent)/2;
        bool clipped;
        drawBdfLine(canvas,label,center,x+box.width,baseline,
                    accent ? Color{.22f,.93f,1} : Color{.85f,.94f,.98f},&clipped);
        const auto hint = key==Key::left ? "Move caret left" : key==Key::right ? "Move caret right" :
            key==Key::back ? "Erase previous character" : key==Key::expand ? (show ? "Hide keyboard" : "Show keyboard") :
            key==Key::cancel ? "Cancel (Esc)" : key==Key::accept ? "Confirm (Enter)" : "";
        canvas.tooltip(box.x,box.y,box.width,box.height,clipped ? label : std::string_view(hint));
    };
    const int actions = native ? 2 : 3;
    button(0,0,actions,Key::accept,accept);
    if (!native) button(0,1,actions,Key::expand,show ? "Hide keys" : "Keys");
    button(0,actions-1,actions,Key::cancel,"Cancel");
    if (!show) return;

    constexpr std::string_view letters[] = {"1234567890","qwertyuiop","asdfghjkl_","zxcvbnm-./"};
    for (int r=0; r<4; ++r) {
        auto line = letters[r];
        if (layout==Layout::identifier && r==3) line.remove_suffix(2);
        for (int i=0; i<int(line.size()); ++i) {
            char ch = line[i];
            if (caps && ch>='a' && ch<='z') ch = char(ch-'a'+'A');
            button(5-r,i,int(line.size()),Key::character,{&ch,1},ch);
        }
    }
    const int controls = layout==Layout::identifier ? 4 : 5;
    button(1,0,controls,Key::caps,"Caps");
    button(1,1,controls,Key::left,"<");
    button(1,2,controls,Key::right,">");
    if (layout==Layout::text) button(1,3,controls,Key::character,"Space",' ');
    button(1,controls-1,controls,Key::back,"Back");
}

TextPad::Action TextPad::press(int x, int y, std::string& text, size_t& caret) {
    for (const auto& button : buttons) {
        if (!button.bounds.contains(x,y)) continue;
        switch (button.key) {
        case Key::accept: return Action::accept;
        case Key::cancel: return Action::cancel;
        case Key::expand: expanded = !expanded; break;
        case Key::caps: caps = !caps; break;
        case Key::left: editTextKey(text,caret,SDLK_LEFT); break;
        case Key::right: editTextKey(text,caret,SDLK_RIGHT); break;
        case Key::back: editTextKey(text,caret,SDLK_BACKSPACE); break;
        case Key::character:
            text.insert(caret,1,button.character);
            ++caret;
            break;
        }
        break;
    }
    return Action::edit;
}
}
