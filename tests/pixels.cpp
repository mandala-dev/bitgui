#include "bitgui/overlay_text.hpp"
#include "bitgui/numeric_hud_menu.hpp"
#include "bitgui/display_space.hpp"
#include "bitgui/hud_control.hpp"
#include "bitgui/viewport_bar.hpp"
#include "bitgui/tooltips.hpp"
#include "bitgui/text_panel.hpp"
#include "bitgui/text_pad.hpp"
#include "bitgui/color_picker.hpp"
#include "bitgui/number_pad.hpp"
#include "bitgui/transform_gizmo.hpp"
#include <cmath>
#include <SDL3/SDL.h>
#if BITGUI_GL_TARGET == 30
#include <GLES3/gl3.h>
#else
#include <SDL3/SDL_opengl.h>
#endif
#include <algorithm>
#include <cstdio>
#include <vector>

static void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

static void checkGizmo() {
    using namespace bitgui;
    const std::array<GizmoPoint, 3> front{{{1, 0}, {0, 1}, {0, 0}}};
    TransformGizmo combined({100, 100}, front, {true, true, true});
    auto move = combined.pick({181, 100}, 6);
    auto scale = combined.pick({136, 100}, 6);
    auto rotate = combined.pick({139, 139}, 6);
    check(move && move->mode == 'm' && move->axis == 'x', "move arrow in combined layout");
    check(scale && scale->mode == 's' && scale->axis == 'x', "scale box in combined layout");
    check(rotate && rotate->mode == 'r' && rotate->axis == 'z', "rotation ring in combined layout");
    check(std::abs(rotate->rotationStep({139, 139}, {61, 139}) - 90) < .01f, "quarter turn");
    check(!combined.pick({100,100},TransformGizmo::fingerRadius), "pivot is clear for selection");
    const auto ring = combined.pick({136,142});
    check(ring && ring->mode=='r' && ring->axis=='z', "nearest ring wins at a crossing");
    TransformGizmo arrows({100,100},front,{true,false,false});
    check(arrows.pick({174,108}).has_value(), "pointer can hit near a shaft");
    check(!arrows.pick({160,114}) && arrows.pick({160,114},TransformGizmo::fingerRadius),
          "finger has a wider hit area");
    check(!arrows.pick({160,105},TransformGizmo::fingerRadius,104), "hidden shaft cannot be picked above the timeline");
    TransformGizmo narrow({100,100}, {{{.16f,0},{0,1},{}}}, {true,false,true});
    const auto box = narrow.pick({124,100});
    const auto tip = narrow.pick({155,100});
    check(box && box->mode=='s' && tip && tip->mode=='m', "shortened axis keeps its two handles separate");
    TransformGizmo hidden({100, 100}, front, {false, false, false});
    check(!hidden.pick({136, 100}, 11), "hidden gizmos must not intercept taps");
}

