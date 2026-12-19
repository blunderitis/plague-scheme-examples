# SDL Breakout

Move the paddle with **Left** and **Right**, press **Z** to start, and press **Up** to launch the ball. Break all 20 bricks to win. After a win or a miss, press **Z** to play again. **Esc** or closing the window quits.

## Build and play

You need a C99 compiler, CMake 3.20 or newer, and the SDL 3.4 development package. From the root of the [examples checkout](../README.md).

```sh
cmake -S sdl-breakout -B build/sdl-breakout -DCMAKE_BUILD_TYPE=Release
cmake --build build/sdl-breakout --config Release
./build/sdl-breakout/bin/Release/sdl-breakout
```

On Windows, run `build\sdl-breakout\bin\Release\sdl-breakout.exe`. If CMake cannot locate SDL, add `-DCMAKE_PREFIX_PATH=<SDL-install-prefix>` to the configure command. The build copies the scripts and assets beside the executable and links the evaluator from the sibling plague-scheme checkout.

## How the game works

[game.scm](game.scm) owns the game state, fixed-step physics, brick and paddle collisions, menus, and draw order. [main.c](main.c) owns the window, keyboard, textures, and audio streams. It registers four native procedures for drawing and sound, evaluates the script once, and retains its `tick` and `draw` procedures across frames using the [public embedding API](https://github.com/blunderitis/plague-scheme/blob/main/src/embed/eval.h). The game runs silently when no playback device is available. To try script edits, rebuild to copy them and restart the game.

Run the deterministic gameplay check with:

```sh
ctest --test-dir build/sdl-breakout -C Release --output-on-failure
```

The check uses SDL's dummy video and audio drivers. It exercises start, paddle movement, launch, wall and paddle bounces, brick removal, win, loss, restart, and rendering after VM collection.

## Source and assets

Ported from [Elias Daler’s SDL Breakout, revision 9270af4](https://github.com/eliasdaler/sdl_breakout/tree/9270af44d6c9dc1d53f54ab004a440dcbd90347f). The Scheme gameplay follows the original 256 × 240 board, 5 × 4 brick formation and angle-based paddle rebound. The sprites and sound effects come from that revision. The music was converted to 22.05 kHz mono PCM WAV for SDL playback. Menu text uses SDL's built-in bitmap font. The upstream public-domain dedication is in [LICENSE.upstream](LICENSE.upstream).
