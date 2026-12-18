# Bracken Relay

An opening flyover traces the route from the West Cairn jammer to the warden
at North Spit and back to the south landing pad. Press Enter to skip it.
Destroy the jammer with a bomb and eliminate the white-sashed warden in
either order. The mission ends when both objectives are complete.

Press Q at any time to pause and open the field map. It lists both objectives,
checks off completed goals and marks your position and each remaining target.
Reading the map also pauses the introduction and the wolves’ hesitation timer.

Six rifle guards patrol the island. Their twin white sleeve bands distinguish
them from the operator with the pack. Once alerted, they close the distance
between shots and pursue you beyond their initial sighting range. One hit drops
a guard. When you take a hit, a white outline briefly traces your current pose.
A third hit without treatment ends your mission.

Click once per shot. Both sides use the same fast, tapered white round. The
reticle snaps to one of 32 headings and the rifle fires when it lines up.
Press E to drop prone or stand up. Crawling slows movement and turning.
Press Space to throw a bomb at the reticle. The flash breaks into pixel embers and
rolling smoke. A fragment shader draws the blast in sixteen animation frames,
using black-and-white dithering for the cooling smoke.

Linger within one metre for 12 seconds and a warning appears. At 18 seconds a
pack approaches from different directions. Moving out of the area, firing a
round or throwing a bomb resets the timer. Once the wolves arrive they keep
chasing. You can outrun them standing, shoot them or catch them in a blast.

Explore around landmarks for field dressings and spare bombs. You can see a
cache up close and collect it by walking over it. Each restores one health
point or one bomb, up to three. A full inventory leaves the cache in place.

![The operator and two rifle guards at West Cairn in the playable build](../screenshots/bracken-relay.png)

The slow pace and independent reticle take inspiration from MicroProse's
*Airborne Ranger*. The island, characters, mission and procedural models were
made for this example. [MIT license](LICENSE)

## Controls

| Input | Action |
| --- | --- |
| WASD or arrow keys | Walk relative to the screen |
| Mouse | Select a shooting heading independently of walking |
| E | Toggle standing and prone |
| Left mouse | Fire one round per press |
| Q | Open or close the objective map |
| Space | Throw one bomb at the reticle |
| Enter | Skip the opening flyover |
| R | Restart the mission |
| Escape | Quit |

## Build and run

Use sibling checkouts of `plague-scheme` and `plague-scheme-examples`. Install
CMake 3.20 or newer, C and C++17 compilers, SDL3 development files and desktop
OpenGL 3.3. Run these commands from the examples repository on Linux.

```sh
git submodule update --init bitgui
cmake -S bracken-relay -B build/bracken-relay -DCMAKE_BUILD_TYPE=Release
cmake --build build/bracken-relay
ctest --test-dir build/bracken-relay --output-on-failure
./build/bracken-relay/bracken_relay
```

With a multi-configuration generator, build with `--config Release` and run the
binary from the Release directory. The build copies the BitGUI demo font beside
the executable.

## Implementation and frame timing

Compiled Scheme owns both objectives, the patrols and wolf pack, stance, turn timing,
shots, damage, bombs and supply caches. The host picks a heading from Scheme’s direction table after each
movement step. It clips the reticle along that ray at the edge of the playfield.
The OpenGL renderer uses each actor’s current facing and muzzle position for both
firing poses. Black faces and broken white edges give the trees, terrain and
figures their silhouettes. BitGUI draws the HUD.
[Mission model](lib/bracken/mission.sld) · [Combat model](lib/bracken/combat.sld) · [Game loop](game.scm)

CTest covers objective ordering and completion, wolf warnings and bites, pack
pursuit, rifle and bomb hits, all 32 headings, reticle clipping, firing stances,
guard pursuit and supply caches. The rendered replay skips the flyover, opens
and closes the map with Q, fires one shot, uses a cache and destroys the
jammer with a bomb. Run it with Mesa’s software renderer on Linux using the
following command.

```sh
SDL_VIDEODRIVER=offscreen LIBGL_ALWAYS_SOFTWARE=1 \
  ./build/bracken-relay/bracken_relay --benchmark
```

The replay advances the simulation at a fixed 1/60 s per frame. It skips 40
warm-up frames and records 320 wall-clock samples from input sampling through
completion of the GL draw. Buffer swap and optional image readback are outside
the timed interval. Pass a PPM filename after `--benchmark` to capture frame
95, or add a frame index (0–359). Frame 23 shows the objective map and frame
207 shows a bomb bursting.

On an Intel Core i5-6500T running Linux with llvmpipe (LLVM 22.1.8), the
1000 × 640 Release build measured 7.17 ms median and 9.57 ms at the 95th
percentile in one replay.
