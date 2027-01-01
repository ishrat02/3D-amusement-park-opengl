# Implementation Notes (report material)

These notes describe every graphics concept in the project in a form that can be copied into
a project report. Each section follows the same structure: **Feature → Theory → Formula →
Implementation → Source files → Important variables / functions → How to demonstrate →
Expected visual effect**.

Coordinate system: right-handed, **Y up**, the camera looks along −Z, units are metres.
The park entrance is in the south (+Z) and the roller coaster is in the east (+X).

---

## 1. Lighting (Phong illumination model)

**Theory.** The light reflected from a surface is approximated as the sum of three terms:
* *ambient*: constant indirect light that lights every surface equally
* *diffuse* (Lambert): light scattered equally in all directions, proportional to the cosine of the angle between the surface normal N and the light direction L
* *specular*: a mirror-like highlight that is strongest when the reflected light direction R points at the viewer V; the exponent n (shininess) controls how small and sharp it is

**Formula.**
```
I_ambient  = k_a · I_a · C
I_diffuse  = k_d · I_l · max(N·L, 0) · C
I_specular = k_s · I_l · max(R·V, 0)^n           R = reflect(−L, N) = 2(N·L)N − L
I = I_ambient + Σ_lights  att_i · (I_diffuse,i + I_specular,i)
```
C = surface colour (albedo), I_a = ambient light, I_l = light colour × intensity.

Light types:
| Type | L | Attenuation |
|---|---|---|
| Directional (sun/moon) | constant `uSunDirection` | none, × shadow factor |
| Point (lamps, bulbs, ride lights) | normalize(P_light − P) | att = 1/(1 + k_l d + k_q d²) · (1 − (d/r)⁴)², k_l = 4.5/r, k_q = 75/r² |
| Spot (sign lights, demo spot) | as point | × smoothstep(cos θ_outer, cos θ_inner, −L·D_spot) |

**Implementation.** `computeLighting()` in `shaders/lighting.glsl` loops over the directional light,
up to 16 point lights and 4 spotlights, and returns `{ambient, sun, local}` separately so the
sun term can be multiplied by the shadow factor. Colours are converted from sRGB to linear
(`pow(c, 2.2)`) before lighting and tone-mapped and gamma-corrected afterwards (ACES curve,
`pow(c, 1/2.2)`).

The park has about 70 lights (≈40 street lights plus ride and building lights).
Uniform arrays are limited, so `selectPointLights()` (`src/gfx/Lighting.cpp`) sorts all active
lights by distance to the camera and keeps the 16 closest. Lights near the cut-off fade out
smoothly so nothing pops.

**Lamps beyond the 16.** `Renderer::createLampMap` computes once, for a 0.4 m grid seen from above, how much light all
street lamps together throw on the ground. `lighting.glsl` adds this diffuse light near the ground where the list of
16 fades out (`uLampFade`), so the paths around far lamps stay lit.

**Source files.** `shaders/lighting.glsl`, `shaders/phong.frag`, `shaders/gouraud.vert`,
`src/gfx/Lighting.h/.cpp`, `src/gfx/Renderer.cpp` (`uploadLighting`), `src/park/Park.cpp`
(`collectLights`), `src/core/Config.h` (`sunIntensity`, `ambientIntensity`, `streetLightIntensity` ...).

**Important variables / functions.** `uSunDirection`, `uSunColor`, `uAmbientLight`,
`uPointLights[]`, `uSpotLights[]`, `phongDiffuseSpecular()`, `distanceAttenuation()`,
`computeLighting()`, `DayNightCycle::apply()`, `selectPointLights()`.

**How to demonstrate.** Walk to the shading demo: the point light orbits the spheres and the
highlights move. Press `N` at dusk to see lamps, bulbs and ride lights take over. Change
`SUN_INTENSITY`, `SPECULAR_SCALE` or `SHININESS_SCALE` in `config.ini` and press F5.

**Expected effect.** Sunlit sides are bright, opposite sides are lit only by ambient light,
shiny objects show white highlights, and at night the street lights leave warm pools on the ground.

---

## 2. Materials

**Theory.** Different surfaces reflect light differently. In the Phong model a material is the
set (C, k_a, k_d, k_s, n). Metals have a high k_s and n (small, bright highlights); wood, grass
and concrete have a low k_s and n (matte); glass has a very high k_s and n.

**Implementation.** `src/gfx/Material.h` defines `Material` and factory functions
`metal()`, `painted()`, `plastic()`, `wood()`, `concrete()`, `grass()`, `foliage()`, `fabric()`,
`glass()`, `water()` and `emissive()`. The material is stored **per vertex** (attribute 2 = colour +
emissive strength, attribute 3 = k_a, k_d, k_s, n, attribute 4 = surface pattern), so one draw call can contain many materials
(this is what makes static batching possible).

| Material | k_a | k_d | k_s | n |
|---|---|---|---|---|
| metal | 0.30 | 0.55 | 0.95 | 96 |
| painted | 0.35 | 0.85 | 0.40 | 40 |
| plastic | 0.35 | 0.80 | 0.60 | 56 |
| wood | 0.35 | 0.85 | 0.08 | 10 |
| concrete | 0.40 | 0.85 | 0.05 | 6 |
| grass | 0.42 | 0.90 | 0.03 | 4 |
| glass | 0.20 | 0.30 | 1.40 | 180 |

**How to demonstrate.** At the shading demo the three spheres are labelled METAL, PLASTIC and
MATTE. Compare the highlight sizes. Change `METAL_SHININESS` and press F5.

### 2.1 Procedural surface detail

**Theory.** Instead of image textures, the pattern of a surface is a function of its coordinates.
The basis is *value noise*: random values at integer lattice points, blended with
`u = f²(3 − 2f)`. Stretching the coordinates gives wood fibres (long along the grain, thin across
it); rounding them gives tiles and boards, each with its own random shade. *Bump mapping* tilts the
normal against the gradient of a small height field h, so light reacts to details that are not in
the geometry:
```
N' = normalize( |det| N − sign(det) · ( ∂h/∂x (∂P/∂y × N) + ∂h/∂y (N × ∂P/∂x) ) ),   det = ∂P/∂x · (∂P/∂y × N)
```

**Implementation.** `Material::surface` selects the pattern. `MeshBuilder` stores pattern
coordinates in metres and the type per vertex (attribute 4), so patterns move with the rides; for
wood, bark, metal and fabric the x coordinate follows the longest side of the part.
`shaders/surface.glsl::surfaceDetail()` returns a colour factor, a height and a factor for k_s, and
`bumpNormal()` computes N' from screen-space derivatives. Each noise layer fades to its average
when a pixel becomes larger than its features (anti-aliasing, like mip-maps).

**Phong and Gouraud.** Phong shading uses colour, bumps and gloss. Gouraud shading only shows the
colour pattern: its light is computed at the vertices, so a normal per pixel has no effect. This is
one more visible difference between the two methods. The spheres and the floor of the shading demo
have no pattern, so the comparison there stays clean.

