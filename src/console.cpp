#include "bitgui/console.hpp"
#include "bitgui/text_edit.hpp"

#include <bitgui/overlay_text.hpp>
#include <algorithm>
#include <cctype>
#include <sstream>

namespace bitgui {

void Console::append(std::string_view text) {
    if (input.size() + text.size() > 65536)
        return;
    input.insert(cursor, text);
    cursor += text.size();
    offset = 0;
}

void Console::scroll(int lines) {
    offset = std::clamp(offset + lines, 0, static_cast<int>(transcript.size()));
}

void Console::key(SDL_Keycode key, SDL_Keymod modifiers, const Submit& submit) {
    if (editTextKey(input, cursor, key)) return;
    switch (key) {
    case SDLK_PAGEUP:
        scroll(5);
        break;
    case SDLK_PAGEDOWN:
        scroll(-5);
        break;
    case SDLK_V:
        if (modifiers & SDL_KMOD_CTRL) {
            auto *text = SDL_GetClipboardText();
            if (text) {
                append(text);
                SDL_free(text);
            }
        }
        break;
    case SDLK_UP:
    case SDLK_DOWN:
        if (historyIndex == history.size())
            draft = input;
        if (key == SDLK_UP && historyIndex)
            --historyIndex;
        if (key == SDLK_DOWN && historyIndex < history.size())
            ++historyIndex;
        input = historyIndex == history.size() ? draft : history[historyIndex];
        cursor = input.size();
        break;
    case SDLK_KP_ENTER:
    case SDLK_RETURN: {
        if (modifiers & SDL_KMOD_SHIFT) {
            append("\n");
            break;
        }
        if (input.empty())
            break;
        std::string result;
        try {
            auto reply = submit(input);
            if (reply.incomplete) {
                append("\n");
                break;
            }
            result = std::move(reply.text);
        } catch (const std::exception &e) {
            result = std::string("Error: ") + e.what();
        }
        std::istringstream lines("> " + input + "\n" + result);
        for (std::string line; std::getline(lines, line);)
            transcript.push_back(std::move(line));
        if (transcript.size() > 256)
            transcript.erase(transcript.begin(), transcript.end() - 256);
        if (history.empty() || history.back() != input)
            history.push_back(input);
        if (history.size() > 64)
            history.erase(history.begin());
        historyIndex = history.size();
        cursor = 0;
        input.clear();
        draft.clear();
        offset = 0;
        break;
    }
    default:
        break;
    }
}

namespace {
void drawSource(bitgui::Canvas& canvas, const std::string &line, int width, int y) {
    int x = 12;
    size_t i = 0;
    while (i < line.size() && x < width - 12) {
        size_t begin = i++;
        unsigned char c = line[begin];
        bitgui::Color ink;
        if (c == '"') {
            while (i < line.size()) {
                char next = line[i++];
                if (next == '\\' && i < line.size())
                    ++i;
                else if (next == '"')
                    break;
            }
            ink = {.96f, .80f, .44f};
        } else if (std::isalnum(c) || c == '-') {
            while (i < line.size() &&
                   (std::isalnum(static_cast<unsigned char>(line[i])) || line[i] == '-' || line[i] == '!'))
                ++i;
            ink = {.37f, .91f, .92f};
        } else {
            while (i < line.size() && (static_cast<unsigned char>(line[i]) & 0xc0) == 0x80)
                ++i;
            ink = {.89f, .91f, .93f};
        }
        x = drawBdfLine(canvas, std::string_view(line).substr(begin, i - begin), x, width - 12, y, ink);
    }
}
} // namespace
void Console::draw(bitgui::Canvas& canvas, int width, int height,
                         const std::string& title) {
    const auto& font = canvas.font();
    const int line = std::max(1, font.ascent + font.descent + 4);
    int rows = std::clamp((height / 2 - 16) / line, 2, 14);
    canvas.tooltip(0,height-rows*line-16,width,rows*line+16,"Enter runs the command; Up recalls history");
    canvas.rect(0, height - rows * line - 16, width, rows * line + 16, {.04f, .07f, .10f, .94f});
    int y = height - 8 - font.ascent;
    constexpr bitgui::Color titleColor{.92f, .85f, .55f};
    drawBdfLine(canvas, title + " | Enter run   Shift+Enter newline   Up history   Esc close", 12, width - 12,
                y, titleColor);
    std::string edit = input;
    edit.insert(cursor, "|");
    std::vector<std::string> lines(transcript);
    std::istringstream prompt("> " + edit);
    for (std::string row; std::getline(prompt, row);)
        lines.push_back(std::move(row));
    int end = static_cast<int>(lines.size()) - offset;
    for (int i = std::max(0, end - rows + 1); i < end; ++i)
        drawSource(canvas, lines[i], width, y -= line);
}

} // namespace bitgui
