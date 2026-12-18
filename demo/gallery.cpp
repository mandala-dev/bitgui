#include "bitgui/tooltips.hpp"
#include <bitgui/transform_gizmo.hpp>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <GLES3/gl3.h>

#include <bitgui/color_picker.hpp>
#include <bitgui/number_pad.hpp>
#include <bitgui/console.hpp>
#include <bitgui/hud_control.hpp>
#include <bitgui/navigation_toolbar.hpp>
#include <bitgui/numeric_hud_menu.hpp>
#include <bitgui/text_edit.hpp>
#include <bitgui/text_pad.hpp>
#include <bitgui/text_panel.hpp>
#include <bitgui/timeline.hpp>
#include <bitgui/viewport_bar.hpp>
#include <bitgui/workspace_navigator.hpp>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>

namespace {
using namespace bitgui;
namespace fs = std::filesystem;
constexpr Color ink{.87f, .92f, .93f}, muted{.55f, .66f, .69f}, amber{1, .66f, .30f};
constexpr int header = 44, last = 120;
enum Page { scope, numbers, palette, tree, workspace, terminal, notes, gizmos, pages };
constexpr const char *labels[] = {"Scope", "Parameters", "Palette", "Tree", "Files", "Console", "Notes", "Gizmo"};
using Button = ViewportBar::Button;
using Row = NumericHudMenu::Row;

struct Signal {
    float cycles, level;
    int wave, frame;
    double sample(double position) const {
        const double phase = (position * std::min(cycles, 100.f) + frame / double(last)) * 6.2831853;
        const double sine = std::sin(phase);
        if (wave == 1)
            return level * std::asin(sine) / 1.5707963;
        if (wave == 2)
            return sine >= 0 ? level : -level;
        return level * sine;
    }
    bool matches(const Signal &other) const {
        return cycles == other.cycles && level == other.level && wave == other.wave && frame == other.frame;
    }
};

struct Gallery {
    SDL_Window *window;
    Canvas ui;
    Page page = scope;
    bool grid = true, playing = false, chrome = true, scrubbing = false, searching = false, editing = false;
    int gain = 2, frame = 36, selected = 2;
    float cycles = 3, amplitude = 1;
    Color accent{.28f, .86f, .76f};
    ColorPalette swatches{};
    std::optional<ColorPicker> picker;
    std::optional<NumberFields> parameters;
    NumericHudMenu waves{"Wave shape", {Row("Sine"), Row("Triangle"), Row("Pulse")}};
    bool choosingWave = false;
    int wave = 0;
    Signal reference{6, .38f, 0, 85};
    bool displayMenu = false, showReference = true, compactTools = false;
    Signal signal() const { return {cycles, std::min(1.f, amplitude * (.25f + .24f * gain)), wave, frame}; }
    NavigationToolbar navigation(int w, int h) const {
        using Layout = NavigationToolbar::Layout;
        return NavigationToolbar(w, h - header, 1, compactTools ? Layout::selectOrbit : Layout::allTools);
    }
    std::string waveName = "Sine";
    std::string name = "Oscillator A", message;
    TextPad pad;
    std::string draft;
    size_t caret = 0;
    NavigationTool tool = NavigationTool::select;
    ViewportBarInput barInput;
    Tooltips tips;
    bool controlLabels=false, leftHanded=false, multiSelect=false;
    enum class Control { grid, gain, wave, name, reference, compact, labels, handedness };
    HudControlPointer<Control> pointer;
    TimelineView view;
    TreeNavigator nodes, files;
    std::vector<std::string> names{"Patch",        "Sources", "Oscillator A",
                                   "Oscillator B", "Mixer",   "Master output"};
    WorkspaceNavigator folders;
    fs::path root = fs::current_path();
    Console console;
    TextPanel help{"BitGUI  /  Field notes\n\n"
                   "The scope is drawn with the same bitmap canvas as the controls.\n"
                   "Choose a waveform, change its gain, or rename the signal.\n"
                   "Tap the bottom mode button to switch between Pick and Orbit.\n\n"
                   "The floppy (S) captures the trace as a session reference.\n"
                   "The window button opens reference (V) and compact toolbar (C) toggles.\n\n"
                   "Transport\nSpace starts playback. Drag the ruler to seek.\n"
                   "Wheel over the timeline to zoom; hold Shift to pan.\n\n"
                   "Widget pages\nF1-F8 switch pages. Escape returns to the scope.\n"
                   "The parameter menu accepts positive numbers.\n"
                   "Use the palette to store, recall and apply trace colors.\n"
                   "Type in the tree to filter. In Files, Ctrl+F starts a search.\n"
                   "The file browser only lists and selects paths.\n"
                   "In the console, type help and press Enter. Up recalls a command.\n\n"
                   "Rendering\nAll text comes from a BDF atlas. Resize the window to see\n"
                   "the same logical controls scale into its framebuffer."};

