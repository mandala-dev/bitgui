#pragma once
#include "overlay_text.hpp"

#include <SDL3/SDL_keycode.h>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bitgui {

std::string formatHudNumber(float value);

class NumericHudMenu {
public:
    struct Row {
        std::string label;
        float* value = nullptr;
        int indent = 0;
        bool selectable = true;
        Row(std::string_view label) : label(label) {}
        Row(std::string_view label, int indent, bool selectable) : label(label), indent(indent), selectable(selectable) {}
        Row(std::string_view label, float& number) : label(label), value(&number) {}
    };

    NumericHudMenu(std::string_view title, std::vector<Row> rows, std::string_view hint = {});
    bool choosing() const { return !rows.empty() && !rows.front().value; }
    void setLabel(size_t index, std::string label) { rows.at(index).label=std::move(label); }
    size_t choiceIndex() const { return active; }
    std::string_view choice() const { return rows.at(active).label; }
    void anchorTo(CalloutRow row) { anchor = row; }
    void setBottomInset(int height) { bottomInset = height; }
    CalloutRow selectedBounds() const;
    void highlight(std::string_view name);
    bool pick(int x, int y, const bitgui::BdfFont& font, int width, int height);
    void key(SDL_Keycode key, SDL_Keymod modifiers);
    void draw(bitgui::Canvas& canvas, int width, int height, Color accent) const;

private:
    bool commit();

    std::string title, hint;
    std::vector<Row> rows;
    size_t active = 0;
    CalloutRow anchor{};
    int bottomInset = 0;
    mutable CalloutRow firstRow{};
    mutable int firstVisible = 0;
    std::optional<std::string> draft;
    bool invalid = false;
};

} // namespace bitgui