**How to demonstrate.** Stand on the paving or a wooden platform and switch `1` / `2`: the joints lose
their depth with Gouraud. Set `SURFACE_DETAIL = 0` and press F5 to see the plain materials.

---

## 3. Transformations (Model, View, Projection)

**Theory.** Vertices are transformed through a chain of 4×4 homogeneous matrices:
```
clip = P · V · M · [x y z 1]ᵀ
```
* M (model): object space → world space = translation · rotation · scale
* V (view): world space → camera space
* P (projection): camera space → clip space (perspective divide by w gives NDC)

**Matrices (column-major, `src/math/MathLib.h`):**
```
T(t) = | 1 0 0 tx |   S(s) = | sx 0  0  0 |   Ry(a) = |  cos a  0  sin a  0 |
       | 0 1 0 ty |          | 0  sy 0  0 |           |   0     1   0     0 |
       | 0 0 1 tz |          | 0  0  sz 0 |           | −sin a  0  cos a  0 |
       | 0 0 0 1  |          | 0  0  0  1 |           |   0     0   0     1 |
```
Arbitrary axis: Rodrigues' formula (`rotate()`).
Normal matrix: N = (M⁻¹)ᵀ (upper 3×3), computed as `[b×c, c×a, a×b]/det` (`normalMatrix()`).

**Hierarchical transformations.** A child's world matrix is parent × local:

| Ride | Chain |
|---|---|
| Ferris wheel | `T(hub)` → `Rz(θ)` (wheel and spokes) → `T(R cos a_i, R sin a_i, 0)` → `Rz(−θ)` (cabin stays upright) → `Rz(sway_i)` |
| Pirate ship | frame (static) → `T(pivot)` → `Rz(θ(t))` → hull, arms, mast |
| Chair swing | tower (static) → `T(base + lift)` → `R_tilt(axis(t))` → `Ry(φ)` → `Ry(−a_i)·T(R_arm,0,0)` → `Rz(θ_swing)` → chain + chair |
| Roller coaster | track frame `F(s_i)` → car → seat `T(seat)` → camera |
| Train | track frame `F(s_i)` → vehicle → `T(axle)·Rx(−s/r)` (spinning wheel set) |
| Doors / gate | `T(hinge) · Ry(angle)` |

Even static props are built with transforms (`Props::bench`: `T(pos)·Ry(yaw)·T(part)·S(size)`),
and `MeshBuilder` applies M to positions and (M⁻¹)ᵀ to normals. Round primitives get as many segments as their
size needs: an arc and its chord are r (1 − cos(π/n)) apart, `segmentsFor()` keeps this below 3 mm. It also flips the winding
when det(M) < 0 (used for the mirrored gate leaf).

**Source files.** `src/math/MathLib.h`, `src/gfx/Mesh.cpp`, `src/gfx/Renderer.cpp::draw`
(uploads `uModel` and `uNormalMatrix`), `shaders/*.vert` (`gl_Position = uProjection * uView * uModel * pos`),
all ride classes.

**How to demonstrate.** Start the Ferris wheel (`F` at its entrance): the wheel rotates, the cabins
move with it but stay upright (Rz(θ)·…·Rz(−θ)). Start the chair swing: the top rotates, rises and
tilts while each chair swings outward. Point out `FerrisWheel::cabinMatrix()` in the code.

---

## 4. Gouraud shading

**Theory.** Lighting is evaluated **once per vertex**. The rasteriser then interpolates the
resulting *colours* linearly (barycentric interpolation) across each triangle.
`lighting → vertex → interpolation`. It is cheap, but highlights or light pools that fall
inside a large triangle are missed or smeared, and low-poly spheres show faceted, star-shaped
highlights (Mach banding).

**Formula.** For a triangle with vertex colours I₀, I₁, I₂ and barycentric weights (α, β, γ):
`I(p) = α I₀ + β I₁ + γ I₂`, where each I_k = Phong(N_k, L_k, V_k).

**Implementation.** `shaders/gouraud.vert` calls `computeLighting()` with the vertex position and
normal and outputs `vAmbientLocal` and `vSunLight`. `shaders/gouraud.frag` does **no lighting**:
it only multiplies the interpolated sun colour by the shadow factor (so both modes have identical
shadows), adds emissive light and applies fog and tone mapping. The renderer chooses the
program in `Renderer::beginScenePass()` based on `shadingMode`.

**Source files.** `shaders/gouraud.vert`, `shaders/gouraud.frag`, `shaders/lighting.glsl`,
`src/gfx/Renderer.cpp`, `src/app/Application.cpp` (key `1`).

**How to demonstrate.** Go to the **shading demo** and press `1`. The spot-light pool on the coarse
4-quad floor nearly disappears (it only reaches the 9 vertices). The highlights on the low-poly
spheres turn polygonal and jump between vertices as the light orbits. Also look at the red Ferris
wheel hub, and at the street-light pools at night (they look blocky on the 2 m ground grid).

---

## 5. Phong shading

**Theory.** The *normal* and *position* are interpolated across the triangle, and the lighting
equation is evaluated **for every fragment (pixel)**.
`normal/position → fragment → lighting calculation`. Highlights are round and smooth even on
coarse meshes. It costs more (lighting per pixel instead of per vertex).

**Formula.** `N(p) = normalize(α N₀ + β N₁ + γ N₂)`, `P(p) = α P₀ + β P₁ + γ P₂`, `I(p) = Phong(N(p), L(p), V(p))`.
The re-normalisation is needed because interpolated unit vectors are shorter than 1.

**Implementation.** `shaders/phong.vert` outputs `vWorldPos`, `vNormal`, `vColor`, `vMaterial`.
`shaders/phong.frag` normalises the normal and calls the **same** `computeLighting()` function
used by Gouraud. The only difference between the two modes is *where* the lighting is computed.

**Source files.** `shaders/phong.vert`, `shaders/phong.frag`, `shaders/lighting.glsl`.

**How to demonstrate.** Press `2` at the shading demo: the spotlight's circle appears sharply on
the coarse floor and the sphere highlights become round and smooth. Toggle `1`/`2` repeatedly.
The current mode is shown in the STATUS panel.

---

## 6. Camera system and view transformation

**Theory.** The view matrix is the inverse of the camera's world transform. `lookAt` builds an
orthonormal camera basis: forward f = normalize(target − eye), right s = normalize(f × up),
true up u = s × f, and translates the world by −eye.

**Formula.**
```
V = | s_x  s_y  s_z  −s·eye |
    | u_x  u_y  u_z  −u·eye |
    | −f_x −f_y −f_z  f·eye |
    | 0    0    0     1     |
forward(yaw, pitch) = (cos yaw cos pitch, sin pitch, sin yaw cos pitch)
```

**Implementation.**
* Walking: `Application::updateWalkOrFly()`; the mouse changes yaw/pitch (pitch clamped to ±89°), WASD moves on the ground plane, `CollisionWorld::resolve()` pushes the player out of obstacles, and `groundHeight()` lifts the eye onto platforms smoothly.
* Free fly (`C`): the same, but moving along the full 3D view direction without collision.
* Ride camera: `Application::updateRideCamera()` (section 8).
* Eyes of other people (`L`): `Application::updateFollow()`. The camera is a child of the head bone:
  `M_eye = M_seat_or_walker · M_hips · M_chest · M_neck · T(eye)` (`PosedBones::head`, `Crowd::walkerEyes`, `Crowd::riderEyes`).
  A person glances around quickly, so the view direction follows with an exponential filter, `v += (v_head − v)(1 − e^(−5·dt))`.
  From behind, the camera goes back along the view ray until a collider is in the way.
