# Steiner Trees & Soap Bubbles (C++ / OpenGL)

An interactive Windows app about minimal networks and minimal surfaces, built
like the Gray-Scott app: plain Win32 plus OpenGL 3.3 core, no third-party
dependencies, with a side panel of native controls.

It has three modes. Each starts from random points and gradually finds the
structure with the least total length or area.

| Mode | Starts from | Converges to |
|---|---|---|
| **Steiner tree · 2D** | random terminals in the plane | a short network with 120° Steiner junctions (a soap film between two plates with pins) |
| **Steiner tree · 3D** | random terminals in a cube | the same, in space |
| **Soap bubbles · 3D** | random seed points blown into bubbles | a cluster that obeys Plateau's laws, ray traced with thin-film interference |

## Gallery

All images are captured from the app. The chart in the corner of each one
tracks tree length or film area as the structure settles.

| | |
|---|---|
| ![Soap bubble cluster, studio](docs/gallery/bubbles-cluster-studio.jpg)<br>**Bubble cluster** · Studio · thin-film colours reflecting the softboxes | ![Triple bubble, studio](docs/gallery/bubbles-triple-studio.jpg)<br>**Triple bubble** · Studio · three walls meet at 120° along one line |
| ![Double bubble, studio](docs/gallery/bubbles-double-studio.jpg)<br>**Double bubble** · Studio · the wall bulges into the larger bubble | ![Compact foam, park](docs/gallery/bubbles-foam-park.jpg)<br>**Compact foam** · Park · internal walls and Plateau borders |
| ![Bubble cluster, sunset](docs/gallery/bubbles-cluster-sunset.jpg)<br>**Bubble cluster** · Sunset | ![Steiner tree, 2D random](docs/gallery/steiner2d-random.jpg)<br>**Steiner tree · 2D** · 30 random points (dashed: MST) |
| ![Steiner tree, 2D ladder](docs/gallery/steiner2d-ladder.jpg)<br>**Steiner tree · 2D** · ladder, with full Steiner trees across square cells | ![Steiner tree, 2D ring](docs/gallery/steiner2d-ring.jpg)<br>**Steiner tree · 2D** · ring with inner points |
| ![Steiner tree, 2D clusters](docs/gallery/steiner2d-clusters.jpg)<br>**Steiner tree · 2D** · clustered points | ![Steiner tree, 3D random](docs/gallery/steiner3d-random.jpg)<br>**Steiner tree · 3D** · 20 random points in a cube |
| ![Steiner tree, 3D cube frame](docs/gallery/steiner3d-cube-frame.jpg)<br>**Steiner tree · 3D** · points on a cube's corners and edges | |

## Build

```
build.cmd            # Debug and Release
build.cmd Release    # Release only
```

Outputs `bin\Release\SteinerTree.exe`. Needs Visual Studio 2022 (or Build
Tools) with the C++ desktop workload, and a GPU with OpenGL 3.3.

A prebuilt `SteinerTree.exe` is on the
[Releases page](https://github.com/dchneric/SteinerTree/releases).

## Controls

| Input | Action |
|---|---|
| 1 / 2 / 3 | Steiner 2D / Steiner 3D / bubbles |
| Click, drag (2D) | Add a terminal, move a terminal |
| Right-click (2D) | Delete a terminal |
| Drag, wheel (3D) | Orbit, zoom |
| Right-click (bubbles) | Pop the bubble under the cursor |
| Space | Pause |
| R | New points or a new cluster |
| M / S / A | MST overlay / topology search / auto-rotate |
| B / P / E | Add a bubble / pop a bubble / next environment |
| Q | Bubble render resolution: 100 %, 75 % (default), 50 %, 35 % |
| V, H, F11 | Reset view, hide the panel, full screen |

The chart in the corner tracks tree length (dashed line: MST length) or total
film area (dashed line: the area if every bubble were a separate sphere).

## The Steiner tree heuristic (`sim/SteinerSolver`)

1. **Grow the MST.** Its edges are added shortest first, as in Kruskal's
   algorithm.
2. **Relax.** Each Steiner point takes damped Weiszfeld steps towards the
   Fermat–Torricelli point of its neighbours.
3. **Sprout.** Where two edges meet at less than 120°, at a terminal or at a
   Steiner point of degree 4 or more, a new Steiner point is inserted and
   grows outwards.
4. **Collapse.** A Steiner point that reaches a neighbour merges into it. One
   left with fewer than three edges is removed.
5. **Topology search.** When the tree stops changing, the solver cuts a random
   edge (longer edges are likelier). It reconnects the two parts by one of
   their three shortest links, re-optimises, and keeps the change only if the
   tree is shorter. This escapes local minima.

At convergence every Steiner point has three edges at 120°. The panel shows
the smallest Steiner angle, and the ratio of tree length to MST length (it is
never below √3/2 ≈ 0.866).

## The bubble model (`sim/BubbleCluster`, `render/Shaders.cpp`)

Each bubble *i* is a sphere with the normalised function
`f_i(x) = (|x − c_i|² − r_i²) / r_i`. A point belongs to the bubble with the
smallest negative `f`, or to the air when every `f_i` is positive. So every
film is a sphere:

- the outer films are `f_i = 0`;
- the wall between two bubbles is `f_i = f_j`, a sphere whose curvature is
  `1/r_i − 1/r_j`, the Young–Laplace pressure difference.

When two touching bubbles sit at the distance `d² = r_i² + r_j² − r_i r_j`,
their three films meet at exactly 120°, which is the standard double bubble.
The simulation holds every pair of touching bubbles at that distance, so each
triple junction is at 120° as well.

Each bubble's radius is adjusted until its cell volume, estimated by
stratified Monte Carlo, matches its target volume. Weak cohesion brings
bubbles into contact, which lowers the total area. The total area itself is
estimated by sampling every outer film and every wall.

**Rendering** is an analytic ray tracer in a fragment shader:

- **Film crossings.** Along a ray every `f_i` is quadratic, so the next film
  is the first root of `f_cell − f_k`. That is O(N) work per film crossed.
- **Interference colour.** Each film gets the Airy reflectance of a water
  film (n = 1.33) for s and p polarisation at 24 wavelengths. The result is
  converted to sRGB with the CIE 1931 colour-matching functions (Wyman et al.
  2013 fit).
- **Film thickness.** Gravity drains the film, so it thins towards the top and
  black film appears at high *Drainage*. Domain-warped noise stirs it.
- **Plateau borders.** The liquid channels at triple junctions are drawn as
  glassy highlights.
- **Environments.** Studio softboxes on a black backdrop (the classic bubble
  photograph), a park in daylight, or a sunset. Output is ACES tone-mapped.
- **Speed.** *Resolution* traces at a fraction of the window size and scales
  the image up smoothly. On large or high-DPI windows, 75 % or 50 % roughly
  doubles the frame rate. *Quality* adds 2 or 4 samples per pixel for
  smoother edges.

## Source layout

| Folder | Contents |
|---|---|
| `src/gl/` | OpenGL loader, WGL context, shader programs |
| `src/core/` | Vectors, matrices, orbit camera |
| `src/sim/` | Steiner solver, point layouts, bubble cluster physics |
| `src/render/` | GLSL sources and the renderer |
| `src/ui/`, `src/app/` | Win32 helpers, main window, control panel |
