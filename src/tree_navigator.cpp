#include "bitgui/tree_navigator.hpp"
#include <bitgui/overlay_text.hpp>

#include <SDL3/SDL.h>
#include <algorithm>

namespace bitgui {

int TreeNavigator::current() const {
    return rows.empty() ? -1 : rows[cursor].node;
}

void TreeNavigator::refresh(const TreeModel& scene, int prefer) {
    const int previous = prefer >= 0 ? prefer : current();
    const int count = static_cast<int>(scene.size);
    // The scene stores parents before children, so one reverse pass finds
    // matching descendants and builds sibling lists in scene order.
    std::vector<int> firstChild(count, -1), nextSibling(count, -1);
    std::vector<bool> matches(count), included(count);
    int root = -1;
    for (int node = count - 1; node >= 0; --node) {
        const auto& object = scene.item(node);
        if (object.parent < -1 || object.parent >= node)
            throw std::invalid_argument("Tree parents must precede their children");
        matches[node] = query.empty() || SDL_strcasestr(object.name.c_str(), query.c_str());
        included[node] = included[node] || matches[node];
        auto& head = object.parent < 0 ? root : firstChild[object.parent];
        nextSibling[node] = head;
        head = node;
        if (object.parent >= 0 && included[node]) included[object.parent] = true;
    }
    rows.clear();
    const auto& folded = query.empty() ? collapsed : searchCollapsed;
    std::vector<std::pair<int, int>> pending;
    if (root >= 0) pending.emplace_back(root, 0);
    while (!pending.empty()) {
        const auto [node, depth] = pending.back();
        pending.pop_back();
        if (nextSibling[node] >= 0) pending.emplace_back(nextSibling[node], depth);
        if (!included[node]) continue;
        int child = firstChild[node];
        while (child >= 0 && !included[child]) child = nextSibling[child];
        const bool branch = child >= 0;
        const bool expanded = branch && !folded.count(node);
        rows.push_back({node, depth, branch, expanded, matches[node]});
        if (expanded) pending.emplace_back(child, depth + 1);
    }
    const auto selected = std::find_if(rows.begin(), rows.end(), [&](const Row& row) {
        return row.node == previous && row.matches;
    });
    const auto match = selected == rows.end()
        ? std::find_if(rows.begin(), rows.end(), [](const Row& row) { return row.matches; }) : selected;
    cursor = match == rows.end() ? 0 : static_cast<int>(match - rows.begin());
}

void TreeNavigator::append(const TreeModel& scene, const char* text) {
    query += text;
    searchCollapsed.clear();
    refresh(scene);
}

void TreeNavigator::backspace(const TreeModel& scene) {
    if (query.empty()) return;
    auto i = query.size() - 1;
    while (i > 0 && (static_cast<unsigned char>(query[i]) & 0xc0) == 0x80) --i;
    query.erase(i);
    searchCollapsed.clear();
    refresh(scene);
}

void TreeNavigator::findNext(const TreeModel& scene, const std::string& text, int from, int direction) {
    query = text;
    searchCollapsed.clear();
    refresh(scene);
    const int count = static_cast<int>(rows.size());
    if (!count) return;
    const auto previous = std::find_if(rows.begin(), rows.end(),
        [&](const Row& row) { return row.node == from; });
    int next = previous == rows.end() ? (direction > 0 ? count - 1 : 0)
                                      : static_cast<int>(previous - rows.begin());
    for (int i = 0; i < count; ++i) {
        next = (next + direction + count) % count;
        if (rows[next].matches) {
            cursor = next;
            break;
        }
    }
}

void TreeNavigator::move(int delta) {
    if (!rows.empty()) cursor = std::clamp(cursor + delta, 0, static_cast<int>(rows.size()) - 1);
}

void TreeNavigator::branch(const TreeModel& scene, bool right) {
    if (rows.empty()) return;
    const auto row = rows[cursor];
    auto& folded = query.empty() ? collapsed : searchCollapsed;
    if (right && row.expanded) {
        move(1);
    } else if (row.branch && right != row.expanded) {
        if (right) folded.erase(row.node);
        else folded.insert(row.node);
        refresh(scene);
        // Structural navigation can highlight a search ancestor.
        const auto match = std::find_if(rows.begin(), rows.end(), [&](const Row& entry) {
            return entry.node == row.node;
        });
        if (match != rows.end()) cursor = static_cast<int>(match - rows.begin());
    } else if (!right && row.depth > 0) {
        do { --cursor; } while (rows[cursor].depth >= row.depth);
    }
}

bool TreeNavigator::overPrompt(int x, int y) const {
    return visibleRows && x >= rowLeft && x < rowRight && y >= rowsTop && y < rowsTop + rowHeight;
}

bool TreeNavigator::pick(int x, int y) {
    if (!rowHeight || x < rowLeft || x >= rowRight || y >= rowsTop) return false;
    const int row = (rowsTop - 1 - y) / rowHeight;
    if (row >= visibleRows || scroll + row >= static_cast<int>(rows.size())) return false;
    cursor = scroll + row;
    return true;
}

int TreeNavigator::draw(bitgui::Canvas& canvas, int width, int height, const TreeModel& scene,
                          const std::function<bool(int)>& selected, Color accent, std::string_view prompt,
                          std::string_view help, std::string_view empty, bool caretVisible, TreeAnchor anchor, std::string_view promptHint) {
    const auto& font = canvas.font();
    const int panelWidth = std::min(560, width - 32);
    const int line = font.ascent + font.descent + 4;
    const int shown = std::clamp((height - 48) / line - 2, 0, 12);
    visibleRows = 0;
    if (panelWidth < 100 || shown == 0) return 0;
    const int visible = std::min(shown, std::max(1, static_cast<int>(rows.size())));
    const int panelHeight = (visible + 2) * line + 16;
    const int x = (width - panelWidth) / 2, y = anchor == TreeAnchor::top ? height - 16 - panelHeight : (height - panelHeight) / 2;
    scroll = std::clamp(scroll, 0, std::max(0, static_cast<int>(rows.size()) - visible));
    scroll = std::clamp(scroll, std::max(0, cursor - visible + 1), cursor);

    rowLeft = x; rowRight = x + panelWidth; rowHeight = line; visibleRows = visible;
    rowsTop = y + panelHeight - 8 - line;
    canvas.tooltip(x,y,panelWidth,panelHeight,{});
    canvas.tooltip(x,y+panelHeight-8-line,panelWidth,line,promptHint);
    canvas.rect(x, y, panelWidth, panelHeight, {.055f, .085f, .11f, .80f});
    if (!rows.empty()) {
        const int activeY = y + panelHeight - 8 - (cursor - scroll + 2) * line;
        canvas.rect(x + 6, activeY, panelWidth - 12, line, {.12f, .51f, .59f, .52f});
    }

    bitgui::Color ink{};
    const int right = x + panelWidth - 12;
    const int firstBaseline = y + panelHeight - 9 - font.ascent;
    auto text = [&](std::string_view value, int x, int baseline) {
        return drawBdfLine(canvas, value, x, right, baseline, ink);
    };
    ink = {accent.b, accent.g, accent.r};
    const int caret = text(std::string(prompt) + query, x + 12, firstBaseline);
    if (caretVisible && caret < right) {
        canvas.rect(caret, firstBaseline - 1, 1, font.ascent + 1, ink);
    }
    if (rows.empty()) {
        ink = {.66f, .73f, .77f};
        text(query.empty() ? empty : "No matches", x + 12, firstBaseline - line);
    }
    for (int i = 0; i < visible && scroll + i < static_cast<int>(rows.size()); ++i) {
        const auto& row = rows[scroll + i];
        const auto& object = scene.item(row.node);
        const int baseline = firstBaseline - (i + 1) * line;
        const int left = x + 12 + std::min(row.depth, 12) * std::min(13, panelWidth / 24);
        if (row.matches || scroll + i == cursor) ink = {.86f, .94f, .97f};
        else ink = {.59f, .68f, .74f};
        text(row.branch ? (row.expanded ? "-" : "+") : "", left, baseline);
        if (selected(row.node))
            ink = accent;
        int nameX = left + 15;
        const auto glyph = font.glyphs.find(object.icon);
        if (glyph != font.glyphs.end()) {
            if (nameX + glyph->second.width <= right)
                canvas.glyph(glyph->second, nameX, baseline, ink);
            nameX += glyph->second.advance + 3;
        }
        bool clipped;
        drawBdfLine(canvas, object.name, nameX, right, baseline, ink, &clipped);
        if (clipped) canvas.tooltip(x,baseline-font.descent-3,panelWidth,line,object.name);
    }
    ink = {.62f, .74f, .79f};
    text(help, x + 12, y + 8 + font.descent);
    return y;
}

} // namespace bitgui