* Hot-air balloon (`O`): `Balloons::basket()` moves each balloon on a circle around the park, `Balloons::basketView()` is a place at the edge of the basket.

**Source files.** `src/scene/Camera.h`, `src/app/Application.cpp`, `src/math/MathLib.h::lookAt`,
`src/scene/Collision.*`.

**How to demonstrate.** Walk around (WASD + mouse). Press `C` to fly above the park, then `C` again
to land. Open F1 to show the camera position and yaw/pitch updating live.

---

## 7. Perspective projection

**Theory.** Perspective projection makes distant objects smaller. The matrix maps the view
frustum (defined by FOV, aspect ratio, near and far planes) to the clip-space cube. It copies
−z_eye into w, and the perspective divide x/w, y/w produces the foreshortening.

**Formula.** f = 1 / tan(fovY/2)
```
P = | f/aspect  0       0                    0                |
    | 0         f       0                    0                |
    | 0         0  (far+near)/(near−far)  2·far·near/(near−far) |
    | 0         0      −1                    0                |
```

**Implementation.** `perspective()` in `MathLib.h`, used by `Camera::projectionMatrix()`. The FOV
changes with the mouse wheel (`Application::handleGlobalKeys`). `FOV`, `NEAR_PLANE` and
`FAR_PLANE` are in `config.ini`. The shadow map and the HUD use `ortho()` (orthographic
projection), which is a useful contrast to show.

**How to demonstrate.** Scroll the mouse wheel to zoom from a 25° telephoto to a 110° wide angle,
and show the values in the F1 panel. Set `NEAR_PLANE = 5` in config.ini and press F5 to show
near-plane clipping.

---

## 8. Ferris-wheel cabin perspective (unique feature)

**Theory.** Attaching a camera to a moving object means using that object's world matrix as the
camera's world matrix. The view matrix is then the inverse of the cabin's hierarchical
transform, so the camera inherits both the position and the orientation of the cabin.

**Formula.**
```
Seat   = T(hub) · Rz(θ) · T(R cos a_i, R sin a_i, 0) · Rz(−θ) · Rz(sway_i) · T(eye offset) · Ry(180°)
eye    = Seat · (0,0,0,1)
dir    = Seat · (sin yaw cos pitch, sin pitch, −cos yaw cos pitch, 0)     (mouse = head rotation)
up     = Seat · (0,1,0,0)
V      = lookAt(eye, eye + dir, up)
```

**Implementation.** `FerrisWheel::seatMatrix()` returns the passenger's eye frame (back bench,
looking out of the open front window). `Application::updateRideCamera()` evaluates it **every
frame, after the ride has been updated**, so the camera moves exactly with the cabin, including
the small pendulum sway. The same mechanism serves all rides (`Ride::seatMatrix`).

* Cabin selection: at the Ferris wheel platform, `LEFT`/`RIGHT` (`Interactable::onCycle` → `FerrisWheel::selectCabin`). The selected cabin glows (pulsing emissive `uHighlight`).
* `E` enters the selected cabin (it costs 1 ticket) and starts the wheel. `F` starts or stops the wheel, `Q` leaves, and `LEFT`/`RIGHT` while riding jumps to another cabin's viewpoint.

**How to demonstrate.** Buy a Ferris wheel ticket → walk to the platform → choose cabin #5 with the
arrow keys (watch it glow) → `E` → the camera is inside the cabin, the wheel accelerates, and you
can see the whole park, the rides, the trees and the sky from up to ~35 m. Press `N` for night,
then `Q` to get out.

---

## 9. Animation system

### 9.1 Ride state machine
`src/anim/RideController.*`: `STOPPED → STARTING → RUNNING → STOPPING → STOPPED`.
The **power envelope** p(t) ∈ [0,1] provides smooth start/stop:
```
STARTING: p = p0 + (1 − p0) · easeInOutSine(t / T_start)
STOPPING: p = p0 · (1 − easeInOutSine(t / T_stop))
easeInOutSine(x) = 0.5 − 0.5 cos(π x)      (zero slope at both ends, so no jerk)
```
p0 is the power at the moment of the transition, so a stop during start-up is continuous.
RUNNING ends automatically after `RIDE_RUN_TIME` seconds (0 = never).

### 9.2 Ferris wheel
ω(t) = ω_max · p(t), θ += ω·dt. Cabin sway is modelled as a damped pendulum driven by the
horizontal acceleration of the cabin pivot:
`a_x = α R (−sin φ) − ω² R cos φ`, `target = −atan(a_x / g)`, `sway'' = −k(sway − target) − c·sway'`.
**Demo:** the cabins tilt slightly while the wheel accelerates or brakes.

### 9.3 Pirate ship
```
θ(t) = A(t) · sin φ(t)          dφ/dt = ω0 = √(g / L)        A(t) = A_max · p(t)
```
ω0 is the natural frequency of a pendulum of length L (8 m → period 2π√(L/g) ≈ 5.7 s). The
amplitude grows while STARTING (the motor "pumps" energy into the swing), stays at A_max, and
decays while STOPPING. **Demo:** start it and watch small swings grow to 70°; the HUD shows the
amplitude and current angle.

**Ground clearance:** the ends of the hull are farther from the axle than its middle, so the axle
height is computed from the ship mesh: `h_axle = max √(x² + y²) + pool height + 0.3 m`. The keel is
curved to follow the swing arc, which keeps this radius small. The ship therefore clears the ground
for every `PIRATE_ARM_LENGTH` and `PIRATE_MAX_AMPLITUDE`.

### 9.4 Chair swing (conical pendulum)
```
ω = ω_max · p(t),   φ += ω dt
tan θ_eq = ω² (R_arm + L sin θ_eq) / g        (solved by fixed-point iteration)
θ'' = −(g/L)(θ − θ_eq) − c θ'                  (chains lag behind)
lift = h_max · smoothstep(p),   tilt = tilt_max · p   (axis slowly rotating)
```
**Demo:** chairs hang vertically at rest, swing out to ≈45° at full speed, and come back while
stopping. The HUD shows rpm and the swing-out angle.

### 9.5 Roller coaster
* **Track:** 22 control points → closed uniform Catmull-Rom spline
  `P(t) = ½[2P1 + (−P0+P2)t + (2P0−5P1+4P2−P3)t² + (−P0+3P1−3P2+P3)t³]`
  → densely sampled → **re-sampled by arc length** (0.25 m), so position = f(s) in metres.
* **Orientation:** forward T = dP/ds, right = normalize(T × Y), up = right × T, rotated about T by
  the banking angle `bank = atan(κ v_d² / g)` (κ = horizontal curvature, smoothed). The car's
  model matrix is `[right, up, −T, P]`.
