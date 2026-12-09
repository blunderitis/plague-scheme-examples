# Cavern

A playable SDL3 and Plague Scheme port of Kyle Schaub’s [Cavern](https://github.com/challacade/cavern/tree/e2465a2e31753612579d39a778e8548e7d7af7dd). Explore the caves exposed by an asteroid impact. Find the blaster, rocket launcher, spear gun, health upgrades and Aqua Pack, defeat the boss, then leave through the upper passage.

## Build and play

Install C99 and C++11 compilers, CMake 3.20+, Git, Python 3, FFmpeg with the drawtext filter, and the SDL 3.4 development package. Run these commands from the root of the [examples checkout](../README.md).

```sh
cmake -S cavern -B build/cavern -DCMAKE_BUILD_TYPE=Release
cmake --build build/cavern --config Release
./build/cavern/bin/Release/cavern
```

On Windows the executable is `build\cavern\bin\Release\cavern.exe`. Set `CMAKE_PREFIX_PATH` to the SDL installation prefix if needed. The first configure downloads Cavern, the LÖVE 11.5 source archive for Box2D, and the stb_truetype header into the build tree. For offline builds, supply local copies through `CAVERN_UPSTREAM`, `FETCHCONTENT_SOURCE_DIR_LOVE_PHYSICS`, and `FETCHCONTENT_SOURCE_DIR_STB_FONT`. The latter points to the directory containing `stb_truetype.h`.

| Control | Action |
| --- | --- |
| Click New Game / Continue | Start or load a checkpoint |
| Any key or click during the briefing | Show the skip prompt, then skip on a second press |
| Enter | Start or advance a completed message |
| C on the title screen | Continue from disk |
| WASD or arrows | Fly |
| Mouse / left button | Aim / fire |
| Space or mouse wheel | Cycle acquired weapons |
| M / Esc | Mute / quit |

Crossing a checkpoint restores health and saves the room, position and equipment in SDL's per-user preference directory. Rockets open cracked rock. Shooting vines makes them sink. Crossing a water surface without the Aqua Pack starts a three-second drowning timer. The spear gun fires underwater. Death triggers an automatic checkpoint reload.

## Implementation and verification

The [game](game.scm), [sequences](sequence.scm), [encounters](encounters.scm), and [effects](effects.scm) run in one persistent evaluator VM. Scheme owns the fixed-step simulation, camera, game states, weapons, encounters, inventory and draw order. [physics.cpp](physics.cpp) exposes LÖVE 11.5’s Box2D solver to Scheme. [main.c](main.c) retains the Scheme update and draw procedures, supplies input and implements SDL drawing, audio and checkpoint storage. The [build-time asset reader](prepare.py) reads all 28 numbered Tiled rooms plus the boss, post-boss and credits maps. The built game needs only the executable, SDL and its adjacent `data` directory.

The [published web archive](https://www.challacade.com/games/cavern/cavern.love) compared on December 9, 2026 has SHA-256 `170798cf5d0c360408b4dfe9aef96e928bad3c8ae906b52228e3b61dd1f7e448`. The [web player](https://www.challacade.com/games/cavern/player.js) loads LÖVE 11.5. Its Box2D source tree matches the one in LÖVE 11.4 byte for byte. All 257 packaged files match the pinned checkout after normalizing Windows path separators and text line endings. The port uses the published 1152 × 768 framing, camera bounds from the room layer, and terrain tiles from the exported gameplay maps.

The regression fixture includes measurements from the published archive running under LÖVE 11.4. At 60 Hz it checks the first checkpoint and tutorial handoff, four samples of horizontal flight, and the first three steps of a blaster shot. It also exercises the boss reveal, charged laser, death sequence, and flight out of the credits. A second fixture replays 1,911 frames of movement captured from the 11.5 browser runtime, from the tutorial through the third room. Both door crossings, two nonfatal spike hits and the fatal hit occur on the same frames. The maximum measured pilot-position difference on that route was 0.049 quarter-scale world units. A 1,200-frame browser capture checks an armed pilot against the boss, including the first laser, summoned bats, fatal hit, and a blaster bolt that lands after the pilot dies. A separate encounter test fights the full-health boss using normal controls and reaches the post-boss room. The host reproduces the browser runtime’s seeded random sequence for enemy timing and damage. Full-game frame, audio and input-replay equivalence remains unverified.

```sh
ctest --test-dir build/cavern -C Release --output-on-failure
```

The test drives the normal Scheme game with SDL's dummy drivers, visits every gameplay map, checks gate and weapon interactions, exercises death and respawn, and verifies the boss and ending transitions. It leaves the player’s save file alone.

### Investigating a frame hitch

Run `./build/cavern/bin/Release/cavern --profile` to print slow frames to stderr during play. Each row gives the number of fixed simulation ticks and milliseconds spent polling input, updating, drawing, and presenting the frame. The final column includes the vertical-sync wait and music queue maintenance. A row is printed when pre-presentation work exceeds the 60 Hz simulation budget or the entire iteration takes over 25 ms. Native callbacks count toward the update or draw that invoked them.

On a Linux Release replay of the second room, timing 800 update/draw pairs showed that expanding standard `case` forms on each invocation was a significant evaluator cost. Direct clause dispatch reduced mean update-plus-draw time from 2.60 ms to 1.86 ms. The post-change 99th percentile was 4.42 ms. Event polling averaged 0.02 ms, and the longest collection measured in that sample was 2.42 ms. These measurements exclude the display swap. During a separate boss-room replay, queuing the 15 MB music buffer took 15.6 ms with a copy and under 0.01 ms when borrowing the immutable samples.

## Attribution and assets

The physics library comes from [LÖVE 11.5](https://github.com/love2d/love/tree/6eb8d546736d5915a8b5af30b2cf33456dfdcb1a/src/libraries/Box2D). Text rendering uses [stb_truetype](https://github.com/nothings/stb/blob/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_truetype.h) with Cavern’s original Russo One and VT323 fonts.

Original game, art, maps and music by Kyle Schaub (Challacade). The game-code license is included in [LICENSE.upstream](LICENSE.upstream). Upstream distributes the maps, sprites, sounds and music under **CC BY-NC-ND 4.0**. The build obtains them from the pinned checkout and prepares local runtime data, including WAV audio and room geometry. The upstream asset licenses are copied into the build’s data directory. See the [original license notices](https://github.com/challacade/cavern/tree/e2465a2e31753612579d39a778e8548e7d7af7dd#license) before redistributing assets or packaged builds.
