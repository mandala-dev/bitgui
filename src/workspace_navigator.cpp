#include "bitgui/workspace_navigator.hpp"
#include <SDL3/SDL.h>
#include <algorithm>

namespace bitgui {
void WorkspaceNavigator::read(const Path& directory, const std::function<bool(const Path&)>& acceptsFile) {
    auto next = std::filesystem::absolute(directory).lexically_normal();
    if (!next.has_filename() && next != next.root_path()) next = next.parent_path();
    std::vector<Entry> items;
    for (const auto& entry : std::filesystem::directory_iterator(next)) {
        std::error_code error;
        const bool folder = entry.is_directory(error);
        if (!folder && (!entry.is_regular_file(error) || !acceptsFile(entry.path()))) continue;
        items.push_back({entry.path(), entry.path().filename().u8string(), folder});
    }
    std::sort(items.begin(), items.end(), [](const Entry& a, const Entry& b) {
        if (a.directory != b.directory) return a.directory;
        const int cmp = SDL_strcasecmp(a.label.c_str(), b.label.c_str());
        return cmp ? cmp < 0 : a.label < b.label;
    });
    if (next != next.root_path()) items.insert(items.begin(), {next.parent_path(), "..", true});
    filter = acceptsFile;
    entries.swap(items);
    location.swap(next);
}

WorkspaceNavigator::Path WorkspaceNavigator::choose(TreeNavigator& tree, Path& root, bool setRoot) {
    if (tree.current() < 0) return {};
    const auto entry = at(tree.current());
    if (!entry.directory && !setRoot) return entry.path;
    const bool aboveRoot = entry.label == ".." && location == root;
    read(entry.directory ? entry.path : entry.path.parent_path(), filter);
    tree = TreeNavigator{};
    tree.refresh(model());
    if (setRoot || aboveRoot) root = location;
    return {};
}

void WorkspaceNavigator::draw(TreeNavigator& tree, Canvas& canvas, int width, int height,
                              Color accent, bool searching) const {
    tree.draw(canvas, width, height, model(), [](int) { return false; }, accent,
              searching ? "Find file: " : location.u8string() + "  ",
              searching ? "Type to filter   Enter open   Esc browse" :
                          "Enter open   Backspace up   W set root   Ctrl+F find   Esc close",
              "No folders or supported files", searching, TreeAnchor::top);
}

TreeModel WorkspaceNavigator::model() const {
    return {entries.size(), [this](size_t i) {
        const auto& entry = entries[i];
        return TreeItem{entry.label, -1, entry.directory ? U'/' : U' '};
    }};
}
} // namespace bitgui