    Gallery(SDL_Window *w, const fs::path &font) : window(w), ui(BdfFont::load(font)) {
        swatches[0] = Swatch{accent.r, accent.g, accent.b, 1};
        swatches[1] = Swatch{amber.r, amber.g, amber.b, 1};
        swatches[2] = Swatch{.76f, .56f, .96f, 1};
        nodes.refresh(model(), selected);
        console.append("help");
        console.key(SDLK_RETURN, SDL_KMOD_NONE, [&](const std::string &line) { return submit(line); });
    }
    TreeModel model() const {
        return {names.size(), [this](size_t i) {
                    constexpr int parent[] = {-1, 0, 1, 1, 0, 4};
                    return TreeItem{names[i], parent[i], U' '};
                }};
    }
    void textInput() {
        if (editing || page == terminal || page == tree || (page == workspace && searching))
            SDL_StartTextInput(window);
        else
            SDL_StopTextInput(window);
    }
    void open(Page next) {
        page = next;
        displayMenu = false;
        editing = choosingWave = searching = scrubbing = false;
        pointer.cancel();
        barInput.reset();
        if (picker)
            picker->release();
        if (page == numbers) {
            parameters.emplace("Oscillator   |   Tab to switch", std::vector<NumberFields::Field>{{"Cycles",cycles},{"Amplitude",amplitude}});
            parameters->setRows({"Wave", "Output"});
        }
        if (page == palette)
            picker.emplace(PickerValue{4, {accent.r, accent.g, accent.b, 1}}, swatches);
        if (page == workspace && folders.folder().empty()) {
            folders.read(root, [](const fs::path &) { return true; });
            files.refresh(folders.model());
        }
        textInput();
    }
    ConsoleReply submit(const std::string &line) {
        if (line == "play")
            playing = true;
        else if (line == "pause")
            playing = false;
        else if (line == "grid")
            grid = !grid;
        else if (line == "help")
            return {"play / pause   control transport\ngrid           toggle scope grid\nframe          read "
                    "the playhead",
                    false};
        else if (line != "frame")
            return {"Unknown command. Type help.", false};
        return {"Frame " + std::to_string(frame) + (playing ? "  playing" : "  paused") +
                    (grid ? "  grid on" : "  grid off"),
                false};
    }
    void renameAction(TextPad::Action action) {
        if (action == TextPad::Action::edit) return;
        if (action == TextPad::Action::accept) name = draft;
        editing = false;
        textInput();
    }
    void pickerAction(ColorPicker::Action a) {
        if (a == ColorPicker::Action::cancel) open(scope);
        if (a == ColorPicker::Action::store)
            swatches[picker->slot] = picker->value.values;
        if (a == ColorPicker::Action::clear)
            swatches[picker->slot].reset();
        if (a == ColorPicker::Action::apply) {
            const auto v = picker->value.values;
            accent = {v[0], v[1], v[2], v[3]};
            open(scope);
        }
    }
    HudControl widget(Control id, int w, int h) const {
        if (id == Control::reference || id == Control::compact || id==Control::labels || id==Control::handedness)
            return HudControl(bar(w, h).pullUpRow(Button::window, 160, 40, id == Control::handedness ? 3 : id == Control::labels ? 2 : id == Control::reference ? 1 : 0));
        const int right = w - 164, top = h - header - 26;
        return HudControl({right, top - 44 * (1 + int(id)), 150, 40});
    }
    static ViewportBar::Help describe(Button b) {
            switch(b){
            case Button::multiSelect:return {{}, "Toggle multiple selection"};
            case Button::mode:return {{}, "Tap to switch between Pick and Orbit"};
            case Button::gamepad:return {"Transport","Play or pause the signal (Space)"};
            case Button::save:return {"Capture","Capture reference trace (S)"};
            case Button::more:return {"Parameters","Oscillator parameters (F2)"};
            case Button::zoomExtents:return {"Zoom extents","Fit the whole timeline"};
            case Button::focus:return {"Reset view","Reset timeline view"};
            default:return {};
            }
        }
    ViewportBar bar(int w, int h) const {
        ViewportBar b(w, h, chrome, false, 1, multiSelect);
        b.setMirrored(leftHanded);
        if (chrome) {
            const bool changed = !reference.matches(signal());
            b.append(Button::zoomExtents);
            b.appendTrailing(Button::save, true, changed, changed);
            b.appendTrailing(Button::window, false, true, displayMenu);
            b.append(Button::more);
        }
        if (controlLabels) b.reserveLabels(ui.font(),barInput.selecting(),describe);
        return b;
    }
    void line(std::string_view s, int x, int y, int right, Color color) {
        drawBdfLine(ui, s, x, right, y, color);
    }
    void drawSignal(int w, int h) {
        const int base = chrome ? bar(w,h).occupiedHeight() : 0;
        const int tracks = timelineHeight + 2 * keyTrackHeight;
        const int l = 24, r = w - 188, b = base + tracks + 34, t = h - header - 80;
        if (r > l && t > b) {
            ui.rect(l, b, r - l, t - b, {.055f, .104f, .114f});
            if (grid) {
                for (int i = 1; i < 12; ++i)
                    ui.rect(l + (r - l) * i / 12, b, 1, t - b, {.11f, .19f, .20f});
                for (int i = 1; i < 6; ++i)
                    ui.rect(l, b + (t - b) * i / 6, r - l, 1, {.11f, .19f, .20f});
            }
            const Signal current = signal();
            const int mid = (t + b) / 2;
            for (int x = l; x < r; ++x) {
                const double position = double(x - l) / (r - l);
                if (showReference)
                    ui.rect(x, mid + int((t - b) * .42 * reference.sample(position)), 1, 2, amber);
                ui.rect(x, mid + int((t - b) * .42 * current.sample(position)), 1, 3, accent);
            }
            const auto box = HudControl::readoutColumn(ui,{l,t,r-l-96,h-header-t-6},
                {{"Signal:",name},{"Shape:",waveName}});
            if (showReference && box.width)
                HudControl({box.x+box.width+4,box.y+box.height-32,92,32}).choice(ui,"Reference",false,true);
        }
    }
    void drawScope(int w, int h) {
        const int base = chrome ? bar(w,h).occupiedHeight() : 0;
        const int tracks = timelineHeight + 2 * keyTrackHeight;
        for (auto id : {Control::grid, Control::gain, Control::wave, Control::name}) {
            auto c = widget(id, w, h);
            switch (id) {
            case Control::grid:
                c.toggle(ui, "Grid", grid);
                break;
            case Control::gain:
                c.slider(ui, "Gain " + std::to_string(gain + 1), gain, 5,"Adjust signal gain");
                break;
            case Control::wave:
                c.button(ui, "Shape  " + waveName);
                break;
            case Control::compact:
            case Control::handedness:
            case Control::labels:
            case Control::reference:
                break;
            case Control::name:
                c.button(ui, "Rename signal");
                break;
            }
        }
        navigation(w, h).draw(ui, tool, accent);
        const TimelineScale scale(w, last, view);
        ui.setVerticalOrigin(base);
        drawTimeline(scale, w, timelineHeight, 0, playing, ui, 0, last, {{36, amber}}, std::nullopt, true);
        drawStripRow(ui, "Signal", 0, tracks, w, scale, 8, 105, true, {36, 75});
        drawKeyRow(ui, scale, 1, tracks, w, "Gain", std::pair{12, 96}, std::nullopt);
        for (int k : {12, 36, 75, 96})
            drawKeyDiamond(ui, scale, 1, tracks, k, amber);
        drawTimelinePlayhead(ui, scale, frame, tracks);
        ui.setVerticalOrigin(0);
        HudControl::readout(ui,{4,base+tracks+3,w-8,36},"Signal | "+std::to_string(frame),
                            "Current frame on the signal timeline",true,false,CalloutAnchor::right);
        bar(w, h).draw(ui, barInput.selecting(), accent, controlLabels,describe);
        if (displayMenu && chrome) {
            widget(Control::handedness,w,h).toggle(ui,"Left-handed toolbar",leftHanded,"Place transport on the left");
            widget(Control::labels,w,h).toggle(ui,"Show control labels",controlLabels);
            widget(Control::reference, w, h).toggle(ui, "Reference trace", showReference);
            widget(Control::compact, w, h).toggle(ui, "Compact tools", compactTools);
        }
        if (editing || choosingWave) tips.begin();
        if (editing)
            pad.draw(ui,w,h-header,"Signal name",draft,caret,"Rename");
        if (choosingWave) {
            waves.anchorTo(widget(Control::wave,w,h).bounds());
            waves.setBottomInset(base);
            waves.draw(ui, w, h - header, accent);
        }
    }
    void draw(const DisplaySpace &s) {
        const int w = s.width, h = s.height;
        tips.begin();
        Tooltips::Binding binding(ui,tips);
        glViewport(0, 0, s.pixelWidth, s.pixelHeight);
        glClearColor(.035f, .055f, .07f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        drawSignal(w, h);
        if (page != scope)
            ui.rect(0, 0, w, h - header, {.02f, .04f, .05f, .82f});
        switch (page) {
        case scope:
            drawScope(w, h);
            break;
        case numbers:
            parameters->draw(ui, w, h - header, "Both values must be positive");
            break;
        case palette:
            picker->draw(ui, w, h - header);
            break;
        case tree:
            nodes.draw(ui, w, h - header, model(), [&](int i) { return i == selected; }, accent);
            break;
        case workspace:
            folders.draw(files, ui, w, h - header, accent, searching);
            break;
        case terminal:
            console.draw(ui, w, h - header, "Signal console");
            break;
        case gizmos: {
            const TransformGizmo shape({w*.5f,(h-header)*.5f}, {{{.89f,.18f},{0,.91f},{-.46f,.36f}}}, {true,true,true});
            std::optional<GizmoHandle> hover;
            if (auto p = tips.pointer(); p && p->second < h-header)
                hover = shape.pick({float(p->first),float(p->second)});
            shape.draw(ui,0,hover ? hover->mode : 0,hover ? hover->axis : 0);
            line("Hover over a handle to see which axis will respond",16,18,w-16,ink);
            break;
        }
        case notes:
            help.draw(ui, w, h - header);
            break;
        default:
            break;
        }
        if (!message.empty())
            line(message, 16, 8, w - 12, muted);
        for (int i = 0; i < pages; ++i) {
            const int left = w * i / pages, right = w * (i + 1) / pages;
            ui.rect(left, h - header, right - left - 1, header,
                    i == page ? Color{.10f, .21f, .23f} : Color{.075f, .10f, .13f});
            ui.tooltip(left,h-header,right-left,header,{});
            line("F" + std::to_string(i + 1) + " " + labels[i], left + 8, h - 26, right - 2,
                 i == page ? accent : ink);
            if (i == page)
                ui.rect(left, h - header, right - left - 1, 2, accent);
        }
        tips.draw(ui,w,h);
        ui.flush(s);
    }
    void chooseFile(bool setRoot = false) {
        try {
            auto path = folders.choose(files, root, setRoot);
            if (!path.empty())
                message = "Selected  " + path.filename().u8string();
            searching = false;
            textInput();
        } catch (const fs::filesystem_error &e) {
            message = e.code().message();
        }
    }
    void editSignal(NumberFields::Action action) {
        if (action == NumberFields::Action::cancel) open(scope);
        if (action != NumberFields::Action::accept) return;
        auto count = parameters->number(0), level = parameters->number(1);
        if (!count || !level || *count <= 0 || *level <= 0) {
            message = "Enter two positive numbers";
            return;
        }
        cycles = *count;
        amplitude = *level;
        message.clear();
        open(scope);
    }
    void applyWave() {
        wave = int(waves.choiceIndex());
        waveName = waves.choice();
        choosingWave = false;
    }
    void key(SDL_Keycode k, SDL_Keymod mod) {
        if (k >= SDLK_F1 && k <= SDLK_F8) {
            message.clear();
            open(Page(k - SDLK_F1));
            return;
        }
        if (k == SDLK_ESCAPE) {
            message.clear();
            open(scope);
            return;
        }
        if (page == terminal) {
            console.key(k, mod, [&](const std::string &line) { return submit(line); });
            return;
        }
        if (page == numbers) {
            editSignal(parameters->key(k, mod));
            return;
        }
        if (page == notes) {
            help.key(k);
            return;
        }
        if (page == palette) {
            pickerAction(picker->key(k));
            return;
        }
        if (page == tree || page == workspace) {
            auto &nav = page == tree ? nodes : files;
            auto items = page == tree ? model() : folders.model();
            if (k == SDLK_UP || k == SDLK_DOWN)
                nav.move(k == SDLK_DOWN ? 1 : -1);
            else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_SPACE) {
                if (page == tree)
                    nav.branch(items, k != SDLK_LEFT);
            } else if (k == SDLK_BACKSPACE) {
                if (page == workspace && !searching && folders.folder() != folders.folder().root_path()) {
                    files.refresh(items, 0);
                    chooseFile();
                } else
                    nav.backspace(items);
            } else if (page == workspace && k == SDLK_F && (mod & SDL_KMOD_CTRL)) {
                searching = true;
                textInput();
            } else if (page == workspace && k == SDLK_W && !searching)
                chooseFile(true);
            else if (k == SDLK_RETURN) {
                if (page == workspace)
                    chooseFile();
                else if (nodes.current() >= 0)
                    selected = nodes.current();
            }
            return;
        }
        if (editing) {
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
                renameAction(TextPad::Action::accept);
            else editTextKey(draft, caret, k);
        } else if (choosingWave) {
            if (k == SDLK_RETURN)
                applyWave();
            else
                waves.key(k, mod);
        } else if (k == SDLK_SPACE)
            playing = !playing;
        else if (k == SDLK_S)
            reference = signal();
        else if (k == SDLK_V)
            showReference = !showReference;
        else if (k == SDLK_C) {
            compactTools = !compactTools;
            tool = NavigationTool::select;
            barInput.select(true);
        } else if (k == SDLK_G)
            grid = !grid;
        else if (k == SDLK_W)
            choosingWave = true;
        else if (k == SDLK_R) {
            editing = true;
            textInput();
        } else if (k == SDLK_LEFT || k == SDLK_RIGHT)
            frame = std::clamp(frame + (k == SDLK_RIGHT ? 1 : -1), 0, last);
        else if (k == SDLK_UP || k == SDLK_DOWN)
            gain = std::clamp(gain + (k == SDLK_UP ? 1 : -1), 0, 4);
    }
    void event(const SDL_Event &e, const DisplaySpace &s) {
        tips.observe(e,s);
        const int w = s.width, h = s.height;
        if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            pointer.cancel();
            barInput.reset();
            scrubbing = false;
            if (picker)
                picker->release();
            return;
        }
        if (e.type == SDL_EVENT_KEY_DOWN) {
            key(e.key.key, e.key.mod);
            return;
        }
        if (e.type == SDL_EVENT_TEXT_INPUT) {
            const char *text = e.text.text;
            if (page == terminal)
                console.append(text);
            else if (page == tree)
                nodes.append(model(), text);
            else if (page == workspace && searching)
                files.append(folders.model(), text);
            else if (editing) {
                draft.insert(caret, text);
                caret += std::string_view(text).size();
            }
            return;
        }
        const bool motion = e.type == SDL_EVENT_MOUSE_MOTION;
        const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT;
        const bool up = e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT;
        const TimelineScale scale(w, last, view);
        if (e.type == SDL_EVENT_MOUSE_WHEEL) {
            if (page == notes)
                help.wheel(e.wheel.y);
            else if (page == terminal)
                console.scroll(int(e.wheel.y * 3));
            else if (page == scope && !choosingWave) {
                if (SDL_GetModState() & SDL_KMOD_SHIFT)
                    view.pan(-e.wheel.y * .1, last);
                else
                    view.zoom(scale.positionAt(s.inputX(e.wheel.mouse_x)), std::pow(1.2, e.wheel.y), last);
            }
            return;
        }
        int x = 0, y = 0;
        if (down || up || motion) {
            x = s.inputX(motion ? e.motion.x : e.button.x);
            y = s.inputY(motion ? e.motion.y : e.button.y);
            if (down && y >= h - header) {
                message.clear();
                open(Page(std::clamp(x * pages / w, 0, int(pages) - 1)));
                return;
            }
        }
        if (editing) {
            if (down) renameAction(pad.press(x,y,draft,caret));
            return;
        }
        if (page == scope && !choosingWave) {
            auto layout = bar(w, h);
            const bool wasPicking = barInput.selecting();
            if (auto action = barInput.update(e, s, layout, x, y)) {
                using A = ViewportBarInput::Action;
                if (*action == A::toggleControls)
                    chrome = !chrome;
                else if (*action == A::toggleInteractive)
                    playing = !playing;
                else if (*action == A::focus) {
                    view = {};
                    frame = 36;
                } else if (wasPicking != barInput.selecting()) {
                    tool = barInput.selecting() ? NavigationTool::select : NavigationTool::orbit;
                } else if (*action == A::command) {
                    if (layout.hit(x, y) == Button::multiSelect) multiSelect = !multiSelect;
                    else if (layout.hit(x, y) == Button::zoomExtents)
                        view = {};
                    else if (layout.hit(x, y) == Button::save)
                        reference = signal();
                    else if (layout.hit(x, y) == Button::window)
                        displayMenu = !displayMenu;
                    else
                        open(numbers);
                }
                return;
            }
        }
        if (!motion && !down && !up)
            return;
        if (page == scope && choosingWave) {
            if (down && waves.pick(x, y, ui.font(), w, h - header))
                applyWave();
            return;
        }
        if (page == palette) {
            if (down)
                pickerAction(picker->press(x, y, ui.font(), w, h - header));
            else if (up)
                picker->release();
            else
                picker->drag(x, w);
            return;
        }
        if (page == workspace && down && files.pick(x, y)) {
            chooseFile();
            return;
        }
        if (page == tree && down && nodes.pick(x, y)) {
            selected = nodes.current();
            return;
        }
        if (page == numbers && down) {
            editSignal(parameters->press(x, y));
            return;
        }
        if (page != scope)
            return;
        std::optional<Control> hit;
        for (auto id : {Control::grid, Control::gain, Control::wave, Control::name})
            if (widget(id, w, h).contains(x, y))
                hit = id;
        if (displayMenu && chrome) {
            for (auto id : {Control::reference, Control::compact, Control::labels, Control::handedness})
                if (widget(id, w, h).contains(x, y))
                    hit = id;
            if (down && !hit)
                displayMenu = false;
        }
        if (auto a = pointer.update(e, hit)) {
            if (a->target == Control::gain)
                gain = widget(Control::gain, w, h).sliderIndex(x, 5);
            else if (a->activate) {
                if (a->target == Control::handedness) leftHanded=!leftHanded;
                if (a->target == Control::labels) controlLabels=!controlLabels;
                if (a->target == Control::reference)
                    showReference = !showReference;
                if (a->target == Control::compact) {
                    compactTools = !compactTools;
                    tool = NavigationTool::select;
                    barInput.select(true);
                }
                if (a->target == Control::grid)
                    grid = !grid;
                if (a->target == Control::wave)
                    choosingWave = true;
                if (a->target == Control::name) {
                    editing = true;
                    pad = {};
                    draft = name;
                    caret = draft.size();
                    textInput();
                }
            }
            return;
        }
        if (down) {
            if (auto picked = navigation(w, h).pick(x, y, tool)) {
                tool = *picked;
                barInput.select(tool == NavigationTool::select);
                return;
            }
            const int timelineTop =
                (chrome ? bar(w,h).occupiedHeight() : 0) + timelineHeight + 2 * keyTrackHeight;
            if (y < timelineTop && x < scale.left)
                playing = !playing;
            else if (y < timelineTop || tool == NavigationTool::select || tool == NavigationTool::orbit)
                scrubbing = true;
            else if (tool == NavigationTool::pan)
                view.pan(x > w / 2 ? .15 : -.15, last);
            else if (tool == NavigationTool::zoom)
                view.zoom(scale.positionAt(x), 1.5, last);
        }
        if (scrubbing)
            frame = scale.frameAt(x);
        if (up)
            scrubbing = false;
    }
};