* **Motion (per sub-step):**
  ```
  station  : v = min(v + a_launch dt, 3 m/s)                      (STARTING)
  lift     : v → v_lift (chain)                                    (STARTING)
  free run : dv/dt = −g·T_y − μ − k_drag v²,  v ≥ 1 m/s             (RUNNING)
  brakes   : v ≤ √(2 · a_brake · d_remaining)  → stops exactly at the station   (STOPPING)
  s += v dt
  ```
  The speed therefore varies naturally: slow on the lift (4 m/s), ≈70 km/h at the bottom of the
  first drop, slower over the camel-back hill, faster again in the low turn, then braking.
* **Demo:** buy a ticket → station platform → `E` boards the front seat. The HUD shows the speed
  (km/h) and the phase (DISPATCH, CHAIN LIFT, FREE RUN, BRAKE RUN). The car rolls with the banked
  turns, so the camera does too.

### 9.6 Train
Stadium-shaped track (straights + semicircles) → `PathCurve`. Acceleration `a` up to cruise speed,
cruising for `TRAIN_LAPS` laps, then braking starts when the remaining distance d equals the
braking distance `v²/(2a_b)` and uses `a = v²/(2d)`, so the train stops exactly at the platform.
Wheels spin by `angle = s / r_wheel` (rolling without slipping).

### 9.7 Doors and gate
`Door`: progress p moves 0→1 at constant speed and the angle is `lerp(closed, open, smoothstep(p))`.
The gate has two leaves (one mirrored). Their collider is solid while p < 0.6.

### 9.7a Carousel, Sky Drop, bumper cars, tea cups
**Carousel.** `M_horse = T(base) · Ry(φ − a_i) · T(r, y₀ + A sin β_i, 0) · Rx(0.05 cos β_i)` with `β_i = 4φ + 2πi/3`.
The movement up and down depends on the angle φ and not on the time, as with a real crank: when the platform
stops, the horses stop too. The horses are smooth solids made of distance functions (section 9.8) in two
levels of detail; poles and ornaments are turned shapes (`RideShapes.cpp`, `lathe`).

**Sky Drop.** The carriage is a point mass on a vertical line, integrated with steps of at most 5 ms:
```
lift    speed controller, slows down in time to stop at the top:  v ≤ √(2 a d)
fall    a = −g + c v²
brake   a = min(k |v|, a_max) − g        k = 4.5 1/s, starts about 12 m above the station (35 m tower)
weight  G = 1 + a / g                    0 = weightless
```
The height at which the brake starts follows from the energy, `g (h_top − h_b) = (a_max − g)(h_b − 4.5 m)`, so a
higher tower (`TOWER_HEIGHT`) gets a longer brake. Eddy currents in the copper fins create a force that grows with the speed. The brake therefore cannot stop the
carriage completely: it approaches `v = g / k` (about 2 m/s), and the cable lowers it the rest of the way.

**Bumper cars.** Every car has a position, a velocity, a heading and a spin; its outline is made of two circles.
The motor pulls the speed along the heading towards the wanted speed, the tyres remove the sideways speed
(`v_side *= e^(−3.6 dt)`). A contact with normal n at the lever arm r gives the impulse
```
j = −(1 + e) v_n / (1/m₁ + 1/m₂ + (r₁×n)²/I₁ + (r₂×n)²/I₂)
v += j n / m        ω += j (r×n) / I
```
so a hit beside the centre turns the car. The head of the driver is a mass on a damped spring. Visitors steer
towards other cars or a free place and reverse when they are stuck.

**Tea cups.** `M_cup = T(base) · Ry(α₁) · T(R₁) · Ry(α₂ + i·120°) · T(R₂) · Ry(α₃)`. The turntables turn against the
platform. The cup is driven by hand: `ω̇₃ = torque/I − c ω₃`, so it reaches a steady speed and slows down by itself.

**Demo:** Sky Drop with the ride panel open (G goes to about 0 in the fall and to about 3.5 in the brake); bumper
cars, one hit in the middle and one at the corner; tea cup, spin with and against the turntable.

**Source files.** `src/anim/*`, `src/rides/*`, `src/park/Door.*`.

### 9.8 Visitors
**Shape** (`src/people/Sculpt.h`, `PersonShape.cpp`): a figure is not put together from primitives. It is
described by a *signed distance function* d(p) (negative inside, positive outside). Ellipsoids and
limbs are melted together with a smooth minimum:
```
h = max(k - |a - b|, 0) / k          smoothUnion(a, b) = min(a, b) - h² k / 4
```
The clothes are the same body made 5 to 12 mm thicker, with folds added and cut off at the hem. Everybody has a second
shape for sitting, because a shirt that lies on the lap, shorts that slide up above the knees and a skirt that hangs down from them
cannot be bent out of the standing clothes (the lap of the shirt is stored turned back by the blended rotation of its bones, `unbendLap()`). `sculpt()`
turns d into triangles with the *surface nets* method: one vertex per grid cell that the surface crosses,
one quad per grid edge with a change of sign; the normal is the gradient of d. The grid is finer at the
eyes, the mouth and the fingers. The 17 figures (13 adults, 4 children) are computed on all processor cores when the
program starts (`core/Parallel.h`).

**Proportions** are those of real people: the eyes lie in the middle of the head, the head is about 1/7 of the height
(children: 1/5 to 1/6). The upper lid covers the top of the iris; an iris that is visible all around looks frightened.
`PersonStyle::feature(k)` gives every person their own jaw, chin, nose, lips, brows and hair line.

**Joint hierarchy** (`src/people/Person.cpp::boneMatrices`): 24 bones (4 for the fingers and thumbs, 6 of them for eyes, eyelids, eyebrows, lower jaw and corners of the mouth), every bone hangs on its parent, e.g.
`M_forearm = M_root · M_pelvis · M_chest · T(shoulder) · R(swing) · T(elbow) · R(bend)`.

**Skinning** (`shaders/motion.glsl::skin`): every vertex follows up to four bones with weights that add up to 1,
so skin and clothes bend smoothly at the joints. A bone is a *dual quaternion* (rotation q, translation part
`½ t q`); blending these instead of matrices keeps strongly bent joints (sitting, raised arms) from collapsing.

**Walk cycle:** the angles of hip, knee and ankle are periodic splines through ten values each, taken from typical
curves of human gait: the heel touches first, the knee gives way a little, the foot rolls over the toes. The other
leg uses φ + π, the arms swing against the legs, hips and shoulders turn against each other.
```
dφ/dt = 2π v / stride        hip height: the lowest point of both shoes touches the ground
```
The phase follows the distance walked, so the feet hardly slide. People who stand shift their weight from one leg to
the other and breathe (`idlePose`).

**Steering** (`src/people/Crowd.cpp`): velocity = (towards the next way point) + (separation from close
people and from the player, slightly to one side, so that people pass each other).
**Passengers** use `M = M_seat(t) · M_local` and inherit the whole motion of their ride.
**Eyes, brows and ears** (`PersonShape.cpp`): the grid of the head is too coarse for eyelids, so it leaves a hole around each eye.
`eyelids()` fills it with rings that start on the eyeball and run over the moist edge and the line of the lashes onto the skin, with
the fold of the upper lid. The upper rings share the bone of the lid, so edge and lashes move down with every blink. Eyebrows are
84 short hairs each; ears are solids of their own, placed where the head really ends (`sideOfHead()`).

