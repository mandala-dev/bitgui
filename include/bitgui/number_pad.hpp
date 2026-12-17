#pragma once
#include "hud_control.hpp"
#include <SDL3/SDL_keycode.h>
#include <optional>
#include <vector>
#include <utility>
#include <string>

namespace bitgui {
// A compact decimal keypad with identical physical-key and pointer actions.
class NumberPad {
  public:
    enum class Action { edit, accept, cancel, option };
    explicit NumberPad(float initial);
    void draw(Canvas &canvas, CalloutRow bounds) const;
    Action press(int x, int y, CalloutRow bounds);
    Action key(SDL_Keycode key);
    std::optional<float> number() const;
    void selectAll() { replace = true; caret = text.size(); }
    const std::string &value() const { return text; }

  private:
    friend class NumberFields;
    std::string text;
    size_t caret = 0;
    bool replace = true;
    Action input(char c);
};

// One draft per component and a single keypad. The caller commits all
// components together only after accept and validation.
class NumberFields {
  public:
    struct Field {
        std::string label;
        NumberPad pad;
        CalloutRow bounds{};
        // An optional compact label is for display only. Parsing the label
        // back into the field would lose precision on unchanged components.
        float initial;
        std::string compact;
        Field(std::string label, float value, std::string display = {})
            : label(std::move(label)), pad(value), initial(value), compact(std::move(display)) {}
    };
    using Action = NumberPad::Action;
    NumberFields(std::string title, std::vector<Field> fields, std::string option = {});
    // Row labels split the fields into equal groups, in Tab order.
    void setRows(std::vector<std::string> labels);
    void draw(Canvas &canvas, int width, int height, std::string_view summary = {});
    Action key(SDL_Keycode key, SDL_Keymod mod);
    Action press(int x, int y);
    bool hasOption() const { return !option.empty(); }
    size_t size() const { return fields.size(); }
    std::optional<float> number(size_t i) const { return fields.at(i).pad.number(); }
    std::string_view label(size_t i) const { return fields.at(i).label; }
    void focus(size_t index);

  private:
    std::string title, option;
    std::vector<Field> fields;
    std::vector<std::string> rowLabels;
    size_t active = 0;
    CalloutRow keypad{}, optionRow{};
};
} // namespace bitgui
