# Colossal Cave — The Well House

A short illustrated adventure. Find your way from the end of the forest road
into the chamber under the steel grate. Each of the six locations has an
original 256 × 96 picture drawn with straight lines and solid colors.

Type a command and press Enter. Try `EAST` to explore the well house. `LOOK`
examines your surroundings, `EXITS` lists paths, and `I` checks your pockets.
`HELP` lists the other commands. Backspace edits the prompt, `RESTART` resets
the puzzle, and Escape closes the window.

## Build and play

Use a sibling Plague Scheme checkout with `pscm --host`, SDL3 development
files, CMake 3.20 or newer, a C/C++17 toolchain and desktop OpenGL 3.3 Core.
From the examples repository run

```sh
git submodule update --init bitgui
cmake -S bitgui-adventure -B build/bitgui-adventure -DCMAKE_BUILD_TYPE=Release
cmake --build build/bitgui-adventure --config Release
ctest --test-dir build/bitgui-adventure -C Release --output-on-failure
./build/bitgui-adventure/bitgui_adventure
```

Multi-configuration generators put the executable in the build directory’s
`Release` folder. Keep the font and license file beside the executable.

## Inside the example

The [room map and parser](lib/cave/world.sld), [illustrations](lib/cave/art.sld)
and [event loop](adventure.scm) compile to C. The game uses SDL text input
for commands and blocks while waiting for the next event. BitGUI draws the
prompt and the picture. The shared native adapter rasterizes Scheme paths
and polygons on an integer grid. The walkthrough test runs the compiled game
through a locked-grate attempt, key collection, entry into the cave and restart.

## Credits

The opening map, keys and grate puzzle are adapted from Will Crowther and Don
Woods’ Colossal Cave Adventure, using Eric S. Raymond’s Open Adventure 1.22.
This edition includes six locations and ends at the first chamber. The room
text, command handling and artwork were written for this example.
[Upstream game data](https://gitlab.com/esr/open-adventure/-/blob/1.22/adventure.yaml)
and [BSD 2-Clause notice](OPEN-ADVENTURE-LICENSE).