**Attention** (`Crowd::bringToLife`): eyes jump from point to point and rest there, lids blink every 3 to 5 seconds.
Somebody within about 5 m looks at the player: first the eyes, then the head follows more slowly; some raise a hand
and wave. All angles are smoothed exponentially, `x += (goal - x)(1 - e^(-k dt))`.

**Speaking** (`src/people/Conversation.cpp`): the text appears letter by letter, and every letter has an opening of the
mouth (a = 1.0, o = 0.85, e = 0.65 ... m, b, p = 0), smoothed over time. It turns the bone of the lower jaw. The points of
the skin follow it below the line between the lips, less towards the corners. A strip between the lips is closed at rest;
its lower edge follows the jaw, so it opens and shows teeth and tongue. The dialogue is a graph of topics: each has a
question, an answer computed from the person and the state of the park, and topics that may follow. Topics already
discussed are not offered again. A **typed question** (`Conversation::ask`) is split into words and compared with key words
and phrases in a fixed order: the ride it is about ("it" = the ride mentioned before), then what is asked (place, price,
speed, state ...), then small talk. This is pattern matching, no language model: a question outside this
vocabulary gets an honest "I don't know much about that". To show the way, the arm is lifted by 90° and turned by the bearing of the ride,
`atan2` of its position relative to the body. Visitors who walk together take turns in talking as well (`Crowd::chat`).

**Hair** is a stack of 6 to 11 thin shells above the scalp. The fragment shader keeps only those points of a shell that
belong to a strand (`hairGap` in `surface.glsl`), and the shine follows Kajiya and Kay: a strand T reflects like a
thin cylinder, `spec = (1 - (T·H)²)^(n/2)`. Strands exist only in the closest level of detail and use a shader variant
of their own (`CUTOUT`), because `discard` slows down everything that is drawn with a shader.
**Skin** gets a warm, soft border between light and shadow (`skinGlow` in `phong.frag`), **clothes** creases and a
pattern: stripes, checks, denim or knitwear.

**Tied hair**: the strands of combed back hair run to the hair tie (`tiePoint`). The ponytail is a bundle of up to 22 tapered
tubes along one Bezier curve, each with its own length and brightness; the bun is five tubes wound up in a spiral
(`ponytail`, `bun`, `lock` in `PersonShape.cpp`). The normals are a mix of the tube and the whole bundle, so that the light
treats the hair as one body and not as single ropes.

**Level of detail:** four meshes per figure (about 58 000, 13 000, 3 400 and 1 500 triangles) for distances up to 4.5, 13,
35 and 120 m; shadows use the last two. One draw call per person; the bones are computed once per frame.
**Demo:** walk up to a visitor: they look at you, blink and may wave; press `E` and ask for a ride and the way to it; walk towards somebody and they step aside;
start the coaster and some passengers raise their arms. `VISITORS`, `RIDER_FILL` in `config.ini`.

### 9.9 Popcorn and hands that reach for something
**Kernel** (`src/park/Popcorn.cpp`). A popped kernel is a surface `r(d)` over all directions d: the outline of five to
eight spheres (centre c_i, radius r_i) grown together,
```
r(d) = ( Σ_i t_i¹⁰ )^(1/10),   t_i = d·c_i + √( (d·c_i)² − |c_i|² + r_i² )      (ray from the centre leaves sphere i)
```
The colour depends on r: golden in the folds, white on the petals, brown at the rest of the shell.

**Inverse kinematics** (`reachFor` in `Person.cpp`). Given: where a point of the hand should be and where the palm should
look. Wanted: the angles of shoulder, elbow and forearm. The function minimises
`40 |hand(q) − target|² + 0.02 (1 − palm·wanted) + 0.0006 |q − q₀|²` by changing one angle at a time with shrinking steps.
It is used for the hands at the pole of a carousel horse and for eating (box, mouth). The solutions are
calculated once; the movement in between blends the joint angles. The fingers have a bone of their own and close around things.

**Visitors.** At the counter each person of a group reaches out, takes a box and walks on. A bite is a sequence rest → box → mouth
→ rest, followed by chewing. With an empty box a person walks to
the closest litter bin within 9 m, stretches the arm over it and lets go; companions wait. People on a bench throw it into the bin beside them.

**Player** (`PlayerHands`). The arms are the triangles of a figure that follow the arm bones, drawn with
`M = V⁻¹ · T(eye → hips)`, so they stay in front of the camera.

**On a ride** (`PlayerHands::drawRiding`) the player gets a seated figure in the same pose as the other riders
(`Crowd::poseFor`), without its head, because the camera is there; the head is only drawn into the shadow maps. For the
bumper cars nine poses for different steering-wheel angles are prepared and the nearest one is shown.

**Soda** (`src/park/Soda.cpp`). The cup is a profile turned around its axis, the straw a bent pipe. Only the left hand is
needed: inverse kinematics finds the position in which the end of the straw touches the lips. A cup is round, so it may turn in the
hand and the straw always points to the person (`PosedBones::cup`).

**Demo:** buy popcorn with `E` or soda with `X`, click a few times, then watch the visitors at the counter and on the benches.

---

### 9.10 Parachutes
**Theory.** A canopy is a wing. It glides forward while it sinks, about 2.7 m for every metre of height. Pulling one steering
line brakes that side and turns the wing; pulling both slows it down. In a turn the person swings outwards.
```
free fall:  dv/dt = g − k·v²                    (until the canopy opens after two seconds)
canopy:     v → 6.5 m/s forward, 2.4 m/s down   (exponential approach; brakes: 3.3 and 1.6)
            dψ/dt = −0.62·turn                  M = T(hips) · R_y(ψ) · R_z(bank) · R_x(pitch)
```
**Implementation.** `src/park/Parachutes.*`. The hands reach for the steering lines with inverse kinematics (`chutePose`), and the
lines are drawn from the hands to the rear edge of the wing. Guests circle until their height is just enough for the glide to the
meadow. `Park::keepClear` leads everybody around the tall rides.

**Demo:** `J`, look down, steer with `A` / `D`, brake with `S` just above the ground.

---

## 10. Interaction system

**Theory.** Proximity detection: an object is interactable when the horizontal distance between
the player and the object is below its radius. When several are in range, the one the player is
facing wins.
```
d = |p_player.xz − p_object.xz|            in range if d ≤ radius
score = d − 1.5 · dot(viewDir.xz, (p_object − p_player).xz / d)       → lowest score = focus
```

**Implementation.** `src/scene/Interaction.*` (`Interactable`: name, position, radius, prompt
function, onPrimary (E), onSecondary (F), onCycle (arrows)). All objects are registered in
`Park::registerInteractions()`:

