# BitGUI

BitGUI is an embeddable C++17 bitmap UI renderer extracted from ToyFix. It includes the BDF reader, UTF-8 line layout with fallback glyphs, callout panels with carets, and solid rectangles. A nearest-filtered glyph atlas batches text and rectangles together.

## Embed

Provide SDL3 through CMake or set SDL3_DIR to its package directory. The host can add this repository as a submodule and use:

    add_subdirectory(bitgui)
    target_link_libraries(myapp PRIVATE bitgui::bitgui)

Set the CMake cache variable BITGUI_GL_TARGET to 20 for desktop OpenGL 2.0, 30 for OpenGL ES 3.0, or 33 for desktop OpenGL 3.3 Core (default). All builds expose the same API. The host creates the SDL window and a matching current GL context.

    #include <bitgui/overlay_text.hpp>

    // Construct once with a current context. Destroy before releasing that context.
    bitgui::Canvas ui(bitgui::BdfFont::load(fontPath));

    // During the UI pass, with the destination framebuffer and viewport bound:
    ui.rect(8, 8, 120, 24, {0.1f, 0.1f, 0.1f});
    bitgui::drawBdfLine(ui, "Transport", 12, 124, 15, {1, 1, 1});
    ui.flush(width, height);

Coordinates start at the viewport's bottom left. Text uses a baseline and an exclusive right edge. Pass the viewport's pixel dimensions for native size or logical dimensions for scaling. Pass glyphs from the canvas's own font to Canvas::glyph.

BitGUI draws into the current framebuffer and viewport. Use normal unpack settings with no pixel unpack buffer when constructing the atlas. For the UI pass, configure color writes and turn off depth, stencil and culling. Scissoring is host-controlled. Flush before changing the clip rectangle. The renderer uses texture unit zero, program and array-buffer bindings, attributes 0 and 1, and its own VAO in the core build. Rebind the host draw state before the next scene pass.

## Widgets

The public headers under `bitgui/` provide numeric and choice menus, a searchable tree navigator, a scrolling text panel, an RGB/HSV palette picker, a console with history, UTF-8 editing keys, and a frame timeline. Widgets enqueue geometry on a Canvas. The host routes input, supplies application data, and flushes once after composing its UI. Enable source-alpha blending for translucent panels. A tree model supplies its items in parent-before-child order. The console takes a submit callback which returns output and a flag for incomplete input.

The workspace navigator presents one directory at a time through the same tree widget. The host supplies its file filter and owns the workspace root. Enumeration uses C++17 filesystem paths. Both navigators support hit-testing rows in canvas coordinates after drawing.

## Verify

Configure with BITGUI_TESTS=ON, build, and run CTest with a display and GL driver available. On Windows put SDL3.dll on PATH. The test compares framebuffer pixels to expected glyphs and rectangles at 1x and 2x. Run bitgui_pixels with tests/sample.bdf and an optional second BDF path to compare a text sample against that font's bitmap rows.

## Display scaling and HUD controls

Query `DisplaySpace::fromWindow(window)` when the window size or display scale
changes. Lay out widgets using its logical `width` and `height`.
Call `canvas.flush(space)` to draw into the native framebuffer. Use `inputX` and `inputY`
to map SDL pointer positions into the same bottom-left coordinates. SDL's
window pixel density supplies a fallback when display scale is unavailable.

Construct a `HudControl` with its logical bounds. Use `button`, `toggle` or
`slider` to draw it and `contains` to hit-test it. For a discrete slider,
use `sliderIndex` during a pointer drag, including outside its bounds. The
index maps to the application's ordered list of supported values.
Use `HudControlPointer<Id>` to track the pressing pointer and activate buttons
on release over the same control. Call `cancel()` when the window loses focus.
