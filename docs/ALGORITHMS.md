# Algorithms

This document describes what the app computes and where the code is:

- [the Steiner tree optimiser](#1-steiner-trees)
- [the bubble-cluster physics](#2-soap-bubble-clusters-physics)
- [the bubble renderer](#3-soap-bubble-rendering)
- [the 2D bubble mode](#4-soap-bubbles-in-2d)

Numbers in square brackets refer to the [References](#references). The
document also says where the app simplifies physics or mathematics. The goal
is a faithful and fast picture, not a solver to quote in research.

---

## 1. Steiner trees

*Code: `src/sim/SteinerSolver.cpp`, `src/sim/PointSets.cpp`.*

### Problem

Given *n* terminals in the plane or in space, find the shortest network that
connects them. Extra junctions, called **Steiner points**, may be added. In an
optimal tree [1, 4]:

- every Steiner point has exactly three edges, and they meet at 120°;
- in *d*-space the three edges at a Steiner point lie in one plane [3];
- edges meet at a terminal at 120° or more;
- there are at most *n − 2* Steiner points.

The 120° rule is the condition for a soap film stretched between two parallel
plates joined by pins, the physical analogue of the 2D mode [12, 13]. The
problem is NP-hard. Exact solvers such as GeoSteiner [5] solve large planar
instances. This app uses a heuristic local search instead, so that the
optimisation can be watched step by step.

### Method

Nodes `0 … T−1` are the fixed terminals and the rest are movable Steiner
points. Each frame runs these steps.

1. **Minimum spanning tree.** Prim's algorithm [7] builds the MST on the
   terminals. Its edges are then sorted by length and added a few per frame,
   which animates Kruskal's algorithm [6] merging a forest. The MST is the
   starting tree and the reference length in the chart.

2. **Relaxation (Weiszfeld steps).** With the topology fixed, the best
   position of a Steiner point *s* with neighbours *p₁, p₂, p₃* is their
   Fermat–Torricelli point. Weiszfeld's fixed-point iteration [2] moves *s*
   towards it:

   ```
   s ← s + α · ( Σ pₖ / |s − pₖ|  /  Σ 1 / |s − pₖ|  −  s )
   ```

   The sweep is Gauss–Seidel (in place, one point at a time).
   - α = 0.35 for the visible animation;
   - α = 1 inside the topology search.

   A point that coincides with a neighbour snaps onto it.

3. **Sprouting (insertion).** At every terminal, and at every Steiner point
   with four or more edges, the solver finds the pair of edges with the
   smallest angle.
   - If that angle is below 119.5°, a new Steiner point is inserted close to
     the node: 6% of the shorter edge along the angle's bisector. The two
     edges are rerouted through it.
   - Relaxation then pushes it outwards. When the angle is below 120°, the
     Weiszfeld map moves a point near the vertex geometrically away from it,
     so the sprout grows by itself.
   - Insertions per frame are capped at about T/10 for the animation and
     unlimited inside the search.

4. **Collapse (cleanup).**
   - A Steiner point within 10⁻⁵ × (terminal bounding-box diagonal) of a
     neighbour is merged into that neighbour.
   - A Steiner point left with two edges is spliced out, and one with fewer
     is deleted.
   - Merging two Steiner points creates a temporary degree-4 node, which step 3
     splits again, possibly with a different pairing. This is how small
     topology changes happen.

5. **Convergence test.** The tree counts as stable after three frames with no
   insertion and a largest move below 2·10⁻⁶ × the diagonal. Every Steiner
   point is then a degree-3, 120° junction. The panel shows the smallest
   Steiner angle, which reads 120.00° at convergence.

6. **Topology search.** This escapes local minima: different topologies give
   different local optima. Each attempt does the following:
   - Remove one edge, chosen with probability proportional to its length.
   - Clean up, which leaves two components.
   - Compute the shortest link between the two components. This uses
     segment–segment closest points over all edge pairs [8], with an edge's
     end being an endpoint when the closest point is within 2% of it.
   - Pick one of the three shortest links, with probabilities 0.5 / 0.3 / 0.2.
     Where the link meets the middle of an edge, that edge is split by a new
     Steiner point.
   - Re-optimise for up to 80 rounds of six Weiszfeld sweeps plus
     sprout/collapse.
   - **Keep the result only if the total length decreased**; otherwise
     restore the previous tree.

   The panel reports how many attempts were made and how many were kept.

### Notes and limits

- **Same code in 2D and 3D.** Positions are 3-vectors; the 2D mode keeps
  z = 0, and sprouts there stay in the plane.
- **Cost.** Relaxation is O(E) per sweep. A search attempt is O(E²) for the
  reconnection, plus O(E) per re-optimisation sweep.
- **No optimality guarantee.** The result is a local optimum under the moves
  above, not a certified Steiner minimal tree. Use GeoSteiner [5] for exact
  planar solutions.
- **Steiner ratio.** The ratio of tree length to MST length is reported. For
  the plane, Gilbert and Pollak conjectured that it is never below
  √3/2 ≈ 0.866 [1]. A published proof was later found to be incomplete, so the
  conjecture is generally regarded as still open [9]. In 3D the infimum is
  lower and not known exactly [3, 4].

---

## 2. Soap-bubble clusters: physics

*Code: `src/sim/BubbleCluster.cpp`.*

### Background

A cluster of bubbles minimises total film area for the volumes it encloses.
Plateau's laws describe the result [10, 11]:

- films meet in threes at 120° along lines;
- those lines meet in fours at the tetrahedral angle, ≈ 109.47°;
- each film has constant mean curvature, set by the pressure difference
  across it (Young–Laplace).

Taylor proved that these are the only singularities of area-minimising soap
films [11]. The standard double bubble (three spherical caps meeting at 120°)
is the unique minimiser for two volumes [14].

### Geometry: every film is a sphere

The app does not evolve a surface mesh as Surface Evolver does [15]. Instead,
bubble *i* is described by a centre *cᵢ* and a radius *rᵢ*, through the
normalised sphere function

```
fᵢ(x) = ( |x − cᵢ|² − rᵢ² ) / rᵢ
```

A point belongs to the bubble with the smallest `fᵢ` when that value is
negative, and to the outside air when every `fᵢ > 0` (the air has f = 0). This
is a power diagram in which each bubble's power is divided by its radius. That
division turns every wall into a sphere:

- the **outer film** of bubble *i* is `fᵢ = 0`, its own sphere;
- the **wall between i and j** is `fᵢ = fⱼ`. This is the quadratic
  `(1/rᵢ − 1/rⱼ)|x|² + …`, a sphere through the circle where spheres *i* and
  *j* intersect. Equal radii give a plane.

In inversive geometry, `Sᵢ/rᵢ` is a unit-normalised sphere. The inner product
of two such spheres is the cosine of their intersection angle, which
Coxeter's inversive distance measures [16]:

```
cos θᵢⱼ = ( rᵢ² + rⱼ² − d² ) / ( 2 rᵢ rⱼ )      d = |cᵢ − cⱼ|
```

The app places touching bubbles at **cos θ = ½**, that is
`d² = rᵢ² + rⱼ² − rᵢ rⱼ`. Then:

- `fᵢ − fⱼ` is itself a unit-normalised sphere, so the wall's radius is
  exactly `1 / |1/rᵢ − 1/rⱼ|`. This is the Young–Laplace curvature for
  pressures proportional to `1/r`.
- The wall makes equal 120° angles with both outer films. The configuration
  is exactly the standard double bubble [14].
- Where three bubbles meet pairwise at cos θ = ½, the three walls share a line
  (fᵢ = fⱼ = fₖ). The pairwise inner products of the wall spheres are −½, so
  they also meet at 120°.

**Limit.** In a true minimiser with many bubbles, films have constant mean
curvature but are not always pieces of spheres [17]. Every film in this
model is a sphere, so large clusters are a good-looking approximation that
satisfies the 120° rule. They are not exact minimisers.

### Volume constraint

Each bubble has a target volume. During the first 2.2 s after its start delay
it ramps up from a tiny seed with a smoothstep, which reads as being blown.
The model then estimates what fraction of the ball of radius `rᵢ` the bubble's
cell actually occupies:

- **Sampling.** A stratified, jittered 12³ grid over the ball's bounding cube
  counts the points that belong to the cell. Only overlapping neighbours need
  testing, since the cell lies inside its own ball.
- **Smoothing.** The fraction is averaged over time with weight 0.3 on the new
  value.
- **Radius update.** The radius is moved towards the value that would give
  the target volume at that fraction:

  ```
  r_want = ∛( 3 V_target / (4π · fill) )      r ← r + (r_want − r) · min(1, 8 Δt)
  ```

So a bubble squeezed by its neighbours grows its outer sphere to keep its
volume, as a real one bulges.

### Dynamics

Centres move under damped Newtonian dynamics (semi-implicit Euler, sub-steps
of 1/120 s or less, mass `0.4 + r`, velocity damping `e^(−3.5 Δt)`):

| Force | Applied to | Form |
|---|---|---|
| Plateau spring | pairs that share a wall, or are closer than d_eq | `10 (d − d_eq)` along the centre line; at rest the films meet at 120° |
| Contact cohesion | other pairs | `1.5 · cohesion · e^(−max(gap,0) / (0.5(rᵢ+rⱼ)))`, weaker (×0.3) when overlapping through a third bubble |
| Gathering | bubbles with no neighbour | constant pull of `0.6 · cohesion` towards the volume-weighted centroid |
| Air drift | all | smooth per-bubble sinusoids, scaled by the *Air drift* slider |

The cluster is re-centred on its centroid each step.

**This is not a gradient flow of the area.** The spring drives each touching
pair to the 120° rest state, and cohesion favours more shared walls. Both
lower the area, and the measured area falls as the chart shows. The final
arrangement is a stable configuration of the model, not a proven minimiser.

**Not modelled:** gas diffusion between bubbles (coarsening), film drainage
dynamics (the drainage seen is a rendering model), film rupture (pops happen
only on request), gravity on the cluster, and four-fold vertex checks.

### Measuring area and walls

- **Outer films.** 128 Fibonacci-sphere points per bubble (randomly rotated
  every step). The area is the fraction of points outside every other ball,
  times `4π r²`.
- **Walls.** 64 sunflower samples on the flat disc spanning the intersection
  circle of each overlapping pair. Each sample is lifted along the axis onto
  the wall sphere and kept if no third bubble claims it. Each kept sample is
  weighted by `1/|cos|` between the wall normal and the axis (the area
  Jacobian, clamped at 0.2).
- **Shared walls.** A pair shares a wall if any sample survives. This
  adjacency switches the Plateau spring on.

The panel compares the total with the area the same volumes would have as
separate spheres.

---

## 3. Soap-bubble rendering

*Code: `kBubbleFS` in `src/render/Shaders.cpp`; uniforms are set in
`Renderer::DrawBubbles`.*

### Light transport

Each pixel is an analytic ray trace with no meshes and no marching.

- **Quadratics along the ray.** Along a ray `x = o + t·d`, each `fᵢ` is a
  quadratic in *t*, with coefficients computed once per pixel.
- **Next film.** The ray starts in the cell with the smallest *f*, which may
  be the outside air. The next film it crosses is the first root, after the
  current *t*, of `f_cell − f_k` over all other cells *k* and the air. That is
  O(N) work per film, with a numerically stable quadratic solver.
- **Up to 18 crossings** per ray. The ray stops early once less than 1% of the
  light is still transmitted.

**There is no refraction.** A soap film is about 0.1–1 µm thick, and a ray
through a thin parallel slab comes out parallel to itself, shifted sideways
by less than the film's thickness. The transmitted ray therefore continues in
a straight line, which is exact for practical purposes. Glassner and Iwasaki
et al. make the same simplification [18, 19].

At each film crossing:

```
colour     += throughput · R(λ, θ, thickness) · Environment(reflect(d, n))
throughput *= 1 − R
```

When the ray leaves the cluster, it adds `throughput · Background(d)`.

**Limit.** Reflected rays sample only the environment and are not traced
back through the cluster. So bubbles do not show reflections of each other,
and light does not bounce between films more than once.

### Thin-film interference

The film is water (n = 1.33) in air, with thickness *h*. For each
polarisation, the single-interface Fresnel amplitude *r* (s or p) follows
from the angle of incidence θᵢ and the refraction angle θₜ inside the film.
Because both faces are water/air, the second-face amplitude is −r. The
coherent (Airy) sum of all internal reflections is then [20]:

```
δ = 4π n h cos θₜ / λ
R = 2r² (1 − cos δ) / (1 + r⁴ − 2r² cos δ)
```

- **Spectrum.** R is averaged over s and p, for 24 wavelengths from 390 to
  700 nm.
- **Colour conversion.**
  - The spectrum becomes RGB through the CIE 1931 colour-matching functions,
    using Wyman, Sloan and Shirley's multi-lobe analytic fit [21], then the
    XYZ → linear sRGB matrix [22].
  - Each channel is normalised so that a flat spectrum is white, which makes
    R a reflectance colour that multiplies the environment.
  - The result is desaturated by 15%, to rein in the gamut overshoot of the
    CIE-to-sRGB step.
- **Transmission** is `1 − R`, since water absorbs nothing at these
  thicknesses.

**Why the colours look right.**
- Thick films (> 1 µm) wash out towards white.
- Films of 100–800 nm show the familiar higher-order magenta, gold and blue
  bands.
- Films under about 30 nm reflect almost nothing: the "black film" that
  appears just before a bubble pops.

### Film thickness model

This model is procedural, not simulated. Real bubbles drain under gravity and
swirl through Marangoni flow; for simulations of that flow see [23, 24].

- **Base thickness.** The *Thickness* slider × a per-bubble factor
  (0.85–1.15). Freshly blown bubbles are up to 1.9× thicker, relaxing over
  about 5 s.
- **Vertical drainage.** The thickness varies from 1.7× at the bottom to
  `1 − Drainage` at the top, with a floor of 0.03×. High drainage gives black
  film at the top.
- **Swirl.** The height used for that profile is perturbed by domain-warped
  fractal value noise in the bubble's frame [25]. The frame rotates slowly, so
  the interference bands wave and flow, scaled by *Swirl speed*. The noise
  hash is Hoskins' *Hash without Sine* [26].

### Plateau borders

Where three films meet, real foams hold a thicker liquid channel (a Plateau
border), which appears as a bright, glassy line. The renderer adds one as a
shading effect:

- **Distance to the junction.** The first-order distance from the hit point
  to the nearest triple line is `Δf / |∇Δf|`, where `Δf` is the difference
  between a third cell's *f* and the current one.
- **Profile.** A Gaussian of width `Plateau border × bubble radius`.
- **Inside the border:**
  - the film reflectance blends towards the incoherent thick-water value
    `2F/(1+F)`, where F is the Schlick–Fresnel reflectance;
  - a highlight is added from a normal tilted across the channel;
  - transmission is cut by up to 45%.

The channel's actual refraction is not traced.

### Environment, camera and image

- **Environments** are procedural:
  - **Studio:** four rectangular softboxes and a broad, soft overhead
    diffuser, so the swirling film colours show across the upper half of
    each bubble and not only in the softbox reflections. The
    backdrop seen directly is black, as in bubble photography: the lights
    appear only in reflections.
  - **Park and sunset:** a sky gradient, fBm clouds, a ground plane, a noise
    tree line, horizon haze and a sun disc with a halo.
- **Antialiasing:** 1, 2 or 4 samples per pixel (rotated-grid offsets).
- **Resolution:** the image can be traced at 35–100% of the window size and
  scaled up with bilinear filtering.
- **Output:** exposure, then Narkowicz's ACES filmic fit [27], a vignette, a
  2.2 gamma and ±½ LSB dither.

---

## 4. Soap bubbles in 2D

*Code: `BubbleCluster` with `flat = true` (`Measure2D` in
`src/sim/BubbleCluster.cpp`); `kBubble2DFS` in `src/render/Shaders.cpp`;
`Renderer::DrawBubbles2D`.*

### Physics: the same model in the plane

The 2D mode runs the model of section 2 with every centre in the plane z = 0:

| 3D | 2D |
|---|---|
| bubbles are balls | bubbles are discs |
| films are spheres | films are circular arcs |
| volume | area |
| film area | film length |

- **Cells and walls.** The formulas are the same. The wall between i and j is
  the circle `fᵢ = fⱼ`, with curvature `1/rᵢ − 1/rⱼ`. In the plane that is the
  2D Young–Laplace law: the pressure difference equals the tension times the
  curvature.
- **Same 120° distance.** The angle between two circles is the angle between
  the spheres in any plane through both centres. So the Plateau spring keeps
  `d² = rᵢ² + rⱼ² − rᵢrⱼ`, and touching bubbles meet at 120°.
- **Known optima.** In the plane the least-perimeter double bubble is three
  circular arcs meeting at 120° (Foisy et al. [28]). This model reproduces
  that shape exactly. The least-perimeter triple bubble is six circular arcs
  meeting at four points (Wichiramala [29]). The model forms the same
  topology from circular arcs, with exact 120° angles where two bubbles meet
  the outside. The angles at the interior junction are close to 120° but not
  enforced exactly.
- **Measurement.**
  - Cell areas: a 24 × 24 jittered grid over each disc's bounding square.
  - Outer arcs: 128 points on each circle.
  - Wall arcs: 48 samples on the chord between the two crossing points. Each
    sample is lifted onto the wall circle, weighted by `1/|cos|`, and kept if
    no third bubble claims it.
- **Size.** The 2D mode allows up to 32 bubbles (16 in 3D), because tracing
  a flat cluster is cheap.

The limits of section 2 still apply. Arcs of a real planar cluster are
circular, as here, but a cluster of more than three bubbles has more freedom
than this model, which ties every wall to its two bubbles' circles. So large
clusters are close to, but not exactly, stationary.

### Rendering: a bubble raft seen from above

The flat cluster is drawn as a **bubble raft**: bubbles floating on water,
seen from straight above, so the camera looks along the films' walls.

- **Distances to the films.** Each pixel finds its three smallest *f* values,
  including the water at f = 0. The first-order distance to the nearest wall
  is `(f₂ − f₁)/|∇f₂ − ∇f₁|`. This draws every film as an anti-aliased line of
  constant width.
- **Plateau borders.** At a junction the liquid fills the region where
  `√(d₁₂ · d₁₃) < k`, with d₁₂ and d₁₃ the distances to the two nearest walls
  and k set by the *Plateau border* slider. Its edges are concave, like the
  curved triangles of liquid seen at the vertices of real 2D foams.
- **Cap films.** Inside cell i the top of the bubble is modelled as a dome of
  radius rᵢ. Its normal gives the angle of incidence, and the Airy reflectance
  of section 3 gives its colour, lit by an overhead panel and two small lights.
  The thickness drains from the top of the dome to its foot and swirls with the
  same domain-warped noise as in 3D.
- **Water.** Light the cap passes on (`1 − R`) shows the dark water below.

The domes ignore the fact that walls tilt the caps of squeezed bubbles. The
render is a picture of the 2D model, not a 3D simulation of a raft.

---

## References

1. E. N. Gilbert and H. O. Pollak, "Steiner minimal trees," *SIAM Journal on
   Applied Mathematics*, vol. 16, no. 1, pp. 1–29, 1968.
   doi:[10.1137/0116001](https://doi.org/10.1137/0116001)
2. E. Weiszfeld, "Sur le point pour lequel la somme des distances de *n*
   points donnés est minimum," *Tôhoku Mathematical Journal*, vol. 43,
   pp. 355–386, 1937. English translation by F. Plastria, *Annals of
   Operations Research*, vol. 167, pp. 7–41, 2009.
   doi:[10.1007/s10479-008-0352-z](https://doi.org/10.1007/s10479-008-0352-z)
3. W. D. Smith, "How to find Steiner minimal trees in Euclidean *d*-space,"
   *Algorithmica*, vol. 7, pp. 137–177, 1992.
   doi:[10.1007/BF01758756](https://doi.org/10.1007/BF01758756)
4. F. K. Hwang, D. S. Richards and P. Winter, *The Steiner Tree Problem*,
   Annals of Discrete Mathematics, vol. 53. North-Holland, 1992.
5. D. Juhl, D. M. Warme, P. Winter and M. Zachariasen, "The GeoSteiner
   software package for computing Steiner trees in the plane: an updated
   computational study," *Mathematical Programming Computation*, vol. 10,
   pp. 487–532, 2018.
   doi:[10.1007/s12532-018-0135-8](https://doi.org/10.1007/s12532-018-0135-8)
6. J. B. Kruskal, "On the shortest spanning subtree of a graph and the
   traveling salesman problem," *Proceedings of the American Mathematical
   Society*, vol. 7, no. 1, pp. 48–50, 1956.
7. R. C. Prim, "Shortest connection networks and some generalizations," *Bell
   System Technical Journal*, vol. 36, no. 6, pp. 1389–1401, 1957.
8. C. Ericson, *Real-Time Collision Detection*, §5.1.9 (closest points of two
   segments). Morgan Kaufmann, 2004.
9. A. O. Ivanov and A. A. Tuzhilin, "The Steiner ratio Gilbert–Pollak
   conjecture is still open," *Algorithmica*, vol. 62, pp. 630–632, 2012.
   doi:[10.1007/s00453-011-9508-3](https://doi.org/10.1007/s00453-011-9508-3)
10. J. Plateau, *Statique expérimentale et théorique des liquides soumis aux
    seules forces moléculaires*, 2 vols. Gauthier-Villars, Paris, 1873.
    English translation by K. A. Brakke:
    <https://facstaff.susqu.edu/b/brakke/PlateauBook/Plateau-Eng.pdf>
11. J. E. Taylor, "The structure of singularities in soap-bubble-like and
    soap-film-like minimal surfaces," *Annals of Mathematics*, vol. 103,
    no. 3, pp. 489–539, 1976.
    doi:[10.2307/1970949](https://doi.org/10.2307/1970949)
12. R. Courant and H. Robbins, *What Is Mathematics?*, ch. VII (soap-film
    experiments for Steiner's problem). Oxford University Press, 1941.
13. C. Isenberg, *The Science of Soap Films and Soap Bubbles*. Dover, 1992.
14. M. Hutchings, F. Morgan, M. Ritoré and A. Ros, "Proof of the double
    bubble conjecture," *Annals of Mathematics*, vol. 155, no. 2,
    pp. 459–489, 2002.
    doi:[10.2307/3062123](https://doi.org/10.2307/3062123)
15. K. A. Brakke, "The Surface Evolver," *Experimental Mathematics*, vol. 1,
    no. 2, pp. 141–165, 1992.
16. H. S. M. Coxeter, "Inversive distance," *Annali di Matematica Pura ed
    Applicata*, vol. 71, pp. 73–83, 1966.
    doi:[10.1007/BF02413734](https://doi.org/10.1007/BF02413734)
17. J. M. Sullivan, "The geometry of bubbles and foams," in N. Rivier and
    J.-F. Sadoc (eds.), *Foams and Emulsions*, NATO ASI Series E, vol. 354,
    pp. 379–402. Kluwer, 1998.
18. A. Glassner, "Soap bubbles: Part 1" and "Part 2," *IEEE Computer Graphics
    and Applications*, vol. 20, no. 5, pp. 76–84, and no. 6, pp. 99–109,
    2000. doi:[10.1109/38.865884](https://doi.org/10.1109/38.865884),
    [10.1109/38.888023](https://doi.org/10.1109/38.888023)
19. K. Iwasaki, K. Matsuzawa and T. Nishita, "Real-time rendering of soap
    bubbles taking into account light interference," in *Proc. Computer
    Graphics International (CGI 2004)*, pp. 344–348. IEEE, 2004.
20. M. Born and E. Wolf, *Principles of Optics*, 7th ed., §1.5 (Fresnel
    formulae) and §7.6 (interference in a plane-parallel plate). Cambridge
    University Press, 1999.
21. C. Wyman, P.-P. Sloan and P. Shirley, "Simple analytic approximations to
    the CIE XYZ color matching functions," *Journal of Computer Graphics
    Techniques*, vol. 2, no. 2, pp. 1–11, 2013. <https://jcgt.org/published/0002/02/01/>
22. IEC 61966-2-1:1999, *Multimedia systems and equipment — Colour measurement
    and management — Part 2-1: Default RGB colour space — sRGB*.
23. W. Huang, J. Iseringhausen, T. Kneiphof, Z. Qu, C. Jiang and M. B. Hullin,
    "Chemomechanical simulation of soap film flow on spherical bubbles," *ACM
    Transactions on Graphics*, vol. 39, no. 4 (Proc. SIGGRAPH), 2020.
    doi:[10.1145/3386569.3392094](https://doi.org/10.1145/3386569.3392094)
24. S. Ishida, P. Synak, F. Narita, T. Hachisuka and C. Wojtan, "A model for
    soap film dynamics with evolving thickness," *ACM Transactions on
    Graphics*, vol. 39, no. 4, art. 31, 2020.
    doi:[10.1145/3386569.3392405](https://doi.org/10.1145/3386569.3392405)
25. I. Quilez, "Domain warping" (article).
    <https://iquilezles.org/articles/warp/>
26. D. Hoskins, "Hash without Sine," Shadertoy, 2014, MIT License.
    <https://www.shadertoy.com/view/4djSRW>
27. K. Narkowicz, "ACES filmic tone mapping curve," 2016 (blog post).
    <https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/>
28. J. Foisy, M. Alfaro, J. Brock, N. Hodges and J. Zimba, "The standard
    double soap bubble in R² uniquely minimizes perimeter," *Pacific Journal
    of Mathematics*, vol. 159, no. 1, pp. 47–59, 1993.
    <https://msp.org/pjm/1993/159-1/p03.xhtml>
29. W. Wichiramala, "Proof of the planar triple bubble conjecture," *Journal
    für die reine und angewandte Mathematik*, vol. 567, pp. 1–49, 2004.