| Object | E | F | Arrows |
|---|---|---|---|
| Entrance gate | open / close (animated) | | |
| Check-in booths | top up +500 credits | | |
| 9 ride ticket booths | buy ticket ("Ticket Purchased!") | | |
| 5 ride entrances | board the ride (uses 1 ticket) | start / stop | cabin selection (Ferris) |
| Popcorn counter | buy popcorn (`X`: soda) | talk to the seller | |
| Shading demo | freeze / resume the orbiting light | | |

**Tickets.** `PlayerState` (`src/app/GameContext.h`): a balance and a ticket count per ride. The
HUD shows "Credits" and "Tickets".

**How to demonstrate.** Walk toward any booth: the prompt appears. Press `E` and the message
"Ticket Purchased!" appears while the credits drop and the tickets increase.

---

## 11. Shadows (shadow mapping)

**Theory.** A point is in shadow if something lies between it and the light. Pass 1 renders the
scene from the light's point of view, storing only depth. Pass 2 projects every visible point
into the light's view and compares its depth with the stored one.

**Formula.**
```
p_light = P_light · V_light · p_world            (orthographic sun camera)
uv, z   = p_light.xyz / w · 0.5 + 0.5
lit     = (z − bias ≤ shadowMap(uv)) ? 1 : 0
PCF     = weighted average of lit over 5×5 texels (tent filter in 9 hardware-filtered reads, sampler2DShadow)
I       = I_ambient + shadow · I_sun + I_local
```

**Two maps.** One texel of the map of the whole park is 5 cm wide, more than an ankle, so the shadows of people
began some way behind their feet. A second map with half the resolution covers only 28 × 28 m in front of the viewer
(`SHADOW_NEAR_AREA`, 1.4 cm per texel). `shadowFactor()` uses it where it can and fades to the large map at its
border. `computeNearLightSpace()` moves the box in whole texels, otherwise the shadow edges would crawl
while walking. Objects outside of the box are skipped with the same test as objects outside of the view.

**Optimisation.** Grass, paths and road are kept in a separate batch (`Park::m_flat`) that is not drawn
into the shadow map: nothing lies below them, so they cast no shadow, but they would fill all 16 million
texels. This cut the time of the shadow pass by more than half.

**Implementation.** `src/gfx/ShadowMap.*` (FBO + 4096² `GL_DEPTH_COMPONENT24` texture with
`GL_COMPARE_REF_TO_TEXTURE`), `ShadowMap::computeLightSpace()` (orthographic box covering the
park), `Renderer::beginShadowPass()` (`glPolygonOffset`), `shaders/shadow.*`,
`shaders/common_frag.glsl::shadowFactor()`. Acne is avoided by offsetting along the normal
(`SHADOW_NORMAL_OFFSET`) plus a bias that follows the slope of the surface: `depthSlope()` finds the depth change per
texel from the normal, so walls in grazing sunlight show no stripes.

**How to demonstrate.** Look at the shadows of the Ferris wheel, the coaster supports and the
trees. Start the pirate ship: its shadow swings on the ground (the shadow map is re-rendered every
frame). Change `SUN_AZIMUTH`/`SUN_ELEVATION` and press F5 to move the shadows.

---

## 12. Sky, fog, day/night

* `shaders/sky.frag`: the view ray is reconstructed with `inverse(P·V)`. It draws a horizon→zenith gradient, a sun/moon disc (`pow(dot(dir, sunDir), n)`), fbm-noise clouds and twinkling stars at night.
* Fog: `f = 1 − exp(−(d·density)²)`, mixed toward the horizon colour (`common_frag.glsl`).
* `DayNightCycle` runs a progress t from 0 (day) to 1 (night) in `DAY_NIGHT_TRANSITION` seconds: the sun sinks (t < 0.55) and turns orange, because low sunlight loses its blue part on the long way through the air; the lamps fade in (0.30–0.75); the moon rises (t > 0.55). Sun and moon have zero intensity when they are exchanged, so the shadows never jump. Going back to day plays the same movement in reverse.

**Demo:** `N`. The street lights, ride bulbs, entrance spotlights, fountain light and popcorn shop
light switch on, and the stars appear.

### 12.0 Seasons
**Theory.** The geometry stays the same; the season is a vector of four weights (spring, summer, autumn, winter) that
fades from one to the next (`SeasonCycle`, `Lighting.cpp`), and the shaders mix their colours with it.
* **Leaves** (`season.glsl`): every leaf has a random number. It decides the autumn colour and when the leaf disappears: a leaf is
  drawn while its number is larger than the part that has fallen already. Evergreens keep their needles.
* **Snow** (`surface.glsl::seasonLayer`): lies where the normal points up and where the sky is open. A depth map drawn once
  from above (`Renderer::beginSkyMap`) answers the second question like a shadow map. Noise makes the edges irregular.
* **Snowflakes, leaves and petals** (`motion.glsl::driftFlake`): 6500 small quads in a box that travels with the camera; the
  vertex shader calculates every place from the time (`mod` brings a flake back to the top), nothing is sent to the GPU.
* The sun is lower in autumn and winter, the light and the haze change, birds and crickets fall silent, and visitors put on
  woollen hats and scarves (`Crowd::dressFor`, the figures are made on background threads).

**Demo:** press `K` several times, best next to the fountain, and stand below a roof in winter.

### 12.1 Glow around lights (bloom)
**Theory.** Very bright light scatters in the eye and in a lens, so a lamp is seen with a halo. A monitor
cannot show the brightness of a lamp, but it can show the halo.

**Which pixels glow.** The scene shaders write the self-illumination of the surface into the alpha channel
(`common_frag.glsl::glowMask`). A plain brightness threshold would also make sunlit paving glow.
```
glow_0     = colour_linear · alpha · 8                      (first pass, half size)
glow_i+1   = downsample(glow_i)                             (1/4, 1/8 ... 1/64)
glow_i−1  += tent3x3(glow_i)                                (from the smallest level back to the largest)
image      = 1 − (1 − scene)(1 − (1 − exp(−k · glow_0)))    (screen blending)
```
Blurring small images is cheap: a 3×3 filter at 1/64 size covers almost 200 screen pixels. The sum of all
levels has a bright core and a long soft tail. `k` follows `BLOOM` and is four times smaller by day.

**Implementation.** `src/gfx/PostProcess.*`: a multisampled framebuffer for the scene, `glBlitFramebuffer` to resolve
it, six `GL_RGBA16F` levels; `shaders/bloom_down.frag`, `bloom_up.frag`, `post_composite.frag`. The HUD is
drawn afterwards and does not glow. With `BLOOM = 0` and `AMBIENT_OCCLUSION = 0`, or if the GPU
refuses the framebuffers, the scene is drawn directly to the window.

**Demo:** press `N`, look at the entrance sign; set `BLOOM = 0` and press F5 to compare.

### 12.2 Ambient light and ambient occlusion
**Hemisphere ambient** (`lighting.glsl`): I_a depends on the normal. Surfaces facing up receive the bright
bluish sky light, surfaces facing down the darker, warmer light from the ground:
`I_a(N) = I_a · mix(ground, sky, 0.5 + 0.5 N.y)`.