static void checkEditors(bitgui::Canvas& canvas) {
    using namespace bitgui;
    NumberFields fields("Size", {{"X",1},{"Y",2},{"Z",3}}, "More");
    fields.draw(canvas, 368, 252);
    fields.key(SDLK_8,0);
    fields.key(SDLK_TAB,0);
    fields.key(SDLK_PERIOD,0);
    fields.key(SDLK_3,0);
    fields.key(SDLK_TAB,0);
    fields.key(SDLK_9,0);
    fields.key(SDLK_TAB,SDL_KMOD_SHIFT);
    fields.key(SDLK_4,0);
    check(fields.number(0)==8 && fields.number(1)==4 && fields.number(2)==9, "tab and shift-tab replace only one field");
    fields.press(12,180);
    for (auto k : {SDLK_2,SDLK_COMMA,SDLK_SPACE,SDLK_MINUS,SDLK_1,SDLK_SPACE,SDLK_3,SDLK_E,SDLK_2})
        fields.key(k,0);
    check(fields.number(0)==2 && fields.number(1)==-1 && fields.number(2)==300, "typed tuple and exponent");
    fields.press(140,180);
    fields.press(25,145);
    check(fields.number(1)==7 && fields.number(2)==300, "tap a field and use the shared keypad");
    check(fields.press(260,235)==NumberFields::Action::option, "optional action");
    check(fields.press(200,20)==NumberFields::Action::accept, "apply all components");
    fields.press(320,20);
    fields.key(SDLK_MINUS,0);
    check(!fields.number(2), "incomplete numbers stay invalid");
    NumberFields precise("Scale", {{"Scale",0.99999994f,"1"}});
    precise.draw(canvas,400,336);
    check(precise.number(0)==0.99999994f, "a compact display preserves the original value");
    NumberFields grid("Pair", {{"X",1},{"Y",2},{"X",3},{"Y",4}});
    grid.setRows({"Start","End"});
    grid.draw(canvas,400,336,"Two points");
    grid.press(340,270);
    grid.key(SDLK_TAB,0);
    grid.key(SDLK_7,0);
    grid.press(340,230);
    grid.key(SDLK_9,0);
    grid.press(300,190);
    grid.key(SDLK_0,0);
    check(grid.number(0)==1 && grid.number(1)==2 && grid.number(2)==7 && grid.number(3)==90,
          "Tab crosses rows and the summary does not steal focus");
    CalloutPanel panel{32};
    auto column = [&](std::initializer_list<std::string_view> lines, int height) {
        drawCalloutColumn(canvas,lines,480,height,0,CalloutAnchor::left,220,{},true,12,nullptr,&panel);
        return panel.bounds;
    };
    const auto single = column({"Name"},400);
    const auto pair = column({"Name","Material"},400);
    check(single.height >= 32 && single.y + single.height == pair.y + pair.height,
          "one and two line panels align at the top");
    check(pair.height == std::max(32,2*(canvas.font().ascent+canvas.font().descent)+11),
          "panel bounds include the line gap and both margins");
    check(!column({"Hidden"},16).width, "clipped panels discard stale bounds");
    const CalloutRow area{8,48,584,344}, source{60,280,80,40};
    const auto beside = placePopup(area,source,184,140);
    check(beside.x > source.x+source.width && beside.y+beside.height == 320,"menu aligned to opener");
    const auto left = placePopup(area,{500,60,80,40},184,140);
    check(left.x+left.width < 500 && left.y == area.y,"edge menu opens left and stays visible");
    const auto narrow = placePopup({0,0,240,320},source,184,140);
    check(narrow.x >= 0 && narrow.x+narrow.width <= 240 && narrow.y+narrow.height < 280,"narrow popup below");
    const auto notice = drawMenuNotice(canvas,area,beside,"An edit failed. Try another value.");
    check(notice.x == beside.x && notice.y+notice.height < beside.y,"message under menu");
    const auto above = drawMenuNotice(canvas,area,left,"An edit failed. Try another value.");
    check(above.x == left.x && above.y > left.y+left.height,"notice clears reserved bottom area");
    NumericHudMenu menu("Choice",{{"First"},{"Second"}});
    menu.anchorTo(source);
    menu.draw(canvas,600,400,{1,1,1});
    auto row = menu.selectedBounds();
    check(row.x > source.x+source.width && menu.pick(row.x+10,row.y-1,canvas.font(),600,400) &&
          menu.choiceIndex()==1 && menu.selectedBounds().contains(row.x+10,row.y-1),"popup hit matches drawn row");
    menu.setBottomInset(48);
    menu.anchorTo({10,48,32,32});
    menu.draw(canvas,600,400,{1,1,1});
    check(menu.selectedBounds().y >= 48,"menu clears toolbar");
    const CalloutRow band{10, 70, 260, 40};
    const auto value = HudControl::readout(canvas,band,"Frame 12","",true,false,CalloutAnchor::right);
    check(value.width > 0 && value.x + value.width == 270, "right aligned readout");
    const auto sameLabel = HudControl::readout(canvas,band,"Name",{});
    check(single.width == sameLabel.width, "callout panels and HUD rows share horizontal text insets");
    const auto link = HudControl::readout(canvas,band,"Preview","Open preview",false,true);
    check(link.height >= 32 && link.contains(10,70) && !link.contains(10+link.width,70), "readout touch bounds");
    check(!HudControl::readout(canvas,{0,0,100,10},"Hidden","",true,true).width,"no clipped readout hit area");
    CalloutRow action;
    auto drawFields = [&](int height) {
        return HudControl::readoutColumn(canvas,{10,70,260,height},
            {{"A","Long value"},{"Longer","B","Preview",&action}});
    };
    const auto group = drawFields(90);
    check(group.x == action.x && group.width == action.width && group.y == action.y &&
          group.y+group.height == 160 && group.height == 2*action.height+2,
          "field rows share left and right edges, height and top alignment");
    check(drawFields(40).height == 32 && !action.width,"hidden field releases its hit area");
    TextPad pad;
    std::string text = "é";
    size_t caret = text.size();
    auto draw = [&] { pad.draw(canvas,480,400,"Name",text,caret,"Save",TextPad::Layout::identifier); };
    const int header = 2*(canvas.font().ascent+canvas.font().descent)+32;
    const int bottom = (400-header-6*42)/2;
    draw();
    pad.press(240,(400-header)/2,text,caret);
    draw();
    pad.press(420,bottom+63,text,caret);
    check(text.empty() && caret==0,"Back must remove a UTF-8 character");
    pad.press(60,bottom+63,text,caret);
    draw();
    pad.press(24,bottom+3*42+21,text,caret);
    check(text=="A" && caret==1,"Caps and pointer typing");
    check(pad.press(400,bottom+21,text,caret)==TextPad::Action::cancel,"Cancel draft");
    check(pad.press(80,bottom+21,text,caret)==TextPad::Action::accept,"Accept draft");
    ColorPalette palette{};
    ColorPicker picker({3,{1,0,0,1}},palette);
    const int line = canvas.font().ascent+canvas.font().descent+8;
    const int y = (400+7*line)/2-7*line+line/2;
    check(picker.press(380,y,canvas.font(),480,400)==ColorPicker::Action::cancel,"Cancel color");
    check(picker.key(SDLK_ESCAPE)==ColorPicker::Action::cancel,"Escape color");
    check(picker.press(310,y,canvas.font(),480,400)==ColorPicker::Action::apply,"Apply color");
}

