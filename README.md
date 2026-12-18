# Plague Scheme examples

SDL Breakout, Cavern and Arthur embed Plague Scheme. Each builds against a sibling checkout of the evaluator so you can try runtime changes in a game on the next build. Sauerbraten provides a reference for how another engine uses its own scripting language, CubeScript.

The main project documents the REPL, the C embedding API and the matrix library used in the demos. [Plague Scheme documentation](https://github.com/mandala-dev/plague-scheme/tree/main/docs)

| Game | Screenshot | What the scripts do |
| --- | --- | --- |
| [SDL Breakout](sdl-breakout/README.md) | <img src="screenshots/sdl-breakout.jpg" width="160" alt="Ball and paddle beneath rows of colored bricks"> | Scheme callbacks update the ball, paddle and bricks and draw each frame. A headless test plays through wins and losses. |
| [Cavern](cavern/README.md) | <img src="screenshots/cavern.jpg" width="160" alt="An astronaut flying through a cavern"> | Scheme runs the astronaut’s simulation and rendering callbacks alongside Box2D physics and SDL audio. Headless tests replay flight and boss encounters. |
| [Arthur](Arthur/README.md) | <img src="screenshots/arthur.jpg" width="160" alt="First-person view of a dungeon enemy in Arthur"> | A persistent Scheme VM controls enemy decisions, spawn groups and progression through five dungeon levels. |
| [Sauerbraten](https://github.com/embeddedc/sauerbraten/tree/22ddcbc873048208f05852484b5d6be2957dcbd3) | <img src="screenshots/sauerbraten.jpg" width="160" alt="First-person view of the Complex map in Sauerbraten"> | The upstream SDL2 game uses CubeScript for configuration, key bindings and map scripts. |

## Compiled applications

| Application | Screenshot | What Scheme controls |
| --- | --- | --- |
| [Bracken Relay](bracken-relay/README.md) | <img src="screenshots/bracken-relay.png" width="160" alt="An operator and two guards on a white-on-black island"> | Destroy a jammer and hunt a marked warden on a white-on-black island. An animated flyover introduces the targets, Q opens the field map, and wolves close in if you linger. Compiled Scheme runs the game logic. |
| [Bridge Lab](linalg-lab/README.md#bridge-lab) | <img src="screenshots/linalg-bridge.png" width="160" alt="A loaded truss with blue tension members and orange compression members"> | Solve a truss for 21 cart positions. Drag its joints and remove a brace. |
| [Four-Pin Poster](linalg-lab/README.md#four-pin-poster) | <img src="screenshots/linalg-poster.png" width="160" alt="A pixel-art planet print projected onto four corner pins"> | Fit a homography and project a pixel-art print or checkerboard. |
| [Rubber-Sheet Map](linalg-lab/README.md#rubber-sheet-map) | <img src="screenshots/linalg-island.png" width="160" alt="An island and its coordinate grid bent around four landmarks"> | Fit a thin-plate spline to reshape the coast, roads, river and chart grid. |
| [Spline Racetrack](linalg-lab/README.md#spline-racetrack) | <img src="screenshots/linalg-track.png" width="160" alt="An orange car on an editable closed circuit"> | Fit a periodic cubic spline through draggable markers and drive the resulting circuit. |
| [Clockwork Warehouse](macro-arcade/README.md#clockwork-warehouse) | <img src="screenshots/macro-warehouse.png" width="160" alt="Crates, conveyors and a turn-by-turn replay"> | Hygienic tile and movement rules advance crates simultaneously. |
| [Fractal Print Shop](macro-arcade/README.md#fractal-print-shop) | <img src="screenshots/macro-print.png" width="160" alt="An editable motif beside its rotated print"> | Nested ellipses compose motifs into a stepped, recursive print. |
| [Pocket Animation Studio](macro-arcade/README.md#pocket-animation-studio) | <img src="screenshots/macro-clip.png" width="160" alt="An editable sprite above three keyframe tracks"> | Clip macros drive three independent animation tracks. |
| [Boss-pattern Choreographer](macro-arcade/README.md#boss-pattern-choreographer) | <img src="screenshots/macro-boss.png" width="160" alt="A green ship dodging a radial projectile pattern"> | Macros generate formation macros for a playable, scrubbable projectile score. |
| [Colossal Cave — The Well House](bitgui-adventure/README.md) | <img src="screenshots/bitgui-adventure.png" width="160" alt="The brick well house beside a stream"> | A compiled text adventure with six vector illustrations, a typed command parser and the opening grate puzzle from Colossal Cave. |
| [Signal Studio](bitgui-signal/README.md) | <img src="screenshots/bitgui-signal.png" width="160" alt="Oscilloscope with live and reference traces, signal controls and a timeline"> | Compiled Scheme generates a waveform shared by BitGUI’s scope controls, scrub timeline, searchable parameter tree and command console. |

The four Linalg Lab demos also have an independent Rust implementation with a repeatable drag-performance comparison. [Rust build and benchmark](linalg-lab-rust/README.md)

## Get the examples

Clone both repositories from the same directory. The submodule checkout brings in Sauerbraten’s engine and game data and the BitGUI widget library.

```sh
git clone https://github.com/mandala-dev/plague-scheme.git
git clone --recurse-submodules https://github.com/mandala-dev/plague-scheme-examples.git
cd plague-scheme-examples
```

If you already have the examples checkout, run `git submodule update --init` after pulling.

## Build and play

Follow the linked game guides for SDL Breakout, Cavern and Arthur. Breakout and Cavern require SDL 3.4 development files. Arthur uses C++17 and fetches raylib during CMake configuration. For a different evaluator checkout, pass `-DPLAGUE_SCHEME_SOURCE_DIR=/path/to/plague-scheme` when configuring any of the three games.

On Linux, build Sauerbraten with a C++ compiler, Make and development files for SDL2, SDL2_image, SDL2_mixer, OpenGL, X11 and zlib. From the examples checkout, run the following to open the Complex map.

```sh
make -C sauerbraten/src install CXX='c++ -std=gnu++14'
cd sauerbraten
./sauerbraten_unix -lcomplex
```