**Ambient occlusion** (`ssao.frag`): ambient light hardly reaches corners. Position P and normal N of a pixel are
reconstructed from the depth buffer; 11 samples in a disc of 0.9 m give
```
occlusion  = 4.2 · average( (1 − |v|²/r²)² · max(v·N − bias, 0) / (|v| + e) )      v = sample − P
visibility = 1 − occlusion
```
It runs at half resolution and is smoothed by a blur that stops at depth edges (`ssao_blur.frag`).
Directly lit and self-luminous pixels are darkened less, because only ambient light is blocked.

### 12.3 Water, glass, wind and fountain
* **Ripples** (`surface.glsl::waterNormal`): three noise layers drift in different directions; the slope of their sum tilts the normal.
* **Reflection** (`phong.frag`): Fresnel after Schlick, `F = F0 + (1 − F0)(1 − N·V)⁵`, mixes the lit colour with the sky colour in the mirror direction. Only the sky is reflected, not other objects. Gouraud shading has no normal per pixel, so its water stays plain, which shows the difference between the modes.
* **Wind** (`motion.glsl`): the vertex shader moves foliage with slow sway + fast flutter, and flags with a travelling wave whose amplitude grows with the distance from the pole. The shadow pass uses the same functions, so the shadows move too.
* **Fountain** (`Park::buildFountainWater`): every drop is one small strip of two triangles. The vertex shader evaluates `p = p0 + v0 t + ½ g t²` with `t = fract(time / T + phase) · T`, so thousands of drops need one draw call and no CPU work.
* **Falling water** (`surface.glsl::waterOpacity`, `Renderer::beginTransparent`): transparent sheets whose shape is the path of a thrown object, `r = r0 + v t, y = y0 - g t^2 / 2`. The noise pattern depends on the moment a drop left the rim (`time - t`), so it accelerates with the water; the sheet is closed at the rim and tears into strands. Foam and ripples mark the landing ring. **Jets and drops** (`motion.glsl::animateObject`, `Park::buildFountainWater`): each of the 16 side jets is a bundle of 420 drops with almost the same start velocity. The small differences add up, so a jet leaves the nozzle as one clear stream and lands as spray. A drop is a thin strip that always faces the camera and is as long as its way during a short exposure (long when fast, round at the top of the arc). Strips thinner than a pixel are widened and made more transparent, which avoids flicker. A small change of pressure over time makes the jets sway. Drawn last with alpha blending and without depth writing.

* **Plants** (`scene/PlantShapes.cpp`, `scene/Vegetation.cpp`):
  * *Branches* grow by space colonization (Runions et al. 2007): the crown is filled with random points; in every step each point pulls the nearest twig by one step and disappears when a twig comes close. The thickness follows the pipe model, `r_parent^2.35 = sum(r_child^2.35)`.
  * *Leaves* are folded pieces of geometry (4 triangles near, 2 further away), not images. Their lighting normal is a mix of the leaf's own direction and the outward direction of the crown, so the crown looks round and still sparkles. Leaves deep inside are darker (less daylight).
  * *Light through leaves* (`lighting.glsl::leafGlow`): a leaf lit from behind glows yellow-green, most of all when looking towards the sun. Works in both shading modes.
  * *Levels of detail*: all versions of a plant share one skeleton; the simpler ones use the first part of the shuffled list of leaves and draw them larger, so the crown covers the same area. The shadow map uses a fourth, very simple version, merged into a few meshes.
  * *Variety*: 10 models are shared by about 360 plants; size, direction and a colour factor (`uTint`) differ.

**Demo:** look along the fountain basin at a flat and at a steep angle; `WIND = 0` or `2` + F5; key `1` / `2` at the water.

---

### 12.3a Grass

`scene/Grass.cpp`, `motion.glsl::growBlade`. Three square tiles of 4 × 4 m with 15 000 blades each are built once and
drawn again and again around the camera; every blade is three triangles.

* *Where grass grows*: a map with cells of 10 cm is filled when the park is built. Every triangle of the static scenery that lies near the ground clears the cells below it. The vertex shader looks up the cell of the blade's root; on a path or below a bench the blade shrinks to nothing.
* *Distance*: the share of blades that is drawn falls with `1 / (1 + d² / 24)` and the remaining ones get wider, so the ground stays covered. The blades are stored in random order, so a thinner lawn is simply the first part of the index list. Between 14 m and 26 m the blades shrink into the flat lawn, so no edge is visible.
* *Look*: the colour follows the patches of the lawn below, dark at the root and light at the tip. Blades lit from behind glow like leaves, and they lean with the gusts that move the trees.

**Demo:** set `GRASS_BLADES = 0` in `config.ini` and press F5 to compare.

### 12.3b Light show

`Props::led`, `surface.glsl::ledColor`. The lamps on the Ferris wheel, coaster, chair swing and Sky Drop are not
animated by the CPU. Each lamp stores its place in the figure (angle and distance from the hub, metres along the track,
or height), and the fragment shader calculates its colour from this place and the time:

| Ride | Figure |
|---|---|
| Ferris wheel, chair swing | 9 seconds each: rainbow spiral, rings from the hub to the rim, star with six rays, twinkling stars |
| Coaster | comets that run along the track, `brightness = (1 − fract(t/T − s/28 m))⁵` |
| Sky Drop | the tower fills with light in 5 seconds, then the light falls with constant acceleration |

At night the spheres grow with the distance (`motion.glsl::lampGlare`), like the glare of a real lamp, so they stay
visible across the park. **Demo:** `N`, then look back from the fountain.

### 12.4 Fireworks
`park/Fireworks.*`: a burst is one static mesh; every spark is a strip of two triangles that knows only its start velocity `v0`. The vertex shader (`motion.glsl::sparkPath`) gets the centre and the age `t` of the burst (`uBurst`) and evaluates the motion with air resistance `k`:
```
s(t) = (1 - e^(-k t)) / k          p(t) = centre + v0 s(t) - (0, g' (t - s(t)) / k, 0)
```
The strip reaches from `p(t)` back to an earlier point, so fast sparks have long trails. Light is added to the image (`glBlendFunc(ONE, ONE)`), the alpha channel feeds the glow pass. While a burst is bright, its colour is added to the ambient light of the park. The sound is delayed by `distance / 343 m/s`.

**Demo:** `N`, wait a few seconds (or `G`); compare the moment of the flash with the moment of the bang.

## 12a. Can toss: rigid-body physics
`park/CanToss.*` simulates 10 cans and 5 balls with a fixed step of 1/300 s.
* **State**: position `p`, velocity `v`, orientation quaternion `q`, spin `w`. `v += g dt`, `p += v dt`, `q += 1/2 (w, 0) q dt`, then `q` is normalised.
* **Shapes**: ball = sphere; can = two spheres on its axis plus eight small ones around the flat ends, so that it can stand. The booth is a list of boxes.
* **Contact** with normal `n`, contact point `r` relative to the centre: impulse `j = -(1 + e) (v_rel . n) / (1/m1 + 1/m2 + |r1 x n|^2 / I1 + |r2 x n|^2 / I2)`. Friction acts against the sliding direction and is limited by `0.42 j` (Coulomb); it is what makes balls roll and cans spin.
* **Resting cans** are treated as solid until they are hit with more than 0.35 m/s or the can below them moves away. This keeps the pyramid perfectly still before the first throw.
* **Throwing**: the dots show `p(t) = p0 + v t + 1/2 g t^2`. At the mark of the power bar the ball flies exactly to the crosshair.

