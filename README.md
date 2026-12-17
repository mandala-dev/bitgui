# BitGUI

BitGUI is an embeddable C++17 bitmap UI renderer extracted from ToyFix. It includes the BDF reader, UTF-8 line layout with fallback glyphs, callout panels with carets, and solid rectangles. A nearest-filtered glyph atlas batches text and rectangles together.

Tooltips use the same bitmap canvas as the controls. Hover a mouse or pen for half a second, or open **Window > Show control labels** in the gallery for toolbar captions. Applications collect control bounds while drawing, observe SDL events, and draw the tooltip last. The gallery demonstrates using `Tooltips::waitTime` to wake an idle window when a hint is due.

## Try the widget gallery

The standalone SDL3 / OpenGL ES 3 app is a small signal editor. Change the waveform, scrub the timeline, or edit the trace color and see the result on the scope. Click the tabs or use **F1–F8**. **Esc** returns to the scope. On **Gizmo** (F8), hover over the arrows, boxes and rings to see which handle a drag would use.

![Scope with two signal traces, navigation tools, gain slider, key track and transport](docs/screenshots/scope.png)

| Page | Try it |
| --- | --- |
| Scope | Press **Space** to play. Drag the playhead, toggle the grid, move the gain slider, choose a wave shape, or rename the signal with the UTF-8 caret. The floppy (**S**) captures a session reference. The window icon opens reference visibility and compact toolbar toggles. |
| Parameters | Type a positive cycle count or amplitude, press **Enter**, then return to the scope. |
| Palette | Switch between HSV and RGB with **M**. Adjust channels, store or recall swatches, and apply a color to the signal. |
| Tree | Type to filter the patch hierarchy. Use the arrow keys to navigate, then **Enter** to select a node. |
| Files | Browse from the working directory. **Ctrl+F** filters entries. Selecting a file displays its name. |
| Console | Enter `play`, `pause`, `grid`, or `frame`. **Up** recalls the previous command. |
| Notes | Scroll the wrapped text with the wheel, arrow keys, or **Page Down**. |

| Color picker and swatches | Searchable patch tree |
| --- | --- |
| ![HSV channel sliders and palette slots](docs/screenshots/palette.png) | ![Tree navigator with the oscillator selected](docs/screenshots/tree.png) |

![Console showing a frame query and its result](docs/screenshots/console.png)

### Build and run

Use CMake 3.21 or newer, Ninja, Clang, SDL3 development files, and a GLES 3 implementation. The gallery preset selects the GLES backend and includes the framebuffer and gallery smoke tests. The demo font is bundled beside the executable.

**Linux** needs the SDL3 CMake package, GLES development headers and library, and an EGL driver. If SDL3 is installed in a private prefix, add `-DCMAKE_PREFIX_PATH=/path/to/prefix` to the configure command.

**Windows** can use the MSYS2 **CLANG64** shell. Install the matching packages and run the build from that shell so SDL3 and ANGLE DLLs are on the search path.

```sh
pacman -S --needed mingw-w64-clang-x86_64-{clang,cmake,ninja,sdl3,angleproject}
```

**macOS** uses SDL3 with Cocoa EGL support and shared ANGLE libraries with the Metal backend. For Apple Silicon, install SDL3, CMake and Ninja with Homebrew, then use a bootstrapped vcpkg checkout to install ANGLE. Use the following configure command in place of the first command below.

```sh
brew install sdl3 cmake ninja
"$VCPKG_ROOT/vcpkg" install 'angle[metal]:arm64-osx-dynamic'
cmake --preset gallery -DCMAKE_PREFIX_PATH="$VCPKG_ROOT/installed/arm64-osx-dynamic;$(brew --prefix sdl3)"
```

On Intel Macs, substitute `x64-osx-dynamic` in both commands.

Build, run the tests in a graphical session, and launch the app from the repository root.

```sh
cmake --preset gallery
cmake --build --preset gallery
ctest --preset gallery
./build/gallery/bitgui_gallery
```

The Windows executable is `build/gallery/bitgui_gallery.exe`. The app uses the public BitGUI headers and owns its window, GL context and event loop. [Browse the demo source](demo/gallery.cpp).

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
