# BitGUI Palette

Pick Lake, Moss or Clay to see the swatch and its hex value. Click a row or use
the Up and Down keys. Escape closes the window. The application sleeps in
SDL’s event wait between input and window updates.

## Build and run

Place the Plague Scheme checkout beside the examples repo. Use a compiler
checkout with `pscm --host` support. Install CMake 3.20 or newer, SDL3
development files, a C/C++17 toolchain and desktop OpenGL 3.3 Core support.
From the examples repo run

```sh
git submodule update --init bitgui
cmake -S bitgui-palette -B build/bitgui-palette -DCMAKE_BUILD_TYPE=Release
cmake --build build/bitgui-palette --config Release
./build/bitgui-palette/bitgui_palette
```

With a multi-configuration generator the executable is in the build
directory’s `Release` folder. CMake copies BitGUI’s bitmap font beside it.

## How it works

The build translates [palette.scm](palette.scm) to C, then compiles and
links it with BitGUI and the native host. Scheme owns the swatches, layout,
hit testing and event loop. The host registers the procedures on startup.
Each Scheme library looks up the native procedures once during initialization.

The reusable [(plague sdl3) binding](../bindings/sdl3) exposes three procedures
for a single-window application.

| Procedure | Result |
| --- | --- |
| `(sdl-open-gl! title width height)` | Opens a double-buffered SDL3 window with a desktop OpenGL 3.3 Core context. Dimensions are positive integers in window coordinates. |
| `(sdl-wait-event)` | Waits for a supported SDL event. Returns `quit` or `redraw` as a symbol, an SDL scancode name string on key-down, or `(pointer-down x y)` on a primary-button press. Pointer coordinates start at the top left. |
| `(sdl-swap!)` | Presents the back buffer. |

The [BitGUI adapter](../bindings/bitgui/host.cpp) draws labels, choice rows and colored rectangles
in bottom-left window coordinates. It sets the GL viewport to the drawable
pixel dimensions before flushing the canvas. The host destroys the canvas
before releasing the context. Scheme can use these widgets without calling
OpenGL directly.