**Demo:** one throw at the lowest row, one at the top can; throw too weakly and too hard.
* **Prize** (`park/Teddy.cpp`, `people/PlayerHands.cpp`): the bear is one smooth solid made from a distance function, with a colour per place (pale muzzle, belly, ears and soles) and a short-fur pattern (`SURF_PLUSH`). The winner holds it in the right hand; inverse kinematics brings the hand to its waist. While that hand takes popcorn the bear is tucked away. `V` puts it into the bag.

## 12b. Sound
No recordings are used. `src/audio/SoundSynth.cpp` computes 44100 samples per second from oscillators, noise,
filters and envelopes:

| Sound | Construction |
|---|---|
| Wind, air on fast rides | noise through a low-pass filter; slow random gusts |
| Fountain | noise between about 450 and 1700 Hz + short falling drops of sine tones |
| Birds / crickets | sine gliding between two pitches / 4.2–4.5 kHz tone in groups of three pulses |
| Coaster | rumble ~ speed, rail joints every 2.4 m, clicking of the chain lift |
| Train | steam puffs per distance travelled, three-tone whistle at departure |
| Footsteps | soft filtered noise that swells and fades, brighter on stone than on grass; triggered by the distance walked |

`Application::updateSound()` gives every source a volume `1 / (1 + (d / d_ref)²)` and distributes it to left and
right by the angle to the view direction. `AudioOutput` plays the result from a second thread, so a slow frame
does not interrupt the sound; the scene description is copied under a lock.

**Demo:** walk around the fountain with headphones and turn; start the coaster and stand below the lift; `M` mutes.

---

## 13. Collision, platforms and performance

* Collision: the player is a circle versus axis-aligned boxes and circles (`CollisionWorld::resolve`), using the minimum push-out vector and 3 iterations. Door colliders are switched by a flag.
* Platforms (`addPlatform`) raise the ground for station floors and stairs.
* **Static batching**: all static geometry is pre-transformed and merged per 20 m × 20 m cell (`StaticBatch`), 64 cells for the whole environment. Visible cells are drawn nearest first and the sky last, so hidden pixels are rejected by the depth test before their lighting is calculated.
* **Frustum culling**: the 6 frustum planes are extracted from P·V (Gribb–Hartmann). Cells whose AABB is completely outside are skipped. F1 shows "culled cells".
* Shared meshes: one cabin mesh per colour, one chair mesh per colour, one wheel-set mesh for all train wheels, each drawn many times with different model matrices.

---

## 14. HUD and debug/demo mode

`src/ui/TextRenderer.*` rasterises the 5×7 font into a texture atlas and draws quads with an
orthographic projection. `src/ui/HUD.cpp` shows the controls, STATUS (shading, lighting, camera,
credits, tickets), the ride panel (state, speed, phase/amplitude/swing angle/laps), the
interaction prompt and flash messages. **F1** adds FPS, camera position, yaw/pitch, FOV/near/far,
shading mode, active/total point lights, spotlights, draw calls, culled cells, triangles, the
selected object and the current ride.

---

## 15. Ray tracing (optional extra)

**Theory.** Instead of projecting triangles onto the screen, a ray is shot from the eye through
every pixel and tested against the scene. At the nearest hit, shading is computed, a shadow ray
is sent toward the light, and a reflected ray continues the path (Whitted ray tracing).

**Formulas.**
```
Ray:     P(t) = O + t·D
Sphere:  |O + tD − C|² = r²  →  t² + 2bt + c = 0,  b = D·(O−C),  c = |O−C|² − r²
         t = −b ± √(b² − c)   (no hit if b² − c < 0)
Plane:   y = 0  →  t = −O_y / D_y
Primary: D = normalize(forward + x_ndc·tan(fov/2)·aspect·right + y_ndc·tan(fov/2)·up)
Shadow:  in shadow if a hit exists between P and the light
Reflect: D' = D − 2(D·N)N, colour += throughput · (1 − k_r) · local, throughput *= k_r
```

**Implementation.** `shaders/raytrace.frag` (everything per pixel on the GPU), with
`src/raytracing/RayTracer.*` providing the orbit camera and uniforms. The scene has a mirror
sphere, red plastic, gold metal, a blue sphere, a checkerboard plane, a moving light and a
rotating ring of 8 spheres (a "mini Ferris wheel").

**How to demonstrate.** Press `R`. Orbit with the mouse and zoom with the wheel. Show the
reflections of the checkerboard and the rotating spheres in the mirror sphere. `B` cycles the
bounces 0–5 (0 = no reflections). `T` toggles shadow rays. `R` returns to the park.

---

## 16. Parameter configuration

All parameters are in `src/core/Config.h` (documented defaults) and can be overridden in
`config.ini`. `F5` reloads the file, recompiles the shaders and rebuilds the park while keeping
the player position. Examples for a live demonstration:

| Parameter | Effect |
|---|---|
| `FERRIS_WHEEL_SPEED = 15` | faster wheel |
| `FERRIS_WHEEL_RADIUS = 20`, `FERRIS_WHEEL_CABINS = 16` | bigger wheel, more cabins |
| `PIRATE_MAX_AMPLITUDE = 90` | ship swings to horizontal |
| `SWING_MAX_RPM = 16` | chairs swing out further |
| `COASTER_LIFT_SPEED = 8` | faster lift hill |
| `SUN_INTENSITY = 1.0`, `AMBIENT_INTENSITY = 0.3` | darker, more contrast |
| `TOWER_HEIGHT = 50` | higher drop tower, faster fall |
| `BUMPER_SPEED = 5` | faster bumper cars, harder hits |
| `CAROUSEL_RPM = 8`, `TEA_CUPS_RPM = 9` | faster carousel / tea cups |
| `SURFACE_DETAIL = 0` | plain colours without patterns (also a little faster) |
| `GRASS_BLADES = 0` | flat lawns without blades (faster) |
| `BLOOM = 0` / `BLOOM = 3` | no glow (faster) / very strong glow around lights |
| `AMBIENT_OCCLUSION = 0` | corners as bright as open areas (faster) |
| `SOUND_VOLUME = 0` | no sound |
| `CAMERA_BOB = 0` | steady view while walking and riding |
| `DAY_NIGHT_TRANSITION = 60` | slow sunset |
| `WIND = 0` / `WIND = 2` | calm / strong wind in trees and flags |
| `SURFACE_BUMP = 2` | stronger bumps (Phong shading) |
| `SHININESS_SCALE = 0.2` / `SPECULAR_SCALE = 3` | broad / strong highlights |
| `CAMERA_SPEED = 12` | faster walking |
| `FOV = 100` | wide-angle perspective |
| `SHADOW_MAP_SIZE = 512` | visibly blocky shadows (resolution demo) |
