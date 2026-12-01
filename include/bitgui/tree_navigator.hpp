#pragma once
#include "canvas.hpp"

#include <functional>
#include <string_view>

#include <unordered_set>

namespace bitgui {

struct TreeItem { const std::string& name; int parent; char32_t icon; };
struct TreeModel {
    size_t size;
    std::function<TreeItem(size_t)> item; // Parents precede children.
};

class TreeNavigator {
    struct Row {
        int node, depth;
        bool branch, expanded, matches;
    };

    std::string query;
    std::vector<Row> rows;
    std::unordered_set<int> collapsed, searchCollapsed;
    int cursor = 0;
    int scroll = 0;

public:
    void refresh(const TreeModel& scene, int prefer = -1);
    void append(const TreeModel& scene, const char* text);
    void backspace(const TreeModel& scene);
    void move(int delta);
    void branch(const TreeModel& scene, bool right);
    int current() const;
    const std::string& searchQuery() const { return query; }
    void findNext(const TreeModel& scene, const std::string& text, int from, int direction);
    void draw(bitgui::Canvas& canvas, int width, int height,
              const TreeModel& scene, const std::function<bool(int)>& selected, Color accent);
};

} // namespace bitgui
