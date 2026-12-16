# Macro Arcade

Four interactive Scheme programs share an SDL3 window. Click a tab or press
**F1–F4** to switch. Each tab keeps its edits. Switching tabs pauses the
animation or the arena, and Escape closes the window.

## Clockwork Warehouse

Push a crate onto each gold pressure plate, then walk through the gate.
Arrows move or push, and Space advances the conveyors while you stand still.
Click a board in the replay strip to branch from that turn. E lets you swap
floor and belt tiles with the mouse. R restarts the current layout and N
switches between the two rooms. The replay keeps up to 64 boards.

The [tile and rule macros](lib/arcade/warehouse.sld) separate room notation
from simulation. A conveyor turn reads one snapshot, so even adjacent crates
move only one square. The [fixture](lib/warehouse-check.scm) checks a complete
winning route against handwritten boards, reverses crate iteration order and
places the player in front of a moving train.

## Fractal Print Shop

Click the 4 × 4 motif to cycle its inks. Up and Down change subdivision depth.
Left and Right step through stamp order and A reveals the full proof.
Rotating an asymmetric motif makes a misplaced or reversed stamp visible.

The [block macro](lib/arcade/print.sld) uses nested ellipses for rows with
different numbers of cells. Rotations compose with their enclosing block.
The [fixture](lib/print-check.scm) compares ordered positions, sizes and
quarter-turns, including empty rows and a repeated painter with a side effect.

## Pocket Animation Studio

Click the character pixels to redraw the sprite. Space plays or pauses the
32-frame hop. Click a track or use Left and Right to scrub. Gold marks are
keyframes for the character’s lift, shadow and sparks.

[define-clip](lib/arcade/clip.sld) compiles tracks of unequal length into a
clip with a looping or held ending. The [fixture](lib/clip-check.scm) checks
empty tracks, held poses, wraparound and a side-effecting frame expression.

## Boss-pattern Choreographer

Space starts a flight. Use the arrows or click inside the arena to move the
green ship between bursts. Click the ruler to rehearse any tick. Tab changes
between sequential and overlapping formations, P rotates their launch phase,
and D changes the delay. R restarts. A flight ends on collision or when the
last projectile clears.

[define-pattern](lib/arcade/boss.sld) generates variadic formation macros.
Each generated transformer uses its own ellipsis. Sequence, parallel and
repeat combine those formations into a score. The [fixture](lib/boss-check.scm)
checks launch times, angles, positions and collision decisions, including
an imported generator called where private helper names are shadowed.

## Build, run and test

Place the current Plague Scheme checkout beside the examples repo. This
example exercises the compiler fixes for imported macro generators and forward
references in included files. Use CMake 3.20 or newer, SDL3 development files,
a C/C++17 toolchain and desktop OpenGL 3.3 Core. From the examples repo run

```sh
git submodule update --init bitgui
cmake -S macro-arcade -B build/macro-arcade -DCMAKE_BUILD_TYPE=Release
cmake --build build/macro-arcade --config Release
ctest --test-dir build/macro-arcade -C Release --output-on-failure
./build/macro-arcade/macro_arcade
```

Multi-configuration generators put the executable in the build directory’s
`Release` folder. Keep the bitmap font beside it. The tests run without a
display. Four positive programs run once as compiled executables and once
through the evaluator. Both drivers also reject five malformed or shadowed
forms. Each rejection test checks the exit status and diagnostic.
