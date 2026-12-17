# Linalg Lab in Rust

An independent Rust implementation of Bridge Lab, Four-Pin Poster, Rubber-Sheet Map
and Spline Racetrack. The Rust code owns the matrices, scene state, input handlers
and drawing commands. A C++ adapter provides SDL3, BitGUI and the CBLAS/LAPACKE
entry points. The executable builds from this examples checkout using the native dependencies
listed below.

Use **F1–F4** or the tab buttons to switch demos and drag the handles to edit.
**B** removes or restores the bridge brace, **G** toggles the poster checkerboard or
map grid, **T** shows track tangents, and **Space** runs or pauses the cart or car.
**R** resets the selected demo. **Escape** exits. [Models and controls](../linalg-lab/README.md)

## Build and run

Install Rust 1.77 or newer, CMake 3.20 or newer, C/C++17 toolchains, SDL3,
desktop OpenGL 3.3, and matching CBLAS and LAPACKE development libraries. CMake
builds the Rust code directly with rustc. Run from the examples repository.

```sh
git submodule update --init bitgui
cmake -S linalg-lab-rust -B build/linalg-lab-rust -DCMAKE_BUILD_TYPE=Release
cmake --build build/linalg-lab-rust --config Release
ctest --test-dir build/linalg-lab-rust -C Release --output-on-failure
./build/linalg-lab-rust/linalg_lab_rust
```

With a multi-configuration generator the executable and font are in the
configuration subdirectory. A non-system numerical library prefix can be supplied
through `CMAKE_PREFIX_PATH`. The headless check exercises the four models,
including a singular bridge solve and repair.

When a scene or control changes, update the Scheme and Rust versions together.
The Linalg Lab workflow builds both, runs the model checks, and compares
framebuffer captures from the same drag replay on pushes and pull requests.
It reports timings and checks correctness on the runner. [CI workflow](../.github/workflows/linalg-lab.yml)

## Measured drag performance

On 17 December 2026 both applications ran on the same Intel Core i5-6500T Linux
x86-64 machine with SDL 3.4.20 and Mesa llvmpipe (LLVM 22.1.8). Both binaries
used the same Netlib CBLAS and LAPACKE shared objects. Generated C and the C++
hosts used Clang 21.1.8 Release builds. Rust used rustc 1.100.1 at opt-level 3.

### Compiled Scheme before and after the compiler changes

The original executable and the rebuilt executable ran in alternating order
for four pairs, giving 480 timed drags per demo per build. All 32 paired
framebuffer captures matched pixel for pixel. Update and frame times are in
milliseconds. Speedup uses median full-frame time.

| Demo | Before update median | After update median | Before frame median | After frame median | Speedup | Before frame P95 | After frame P95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Bridge Lab | 11.41 | 2.47 | 18.05 | 5.85 | 3.09× | 23.31 | 8.25 |
| Four-Pin Poster | 27.85 | 4.79 | 86.30 | 26.63 | 3.24× | 110.57 | 32.90 |
| Rubber-Sheet Map | 14.72 | 2.52 | 42.13 | 15.98 | 2.64× | 56.67 | 20.22 |
| Spline Racetrack | 5.04 | 1.17 | 23.63 | 7.21 | 3.28× | 29.89 | 9.64 |

In the original build, 22.8% of main-thread CPU samples landed in
`scm_runtime_collect` and its object tracer. The compiler now keeps simple
operand reads in local variables, emits a single return continuation where
execution can resume, and captures immutable variables by value. Captured
variables assigned with `set!` still share a location.

A separate instrumented replay counted calls to `calloc` from
`scm_session_object`, including startup and warm-up. Calls fell from
149,140,245 to 30,508,315. Cumulative requested bytes fell from 18.61 GB to
3.88 GB. The timing runs used the original scene code and ran without this
instrumentation.

On the optimized replay the collector and tracer accounted for 17.6% of
main-thread CPU samples. Integer magnitude division (`mag_div`) accounted
for 8.5%, up from 2.3% of the original profile.

### Optimized Scheme and Rust

A separate four-pair run compared the rebuilt Scheme application with Rust.
It yielded 480 timed drags per demo per implementation. All 32 paired
framebuffer captures matched pixel for pixel.

| Demo | Scheme update median | Rust update median | Scheme frame median | Rust frame median | Scheme frame P95 | Rust frame P95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Bridge Lab | 2.41 | 0.017 | 5.73 | 2.12 | 8.11 | 3.26 |
| Four-Pin Poster | 4.66 | 0.026 | 25.53 | 5.95 | 30.57 | 8.24 |
| Rubber-Sheet Map | 2.49 | 0.032 | 15.79 | 6.27 | 19.56 | 8.90 |
| Spline Racetrack | 1.12 | 0.015 | 7.14 | 2.18 | 9.72 | 3.46 |

Four-Pin Poster had the largest absolute gap. During a drag, both implementations
solve the same 8 × 8 system, project 315 grid vertices, and draw 280 coloured tiles
plus their source preview. The optimized Scheme update took 4.66 ms at the
median. Completing the full frame took 25.53 ms, compared with 5.95 ms in Rust.

## Reproduce the comparison on Linux

Build both versions in Release mode with the same numerical libraries and checkout
of BitGUI. The Scheme build uses the sibling plague-scheme checkout with the
linalg binding. The commands below assume a single-configuration generator.

```sh
cmake -S linalg-lab -B build/linalg-lab -DCMAKE_BUILD_TYPE=Release
cmake --build build/linalg-lab
cmake --build build/linalg-lab-rust --target lab_replay
python3 linalg-lab-rust/bench/compare.py \
  build/linalg-lab/linalg_lab build/linalg-lab-rust/linalg_lab_rust \
  build/linalg-lab-rust/liblab_replay.so --rounds 4
```

To benchmark a compiler change, save the original Scheme executable and its font
before rebuilding the example with the modified sibling compiler.

```sh
mkdir -p build/linalg-before
cp build/linalg-lab/linalg_lab build/linalg-lab/7x13B.bdf build/linalg-before/
```

After changing the compiler, run the same replay against both Scheme builds.

```sh
cmake --build build/linalg-lab --target linalg_lab
python3 linalg-lab-rust/bench/compare.py \
  build/linalg-before/linalg_lab build/linalg-lab/linalg_lab \
  build/linalg-lab-rust/liblab_replay.so --labels Before After --rounds 4
```

The driver delivers mouse drags through each application's SDL event loop at
880 × 540. Each scene gets 24 warm-up drags followed by 120 measured drags.
Each pair starts fresh processes and reverses the run order for the next pair.
The bridge cart and race car are paused so animation deadlines do not pace the
workload. Each drag changes the model and redraws the entire window.

- **Update** runs from SDL returning the drag event to the first GL clear. This
  includes event dispatch, model reconstruction, numerical calls, and entry into
  drawing.
- **Frame** uses the same start and ends when GL finishes rendering the new frame.
  It includes the update. Input waiting, buffer swap, and screen readback are
  outside the timer.
- The driver captures the first and last measured drag in each scene. It checks
  that both moved and reports how many pixels differ between implementations.
  The replay rejects a mismatch exceeding 0.1% of the framebuffer.

These are interactive, small-matrix workloads with an offscreen software renderer.
The measurements include each language's representation of points and matrices,
temporary allocations, calls into the native libraries, and preparation of drawing
commands. Attributing time to individual kernels or Scheme runtime operations requires
separate profiling.
