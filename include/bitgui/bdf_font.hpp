#pragma once

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include <utility>

namespace bitgui {

struct BdfGlyph {
    int advance = 0, width = 0, height = 0, x = 0, y = 0;
    std::vector<std::string> bitmap;
};

struct BdfFont {
    int ascent = 0, descent = 0;
    int defaultChar = '?';
    std::unordered_map<unsigned, BdfGlyph> glyphs;

    static BdfFont load(const std::filesystem::path& path) {
        std::ifstream in(path);
        std::string line;
        if (!std::getline(in, line) || line.rfind("STARTFONT ", 0) != 0)
            throw std::runtime_error("Invalid BDF font");
        BdfFont font;
        BdfGlyph glyph;
        int encoding = -1;
        bool bitmap = false;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (bitmap && line != "ENDCHAR") {
                if (glyph.bitmap.size() >= static_cast<size_t>(glyph.height) ||
                    line.size() != static_cast<size_t>(2 * ((glyph.width + 7) / 8)) ||
                    line.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
                    throw std::runtime_error("Invalid BDF bitmap");
                glyph.bitmap.push_back(line);
                continue;
            }
            std::istringstream row(line);
            std::string key;
            row >> key;
            if (key == "FONTBOUNDINGBOX") {
                int width, height, x, y;
                if (row >> width >> height >> x >> y && height >= 0 && height <= 256 &&
                    y >= -256 && y <= 256) {
                    if (!font.ascent) font.ascent = height + y;
                    if (!font.descent) font.descent = -y;
                }
            } else if (key == "FONT_ASCENT") row >> font.ascent;
            else if (key == "FONT_DESCENT") row >> font.descent;
            else if (key == "DEFAULT_CHAR") row >> font.defaultChar;
            else if (key == "STARTCHAR") { glyph = {}; encoding = -1; }
            else if (key == "ENCODING") row >> encoding;
            else if (key == "DWIDTH") row >> glyph.advance;
            else if (key == "BBX") {
                if (!(row >> glyph.width >> glyph.height >> glyph.x >> glyph.y) ||
                    glyph.width < 0 || glyph.width > 256 || glyph.height < 0 || glyph.height > 256 ||
                    glyph.x < -256 || glyph.x > 256 || glyph.y < -256 || glyph.y > 256)
                    throw std::runtime_error("Invalid BDF glyph bounds");
            } else if (key == "BITMAP") bitmap = true;
            else if (key == "ENDCHAR") {
                if (!bitmap || glyph.bitmap.size() != static_cast<size_t>(glyph.height) ||
                    glyph.advance < 0 || glyph.advance > 256)
                    throw std::runtime_error("Invalid BDF glyph");
                if (encoding >= 0) font.glyphs.insert_or_assign(encoding, std::move(glyph));
                bitmap = false;
            } else if (key == "ENDFONT") {
                if (font.glyphs.empty() || font.ascent <= 0 || font.ascent > 256 ||
                    font.descent < 0 || font.descent > 256)
                    throw std::runtime_error("Invalid BDF font metrics");
                return font;
            }
        }
        throw std::runtime_error("Incomplete BDF font");
    }

    const BdfGlyph* find(unsigned codepoint) const {
        auto it = glyphs.find(codepoint);
        if (it == glyphs.end()) it = glyphs.find(defaultChar);
        if (it == glyphs.end()) it = glyphs.find('?');
        return it == glyphs.end() ? nullptr : &it->second;
    }
};

} // namespace bitgui
