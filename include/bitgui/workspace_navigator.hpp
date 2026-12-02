#pragma once
#include "tree_navigator.hpp"
#include <filesystem>

namespace bitgui {

// A single directory listing, suitable for a searchable tree navigator.
// Directory traversal is explicit, including for links to directories.
class WorkspaceNavigator {
public:
    using Path = std::filesystem::path;
    struct Entry { Path path; std::string label; bool directory; };
    // A folder opens in place. Choosing a file returns it to the host.
    // Setting a root uses a directory itself or the containing folder of a file.
    Path choose(TreeNavigator& tree, Path& root, bool setRoot);
    void draw(TreeNavigator& tree, Canvas& canvas, int width, int height, Color accent, bool searching) const;
    void read(const Path& directory, const std::function<bool(const Path&)>& acceptsFile);
    TreeModel model() const;
    const Entry& at(int index) const { return entries.at(index); }
    const Path& folder() const { return location; }
private:
    Path location;
    std::function<bool(const Path&)> filter;
    std::vector<Entry> entries;
};
} // namespace bitgui
