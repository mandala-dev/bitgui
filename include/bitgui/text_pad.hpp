#pragma once
#include "overlay_text.hpp"
#include <vector>
#include <string>

namespace bitgui {
// Optional pointer input for a single-line draft. SDL text input and the
// pad share the same string and UTF-8 byte offset.
class TextPad {
public:
    enum class Layout { text, identifier, native };
    enum class Action { edit, accept, cancel };
    void draw(Canvas& canvas, int width, int height, std::string_view title,
              std::string_view text, size_t caret, std::string_view accept, Layout layout = Layout::text);
    Action press(int x, int y, std::string& text, size_t& caret);
private:
    enum class Key { character, caps, back, left, right, expand, accept, cancel };
    struct Button { CalloutRow bounds; Key key; char character; };
    std::vector<Button> buttons;
    bool expanded = false, caps = false;
};
}