static void checkTooltips(bitgui::Canvas& canvas) {
    bitgui::Tooltips tips;
    bitgui::Tooltips::Binding binding(canvas,tips);
    bitgui::DisplaySpace space{200,200,100,100,100,100};
    canvas.setVerticalOrigin(10);
    canvas.tooltip(20,30,30,20,"Edit");
    canvas.setVerticalOrigin(0);
    SDL_Event event{};
    event.type=SDL_EVENT_PEN_MOTION;
    event.pmotion.x=30; event.pmotion.y=50;
    tips.observe(event,space);
    check(tips.waitTime(-1)>=0,"hovering pen should arm a tooltip in translated canvas units");
    event.pmotion.pen_state=SDL_PEN_INPUT_DOWN;
    tips.observe(event,space);
    check(tips.waitTime(-1)==-1,"pen contact must suppress tooltips");
    event.type=SDL_EVENT_MOUSE_MOTION;
    event.motion.which=SDL_TOUCH_MOUSEID;event.motion.x=30;event.motion.y=50;event.motion.state=0;
    tips.observe(event,space);
    check(tips.waitTime(-1)==-1,"touch-emulated mouse motion armed a tooltip");
    event.motion.which=1;
    tips.observe(event,space);
    tips.begin();
    canvas.tooltip(0,0,100,100,"Background control");
    canvas.tooltip(20,40,30,20,{});
    tips.draw(canvas,100,100);
    check(tips.waitTime(-1)==-1,"covered controls should have no tooltip");
    bitgui::HudControl choice({20,40,60,20});
    tips.begin();
    canvas.tooltip(0,0,100,100,"Background control");
    choice.choice(canvas,"static",true);
    tips.draw(canvas,100,100);
    check(tips.waitTime(-1)==-1,"a visible choice label should not repeat on hover");
    tips.begin();
    choice.choice(canvas,"Edit",false,false,false,"Select one item first");
    tips.draw(canvas,100,100);
    check(tips.waitTime(-1)>=0,"disabled choices explain their prerequisites");
    tips.begin();
    choice.choice(canvas,"gggggggggggggggggggggggggggggggg",true);
    tips.draw(canvas,100,100);
    check(tips.waitTime(-1)>=0,"a clipped choice should expose its full label");
}

