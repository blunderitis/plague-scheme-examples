# Plague Scheme examples

These games embed the Plague Scheme evaluator in an SDL3 host. Each game builds directly against a sibling checkout of the evaluator, so local runtime changes are available on the next build.

```sh
git clone https://github.com/mandala-dev/plague-scheme.git
git clone https://github.com/mandala-dev/plague-scheme-examples.git
cd plague-scheme-examples
```

| Game | What it exercises |
| --- | --- |
| [SDL Breakout](sdl-breakout/README.md) | A small host retains Scheme callbacks for gameplay and drawing. A headless test plays through wins and losses. |
| [Cavern](cavern/README.md) | A room-based adventure runs Scheme simulation and rendering callbacks alongside Box2D physics and SDL audio. Headless tests replay flight and boss encounters. |

Follow each game's build and play instructions from this directory. Both require the SDL 3.4 development package. Cavern's guide also lists its asset preparation tools and upstream licenses. For a different evaluator location, pass `-DPLAGUE_SCHEME_SOURCE_DIR=/path/to/plague-scheme` when configuring either game.