void require(bool ok) {
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}
struct Video {
    SDL_Window *window = nullptr;
    SDL_GLContext context = nullptr;
    ~Video() {
        if (context)
            SDL_GL_DestroyContext(context);
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
    }
};
} // namespace

int main(int argc, char **argv) try {
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    if (argc != 1 && !smoke) {
        std::fprintf(stderr, "Usage: bitgui_gallery [--smoke]\n");
        return 2;
    }
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
    Video video;
#ifdef BITGUI_GALLERY_EGL_LIBRARY
    SDL_SetHint(SDL_HINT_EGL_LIBRARY, BITGUI_GALLERY_EGL_LIBRARY);
    SDL_SetHint(SDL_HINT_OPENGL_LIBRARY, BITGUI_GALLERY_GLES_LIBRARY);
#endif
    require(SDL_Init(SDL_INIT_VIDEO));
    require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES));
    require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3));
    require(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0));
    video.window = SDL_CreateWindow("BitGUI | Widget gallery", 960, 600,
                                    SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    require(video.window != nullptr);
    video.context = SDL_GL_CreateContext(video.window);
    require(video.context != nullptr);
    const auto *version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
    if (!version || std::string_view(version).find("OpenGL ES 3.") != 0)
        throw std::runtime_error("The gallery requires an OpenGL ES 3 context");
    SDL_GL_SetSwapInterval(1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const char *base = SDL_GetBasePath();
    require(base != nullptr);
    Gallery gallery(video.window, fs::u8path(base) / "7x13B.bdf");
    Uint64 tick = SDL_GetTicks();
    int shown = 0;
    for (;;) {
        auto space = DisplaySpace::fromWindow(video.window);
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                return 0;
            gallery.event(e, space);
        }
        const Uint64 now = SDL_GetTicks();
        if (gallery.playing && now - tick >= 42) {
            gallery.frame = (gallery.frame + int((now - tick) / 42)) % (last + 1);
            tick = now;
        } else if (!gallery.playing)
            tick = now;
        if (smoke)
            gallery.open(Page(shown));
        gallery.draw(space);
        if (smoke && glGetError() != GL_NO_ERROR)
            throw std::runtime_error("GL error while drawing gallery");
        require(SDL_GL_SwapWindow(video.window));
        if (smoke) {
            if (++shown == pages)
                return 0;
        } else if (!gallery.playing && SDL_WaitEventTimeout(&e,gallery.tips.waitTime(-1))) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                return 0;
            gallery.event(e, DisplaySpace::fromWindow(video.window));
        }
    }
} catch (const std::exception &e) {
    std::fprintf(stderr, "BitGUI: %s\n", e.what());
    return 1;
}