static void checkViewportBar() {
    using Action = bitgui::ViewportBarInput::Action;
    bitgui::DisplaySpace space{400, 200, 400, 200, 400, 200};
    bitgui::ViewportBarInput input;
    Uint64 now = 0;
    auto touch = [&](SDL_EventType phase, SDL_FingerID id, float x, float y) {
        SDL_Event event{};
        event.type = phase;
        event.tfinger.timestamp = now += 60 * SDL_NS_PER_MS;
        event.tfinger.touchID = 1;
        event.tfinger.fingerID = id;
        event.tfinger.x = x;
        event.tfinger.y = y;
        int px, py;
        bitgui::ViewportBar bar(space.width, space.height, true);
        return input.update(event, space, bar, px, py);
    };
    auto pressMode = [&] { touch(SDL_EVENT_FINGER_DOWN, 1, .18f, .9f); };
    auto liftMode = [&] { touch(SDL_EVENT_FINGER_UP, 1, .18f, .9f); };
    check(input.selecting(), "expected Pick at startup");
    pressMode();
    check(input.selecting(), "holding mode changed picking");
    liftMode();
    check(!input.selecting(), "single tap should orbit");
    pressMode(); liftMode();
    check(input.selecting(), "second tap should pick");
    pressMode();
    touch(SDL_EVENT_FINGER_CANCELED, 1, .18f, .9f);
    check(input.selecting(), "canceled press changed mode");
    pressMode();
    touch(SDL_EVENT_FINGER_UP, 1, .5f, .5f);
    check(input.selecting(), "drag off the mode button changed mode");
    input.focusDoubleTap = true;
    auto tapFocus = [&] {
        touch(SDL_EVENT_FINGER_DOWN, 1, .30f, .9f);
        return touch(SDL_EVENT_FINGER_UP, 1, .30f, .9f);
    };
    check(tapFocus() == Action::consumed && !input.takeFocus(now), "first focus tap moved view immediately");
    check(tapFocus() == Action::clearSelection, "double focus tap should deselect");
    check(!input.takeFocus(now + SDL_NS_PER_SECOND), "double tap also framed selection");
    tapFocus();
    check(input.takeFocus(now + SDL_NS_PER_SECOND), "single focus tap failed to frame");
    using Button = bitgui::ViewportBar::Button;
    for (bool on : {false,true}) {
        bitgui::ViewportBar selection(400,200,true,false,1,on);
        check(selection.hit(120,12)==Button::multiSelect && selection.hit(168,12)==Button::focus,
              "multi-select stays beside Pick without moving Focus on toggle");
        selection.setMirrored(true);
        check(selection.hit(280,12)==Button::multiSelect, "mirrored multi-select");
    }
    bitgui::ViewportBar tools(5 * 48, 200, true);
    check(tools.availableSlots() == 1, "right gamepad needs its own slot");
    tools.append(Button::undo, true, false);
    tools.append(Button::redo);
    check(tools.contains(Button::undo) && !tools.contains(Button::redo), "toolbar overflow");
    check(tools.hit(168, 24) == Button::background, "disabled control must consume without acting");
    check(tools.hit(216, 24) == Button::gamepad, "overflow covered gamepad");
    tools.clearTools(false);
    tools.append(Button::keep, true);
    tools.append(Button::discard);
    check(tools.hit(72, 24) == Button::keep && tools.hit(120, 24) == Button::discard,
          "recording actions should replace editor tools");
    bitgui::ViewportBar narrow(256, 200, true, false, 8);
    narrow.append(Button::save, true, false);
    narrow.append(Button::window);
    narrow.append(Button::more);
    check(narrow.hit(112, 24) == Button::background && narrow.hit(144, 24) == Button::window &&
          narrow.hit(176, 24) == Button::more, "compact settings controls must fit alongside Select");
    const auto row = narrow.pullUpRow(Button::window, 124, 48, 1);
    check(row.x == 128 && row.y == 96 && row.width == 124, "pull-up should stay anchored inside the window");
    bitgui::ViewportBar wide(629,200,true);
    wide.appendTrailing(Button::save,true,false);
    wide.appendTrailing(Button::window);
    wide.append(Button::undo);
    auto mirror = wide;
    mirror.setMirrored(true);
    for (int x=0; x<629; ++x)
        check(wide.hit(x,24)==mirror.hit(628-x,24),"mirrored toolbar hit disagrees");
    check(mirror.hit(10,24)==Button::gamepad && mirror.hit(70,24)==Button::window &&
          mirror.hit(130,24)==Button::background && mirror.hit(300,24)==Button::background,
          "trailing group should stay beside the gamepad");
    auto left = mirror.pullUpRow(Button::window,160,40,2);
    auto right = wide.pullUpRow(Button::window,160,40,2);
    check(left.x==629-right.x-right.width && left.y==right.y,"mirrored pull-up anchor");
    bitgui::ViewportBar hidden(space.width, space.height, false);
    check(hidden.hit(16, 16) == bitgui::ViewportBar::Button::power && !hidden.hit(72, 16),
          "hidden bar should expose only power");
}

