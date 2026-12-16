# Signal Studio

A compiled Plague Scheme application built around BitGUI’s oscilloscope gallery.
Edit a 240-sample waveform, compare it with a captured reference, and scrub or
play the timeline to inspect the signal.

| View | Try it |
| --- | --- |
| **F1 · Scope** | Choose sine, triangle or square. Drag the cycles and gain sliders. Click **Capture reference**, then change the waveform to see the captured trace in amber. **Trace color** opens BitGUI’s HSV/RGB editor. Enter applies the color and Escape cancels. |
| **F2 · Parameters** | Type to filter the parameter tree. Left and Right fold or expand branches. Click a preset or press Enter to apply it and return to the scope. |
| **F3 · Console** | Enter `wave square`, `cycles 4`, `gain 50` or `frame 120`. Up recalls the previous command. `status` reports the shared signal state and `help` lists the commands. |

Click the transport icon to play or pause at 25 frames per second. Drag the
ruler to pause and inspect a frame. On the scope, Space toggles playback and
Left/Right step the probe. Escape returns to the scope or closes its window.

## Build and run

Place the Plague Scheme checkout beside the examples repo. Use a compiler with
`pscm --host`, CMake 3.20 or newer, SDL3 development files, a C/C++17
toolchain and desktop OpenGL 3.3 Core. From the examples repo run

```sh
git submodule update --init bitgui
cmake -S bitgui-signal -B build/bitgui-signal -DCMAKE_BUILD_TYPE=Release
cmake --build build/bitgui-signal --config Release
ctest --test-dir build/bitgui-signal -C Release --output-on-failure
./build/bitgui-signal/bitgui_signal
```

Multi-configuration generators put the executable in the build directory’s
`Release` folder. Keep the bundled bitmap font beside it.

## Inside the example

[signal.scm](signal.scm) compiles to C. It generates the samples, owns the
transport and reference trace, and implements the parameter actions and console
commands. The idle editor blocks in SDL’s event wait. Playback uses a timed
wait and computes the frame from elapsed monotonic time.

The [native bindings](../bindings/bitgui/host.cpp) use BitGUI’s timeline,
tree navigator, console with command history, color picker and HUD controls.
The console calls the compiled Scheme command procedure synchronously and
shows its returned text. The [upstream gallery](../bitgui/demo/gallery.cpp)
demonstrates the same widgets in C++.
