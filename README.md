# Steiner Trees & Soap Bubbles (C++ / OpenGL)

An interactive Windows app about minimal networks and minimal surfaces, built
like the Gray-Scott app: plain Win32 plus OpenGL 3.3 core, no third-party
dependencies, with a side panel of native controls.

It has four modes. Each starts from random points and gradually finds the
structure with the least total length or area.

| Mode | Starts from | Converges to |
|---|---|---|
| **Steiner tree · 2D** | random terminals in the plane | a short network with 120° Steiner junctions (a soap film between two plates with pins) |
| **Steiner tree · 3D** | random terminals in a cube | the same, in space |
| **Soap bubbles · 3D** | random seed points blown into bubbles | a cluster that obeys Plateau's laws, ray traced with thin-film interference |
| **Soap bubbles · 2D** | random seed points in the plane | a planar cluster of circular arcs meeting at 120°, drawn as a bubble raft seen from above |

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
| ![Steiner tree, 3D cube frame](docs/gallery/steiner3d-cube-frame.jpg)<br>**Steiner tree · 3D** · points on a cube's corners and edges | ![Soap bubbles, 2D raft](docs/gallery/bubbles2d-raft.jpg)<br>**Soap bubbles · 2D** · 16 bubbles: arcs, 120° junctions, Plateau borders |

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
| 1 / 2 / 3 / 4 | Steiner 2D / Steiner 3D / bubbles 3D / bubbles 2D |
| Click, drag (2D) | Add a terminal, move a terminal |
| Right-click (2D) | Delete a terminal |
| Drag, wheel (3D) | Orbit, zoom |
| Right-click (bubbles) | Pop the bubble under the cursor |
| Click, wheel (2D bubbles) | Blow a new bubble at the cursor, zoom |
| Space | Pause |
| R | New points or a new cluster |
| M / S / A | MST overlay / topology search / auto-rotate |
| B / P / E | Add a bubble / pop a bubble / next environment |
| Q | Bubble render resolution: 100 %, 75 % (default), 50 %, 35 % |
| V, H, F11 | Reset view, hide the panel, full screen |

The chart in the corner tracks tree length (dashed line: MST length) or total
film area (dashed line: the area if every bubble were a separate sphere). In
the 2D bubble mode it tracks film length against separate circles.

## How it works

The full write-up, with every parameter, its limits and the references, is in
**[docs/ALGORITHMS.md](docs/ALGORITHMS.md)**. In short:

### Steiner tree optimisation (`src/sim/SteinerSolver.cpp`)

A heuristic local search, animated step by step:

1. **MST.** Start from the minimum spanning tree (Prim), grown shortest edge
   first like Kruskal's algorithm.
2. **Relax.** Steiner points take damped Gauss–Seidel **Weiszfeld** steps
   towards the Fermat–Torricelli point of their neighbours.
3. **Sprout.** Wherever two edges meet at less than 120°, a new Steiner point
   is inserted and grows outwards.
4. **Collapse.** A Steiner point that reaches a neighbour merges into it, and
   one left with fewer than three edges is removed.
5. **Topology search.** Cut a length-weighted random edge, reconnect the two
   parts by one of their three shortest links, re-optimise, and keep the
   change only if the tree is shorter.

The result is a local optimum with every Steiner point a 120° junction. It is
not a certified optimum; GeoSteiner computes exact planar trees. The panel
reports the ratio of tree length to MST length. Gilbert and Pollak conjectured
that in the plane this ratio is never below √3/2 ≈ 0.866; that conjecture is
generally regarded as still open.

### Bubble physics (`src/sim/BubbleCluster.cpp`)

A reduced model in which **every film is a piece of a sphere**:

- **Cells.** Bubble *i* has the function `fᵢ(x) = (|x − cᵢ|² − rᵢ²)/rᵢ`, and
  each point belongs to the cell with the smallest *f* (the air has f = 0).
  This is a power diagram divided by radius.
- **Films.** Outer films are `fᵢ = 0`. Walls are `fᵢ = fⱼ`, spheres with the
  Young–Laplace curvature `1/rᵢ − 1/rⱼ`.
- **Plateau springs.** Touching bubbles are pulled to
  `d² = rᵢ² + rⱼ² − rᵢrⱼ`. That is inversive distance ½, at which the films
  meet at exactly 120°: the standard double bubble, and 120° triple lines in
  clusters.
- **Volume.** Radii adapt until each cell's Monte Carlo volume matches its
  target, so squeezed bubbles bulge.
- **Cohesion.** Weak cohesion brings bubbles into contact.
- **Area.** Total film area is measured by sampling every outer film and wall.

This is not a gradient flow of the area, and in large clusters real films are
not exactly spherical. Coarsening, rupture and drainage flow are not modelled.

### Soap bubbles in 2D

The same model with every centre in a plane: bubbles are discs, films are
circular arcs, and the cluster minimises total film length for fixed areas.
The 120° distance is unchanged, so the planar double bubble comes out exactly
(Foisy et al. 1993). It is drawn as a bubble raft seen from above: film lines
and concave Plateau borders found from the distance to the nearest walls, and
each bubble's cap shaded with the same thin-film colour model.

### Rendering (`kBubbleFS` in `src/render/Shaders.cpp`)

An analytic ray tracer in a fragment shader:

- **Film crossings.** Along a ray every *f* is quadratic, so the next film is
  the first root of `f_cell − f_k`.
- **No refraction.** A soap film is under a micron thick, so a ray leaves it
  parallel to itself with a negligible sideways shift. Transmitted rays go
  straight on.
- **Reflection.** At each film the renderer adds the environment's reflection
  weighted by the **Airy thin-film reflectance**: water, n = 1.33, s and p
  polarisation, 24 wavelengths, CIE 1931 colour matching, sRGB. It passes on
  `1 − R` of the light.
- **Thickness.** A procedural model with gravity drainage and swirling noise.
- **Extras.** Plateau borders are a shading effect. The studio, park and
  sunset environments are procedural, and the output uses an ACES filmic
  tone curve.

## Credits

The algorithms and the physics come from the published work listed in
[docs/ALGORITHMS.md § References](docs/ALGORITHMS.md#references):

| Topic | References |
|---|---|
| Steiner trees | Gilbert & Pollak; Smith; Hwang, Richards & Winter |
| Relaxation and spanning trees | Weiszfeld; Kruskal; Prim |
| Plateau's laws and bubble clusters | Plateau; Taylor; Hutchings, Morgan, Ritoré & Ros; Sullivan |
| Planar bubble clusters | Foisy, Alfaro, Brock, Hodges & Zimba; Wichiramala |
| Spheres and inversive distance | Coxeter |
| Rendering soap bubbles | Glassner; Iwasaki, Matsuzawa & Nishita |
| Thin-film optics | Born & Wolf |
| Colour | Wyman, Sloan & Shirley's CIE fit; the sRGB standard |
| Tone mapping | Narkowicz's ACES fit |

This project shares no code with those works, except the GLSL noise hash.
That hash is adapted from David Hoskins' *Hash without Sine*
(<https://www.shadertoy.com/view/4djSRW>), Copyright © 2014 David Hoskins,
MIT License.

## Source layout

| Folder | Contents |
|---|---|
| `src/gl/` | OpenGL loader, WGL context, shader programs |
| `src/core/` | Vectors, matrices, orbit camera |
| `src/sim/` | Steiner solver, point layouts, bubble cluster physics |
| `src/render/` | GLSL sources and the renderer |
| `src/ui/`, `src/app/` | Win32 helpers, main window, control panel |