int main(int argc, char** argv) try {
    checkViewportBar();
    checkGizmo();
    check(argc == 2 || argc == 3, "expected BDF path");
#if BITGUI_GL_TARGET == 30
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
#endif
    check(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, BITGUI_GL_TARGET / 10);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, BITGUI_GL_TARGET % 10);
#if BITGUI_GL_TARGET == 30
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#elif BITGUI_GL_TARGET == 33
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    SDL_Window* window = SDL_CreateWindow("BitGUI test", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    check(window != nullptr, SDL_GetError());
    auto context = SDL_GL_CreateContext(window);
    check(context != nullptr, SDL_GetError());
    std::printf("GL %s, %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    {
        bitgui::Canvas canvas(bitgui::BdfFont::load(argv[1]));
        using Bar = bitgui::ViewportBar;
        for (bool mirrored : {false,true}) {
            Bar bar(240,300,true);
            bar.setMirrored(mirrored);
            const int icons=bar.occupiedHeight();
            bar.reserveLabels(canvas.font(),true,[](Bar::Button)->Bar::Help { return {"A long control label",{}}; });
            const int top=bar.occupiedHeight();
            check(top > icons + canvas.font().ascent + canvas.font().descent + 4, "reserve wrapped rows");
            check(bar.hit(20,top-1)==Bar::Button::background && !bar.hit(20,top), "caption hit bounds");
            check(bar.pullUpRow(Bar::Button::mode,120,40,0).y==top, "pull-up overlaps captions");
        }
        checkEditors(canvas);
        checkTooltips(canvas);
        check(bitgui::measureBdfLine(canvas.font(), u8"gé") == 8, "UTF-8 caption width");
        bitgui::TextPanel notes("gggggggggggg");
        notes.draw(canvas, 100, 200);
        const int before = notes.bottom();
        auto wider = bitgui::BdfFont::load(argv[1]);
        wider.glyphs.at('g').advance = 10;
        bitgui::Canvas wideCanvas(std::move(wider));
        notes.draw(wideCanvas, 100, 200);
        check(notes.bottom() < before, "notes should rewrap when font advances change");
        bitgui::DisplaySpace notesSpace{100,200,100,200,100,200};
        canvas.flush(notesSpace);
        for (int scale : {1, 2}) {
            int side = 32 * scale;
            bitgui::DisplaySpace space{side,side,side,side,32,32};
            check(space.inputX(6*scale)==6 && space.inputY(3*scale)==28, "scaled pointer mismatch");
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            canvas.rect(2, 2, 3, 2, {1, 0, 0});
            int end = bitgui::drawBdfLine(canvas, "g\xC3\xA9g", 2, 10, 8, {0, 1, 0});
            check(end == 10, "UTF-8 fallback or right-edge clipping failed");
            canvas.flush(space);
            std::vector<unsigned char> pixels(side * side * 4);
            glReadPixels(0, 0, side, side, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) {
                    int px = x / scale, py = y / scale;
                    bool red = px >= 2 && px < 5 && py >= 2 && py < 4;
                    const char* rows[] = {"001", "011", "101", "011"};
                    int col = (px - 2) % 4;
                    bool green = px >= 2 && px < 10 && col < 3 && py >= 7 && py <= 10
                                 && rows[py-7][col] == '1';
                    auto p = &pixels[4*(y*side+x)];
                    check(p[0] == 255*red && p[1] == 255*green && !p[2], "pixel mismatch");
                }
            }
            glClear(GL_COLOR_BUFFER_BIT);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            bitgui::TransformGizmo arrow({0, 12}, {{{1, .1f}, {}, {}}}, {true, false, false});
            arrow.draw(canvas, 0, 0, 0);
            canvas.flush(space);
            glDisable(GL_BLEND);
            glReadPixels(0, 0, side, side, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            for (int x = 14*scale; x < 30*scale; ++x) {
                bool solid = false, blended = false;
                for (int y = 0; y < side; ++y) {
                    const auto red = pixels[4*(y*side+x)];
                    solid |= red == 255;
                    blended |= red > 0 && red < 255;
                }
                check(solid && blended, "gizmo shaft needs a solid core and blended edges");
            }
        }
        check(glGetError() == GL_NO_ERROR, "GL error");
    }
    {
        bitgui::HudControl slider({10,10,101,48});
        check(slider.sliderIndex(-10,3)==0 && slider.sliderIndex(60,3)==1 &&
              slider.sliderIndex(200,3)==2 && slider.sliderIndex(60,1)==0, "slider steps");
        bitgui::HudControlPointer<int> pointer;
        SDL_Event event{};
        event.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button=SDL_BUTTON_LEFT;
        event.button.which=1;
        check(pointer.update(event,7).has_value(), "press control");
        event.type=SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.which=2;
        check(!pointer.update(event,7) && pointer.active(), "another pointer stole capture");
        event.button.which=1;
        auto released=pointer.update(event,std::nullopt);
        check(released && !released->activate && !pointer.active(), "drag outside activated button");
    }
    if (argc == 3) {
        bitgui::Canvas canvas(bitgui::BdfFont::load(argv[2]));
        constexpr int side = 64, baseline = 22;
        glViewport(0, 0, side, side);
        glClear(GL_COLOR_BUFFER_BIT);
        bitgui::drawBdfLine(canvas, "gjA09", 4, side, baseline, {1, 1, 1});
        canvas.flush(side, side);
        std::vector<unsigned char> expected(side * side), pixels(side * side * 4);
        int pen = 4;
        for (char c : std::string("gjA09")) {
            const auto& g = *canvas.font().find(c);
            if (pen + std::max(g.advance, g.x + g.width) > side) break;
            for (int row = 0; row < g.height; ++row) {
                for (int col = 0; col < g.width; ++col) {
                    unsigned bits = std::stoul(g.bitmap[row].substr(col / 4, 1), nullptr, 16);
                    int x = pen + g.x + col, y = baseline + g.y + g.height - 1 - row;
                    if ((bits & (8 >> (col % 4))) && x >= 0 && x < side && y >= 0 && y < side)
                        expected[y * side + x] = 255;
                }
            }
            pen += g.advance;
        }
        glReadPixels(0, 0, side, side, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        for (size_t i = 0; i < expected.size(); ++i)
            check(pixels[i*4] == expected[i], "source BDF pixel mismatch");
        check(glGetError() == GL_NO_ERROR, "GL error comparing source BDF");
    }
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
