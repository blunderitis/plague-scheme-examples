# Linalg Lab

Four interactive examples use the optional Plague Scheme linear algebra binding.
Click a tab or press **F1–F4** to switch. Each tab keeps its edits. **R** resets
the current experiment and **Escape** closes the window.

## Bridge Lab

Drag a mint joint to change the truss, drag the cart or scrub the load slider,
and press **Space** to roll the cart across the span. Blue members carry tension
and orange members carry compression. The thin outline shows the unloaded shape.
Press **B** to remove the diagonal. The frame can now fold. Press **B** again to
repair it and resume in the same VM.

The model assumes pin joints, elastic bars and small displacements. The left
support is pinned and the right support is a roller. The transpose of the
compatibility matrix maps bar forces to loads. A solve with 21 right-hand sides
finds the forces for every cart position. A second solve recovers joint
displacements from bar extensions. Removing the brace zeros its contribution,
and the model catches the resulting singular solve. [Bridge model](lib/lab/bridge.scm)

## Four-Pin Poster

Drag a corner to hang the original pixel-art print in perspective. Press **G**
to switch to a checkerboard. The source preview shows the undistorted image.
Dragging stops at the last valid position when the four corners would cross.

Four corner correspondences determine eight coefficients of a homography.
A single matrix product projects the entire lattice of pixel corners, followed
by division by each point’s homogeneous coordinate. Adjacent tiles share their
projected vertices. [Poster model](lib/lab/poster.scm)

## Rubber-Sheet Map

Drag Port, Ridge, Ford or Cape and watch the terrain and chart grid follow.
The four corners stay fixed. Press **G** to toggle the grid.

A thin-plate spline fits the two target coordinates together. The chart caches
the radial basis values at its original vertices. A drag updates the coefficients
and multiplies them by that basis to redraw the coast, roads and river.
[Island model](lib/lab/island.scm)

## Spline Racetrack

Drag any of the eight markers to reroute the car. **T** shows the tangent at
each marker. **Space** pauses or restarts the car.

A cyclic system solves for both components of the derivative at each knot.
Multiplying the Hermite basis by the positions and derivatives samples the
closed track. The car follows those samples, with its nose pointed toward the
next one. [Track model](lib/lab/track.scm)

## Build and run

Use sibling checkouts of this repository and plague-scheme, including the
`(plague linalg)` binding. Install CMake 3.20 or newer, C and C++17 compilers,
SDL3, desktop OpenGL 3.3, and matching CBLAS and LAPACKE development libraries.
The example enables `PSCM_ENABLE_LINALG` during configuration. From the examples
repository run

```sh
git submodule update --init bitgui
cmake -S linalg-lab -B build/linalg-lab -DCMAKE_BUILD_TYPE=Release
cmake --build build/linalg-lab --config Release
ctest --test-dir build/linalg-lab -C Release --output-on-failure
./build/linalg-lab/linalg_lab
```

Multi-configuration generators put the executable and its bitmap font under
`build/linalg-lab/Release`. Use `CMAKE_PREFIX_PATH` for dependencies installed
outside the system search path. To use another interpreter checkout, set
`PLAGUE_SCHEME_SOURCE_DIR` at configure time.

The graphical application is compiled Scheme. All four models also run through
the evaluator. The eight headless tests exercise bridge repair, perspective
correspondences, landmark interpolation and continuity at the lap boundary.

The same four demos have a standalone Rust counterpart. [Build and compare both versions](../linalg-lab-rust/README.md)
