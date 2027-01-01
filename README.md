# 3D Amusement Park — Computer Graphics Project

An interactive, first-person 3D amusement park written in **C++14 + OpenGL 3.3 core + GLSL**.
Everything is implemented in this repository: the Win32 window/OpenGL context, the OpenGL
function loader, the vector/matrix math library, all shaders, all geometry (procedural) and all
ride animations. There are **no third-party libraries**, no game engine, and no downloaded assets.

| | |
|---|---|
| ![The park in summer](docs/images/summer.jpg) | ![The park at night](docs/images/night.jpg) |
| ![Autumn](docs/images/autumn.jpg) | ![Winter](docs/images/winter.jpg) |
| ![View from a hot-air balloon](docs/images/balloon.jpg) | ![A parachutist above the park](docs/images/parachute.jpg) |

> Companion documents:
> * [`docs/IMPLEMENTATION_NOTES.md`](docs/IMPLEMENTATION_NOTES.md): report-ready theory, formulas and code locations for every feature
> * [`docs/REQUIREMENTS.md`](docs/REQUIREMENTS.md): requirement → feature → source file → demonstration table

---

## 1. Project overview

You start on the road outside the park. You open the entrance gate, walk in, buy tickets at the
ticket booths, start and ride the rides, visit the popcorn shop, and switch between Gouraud
and Phong shading, day and night, and a separate ray-tracing demo.

| Area | What is there |
|---|---|
| Entrance | Two pillars, arch with 3D "AMUSEMENT PARK" letters, bulbs, spotlights, **animated two-leaf gate**, check-in booths (top up credits) |
| Roller coaster | Catmull-Rom track (≈330 m) with banking, supports, chain lift, station, 3 cars with seats and lap bars, **physics-based motion** |
| Ferris wheel | 12 cabins (configurable) with doors and benches, hub, spokes, rims, bulbs, A-frame supports, boarding platform, **cabin camera** |
| Pirate ship | Lofted hull, benches, mast, sail, shields, A-frames, axle, **pendulum swing** with amplitude envelope |
| Chair swing | Tower, rising and tilting rotating top, 16 chained chairs that **swing outward** (conical pendulum) |
| Park train | Stadium track with sleepers, locomotive, 3 cars, spinning wheels, station with roof |
| Carousel | 16 galloping horses on poles, two benches, roof with bulbs, mirrors in the middle |
| Sky Drop | 35 m free-fall tower with 12 seats: two drops, **magnetic brake** |
| Bumper cars | Hall with 9 cars: **you drive one yourself**, visitors drive the others, every hit is computed |
| Tea cups | Nine cups on three turntables on one platform; spin your own cup |
| Balloons | Balloon seller near the plaza, three hot-air balloons with passengers that you can visit |
| Popcorn shop | Striped kiosk, machine with a kettle and jumping corn, filled boxes on the counter, soda machine with cups, giant popcorn box on the roof, sign with bulbs |
| Can toss | Fairground booth with teddy bears: five balls, a pyramid of ten cans, **rigid-body physics**, prizes |
| Fireworks | 45-second show behind the park every evening, five kinds of bursts that light up the park |
| Shading demo | 3 low-poly spheres (metal / plastic / matte) on a deliberately coarse floor under a spotlight, plus an orbiting point light: the best spot to compare Gouraud and Phong |
| Environment | Paths, central plaza with fountain, benches, bins, ≈40 street lights, trees with branches and leaves, birches, conifers with needles, bushes, flower beds, fence, signs, direction post, queue barriers, road, parking lot with cars, procedural sky with clouds, sun, stars |

## 2. Features (required items)

* **Lighting**: Phong illumination model (ambient + diffuse + specular), a directional sun/moon, up to 16 point lights and 4 spotlights per frame, distance attenuation, materials
* **Transformations**: hand-written translation/rotation/scaling matrices, model/view/projection, hierarchical transforms on every ride
* **Gouraud shading**: lighting computed in the vertex shader (key `1`)
* **Phong shading**: lighting computed in the fragment shader (key `2`)
* **Motion/animation**: a state machine (STOPPED → STARTING → RUNNING → STOPPING) and different physically motivated motion per ride
* **User interaction**: proximity-based prompts; tickets, gate, ride start/stop, boarding, cabin selection
* **Ray tracing (optional)**: real-time Whitted-style ray tracer in a fragment shader (key `R`)
* **Visitors**: smoothly shaped people of different build and age, with faces, hands and clothes, who walk the paths, step aside for each other and for you, sit on benches and ride the rides
* **Conversations**: walk up to any visitor and press `E`. They stop, turn to you, move their lips while they speak, use their hands and point to the rides. The answers depend on the person and on what happens in the park (prices, running rides, day or night). Interrupt them whenever you like, or press `T` and type your own question
* **Popcorn**: buy a box and it is in your hand; every click takes a handful until it is empty. Visitors fetch boxes from the counter too, eat while they walk or sit, then go to the next litter bin and drop the empty box in. You can do the same: click next to a bin. **Soda** (`X` at the counter): a cup with a straw, every click is a sip; about a third of the visitors choose it too
* **Your own body on the rides**: look down and you see your arms, hands and legs; the hands hold the bar, the harness, the pole of the horse or the steering wheel, and turn with it
* **Four seasons** (`K`): blossoms and drifting petals in spring, green summer, red and golden leaves that fall in autumn, bare trees and snow in winter. Snow settles only where the sky is open, not below roofs. The visitors dress for it, and talk about it
* **See the park with other people's eyes** (`L`): visitors, passengers of the rides or parachutists, through their eyes or from behind
* **Hot-air balloon** (`O`): stand in the basket high above the park, with two other guests and a roaring burner; `LEFT` / `RIGHT` changes the balloon, and `J` jumps out of it with a parachute
* **Parachute jump** (`J`): two seconds of free fall high above the park, then the canopy opens and you steer it down yourself. Other parachutists circle above the park and land on the meadow in the west
* **Can toss**: aim with the mouse, hold the button to set the power, let go to throw. Every can and ball collides, tumbles and rolls by itself; throw all cans off the table to win a teddy bear, which you then carry with you, and credits
* **Fireworks**: start by themselves after sunset, or with `G` at night; thousands of glowing sparks moved in the vertex shader, and the bang arrives later than the light
* **Rides you control**: drive a bumper car with `W A S D`, spin your tea cup with `A` / `D`
* **Ride pass**: every ride you try gives a stamp; all nine stamps win 500 credits
* **Balloon**: buy one and it follows you on its string and moves with the wind; `B` lets it fly away
* **Map**: `TAB` shows the park from above with your position and your stamps; choose a place with the arrow keys and `ENTER`, or press its number
* **Photos**: `P` saves the picture without the display into the folder `photos`
* **Benches**: sit down next to the visitors and look around
* **Procedural surface detail**: wood grain, planks, paving, stone blocks, bark, grass, foliage, asphalt and more, computed in the shader with bump mapping (no image textures)
* **Glow (bloom)**: lamps, bulbs and lit signs have a soft halo at night (multi-pass post-processing, `BLOOM` in `config.ini`)
* **Ambient occlusion**: corners and contact areas are darker (screen-space, `AMBIENT_OCCLUSION`)
* **Grown plants**: trees grow their branches with the space colonization method and carry thousands of leaves, conifers carry needles; every plant has three levels of detail, sunlight shines through the leaves
* **Water, wind and sky light**: rippling water and glass that reflect the sky (Phong mode), a fountain with thousands of drops, swaying trees and waving flags (`WIND`), all animated in the shaders
* **Real grass**: blades that bend in the wind grow around the player on every lawn (`GRASS_BLADES`, 0 = off)
* **Light show**: at night thousands of coloured lamps on the Ferris wheel, coaster, chair swing and Sky Drop play moving figures
* **Sunset and moonrise**: `N` lets the sun sink with long shadows and a red sky, the lamps come on and the moon rises
* **Sound**: fountain, wind, birds, crickets, footsteps and ride noises, all synthesised in code (no audio files), with left/right and distance
* Also: shadow mapping with PCF, day/night cycle, fog, tone mapping, a free-fly camera, ride cameras, a debug/demo panel, frustum culling, static batching, and a hot-reloadable config file

## 3. Controls

| Key | Action |
|---|---|
| `W A S D` | Move |
| Mouse | Look around |
| `SHIFT` | Run (or fly faster) |
| `E` | Interact (open gate, buy ticket, board ride, buy popcorn, **sit down on a bench** and get up again, **talk to a visitor** ...) |
| `1`-`4` or `Up`/`Down` + `E` | Choose an answer during a conversation; this also interrupts the visitor |
| `T` | Type any question during a conversation (`Enter` asks it, `Esc` goes back) |
| `Q`, `Esc` or walking away | End a conversation at any time |
| `F` | Start / stop the ride (at its entrance, or while riding) |
| `Q` | Leave the ride |
| Hold and release the left mouse button (or `SPACE`) | Throw a ball at the can toss (`E` starts a game, `Q` leaves) |
| `W A S D` in a bumper car | Drive, brake / reverse and steer |
| `A` / `D` in a tea cup | Spin the cup |
| `B` | Let your balloon fly away |
| Left mouse button | Eat your popcorn or drink your soda; next to a litter bin: throw the empty box or cup away |
| `X` | Buy a soda at the popcorn shop (`E` buys popcorn, `F` talks to the seller) |
| `V` | Put the teddy bear you have won into your bag, or take it out again |
| `TAB` | Map of the park; `UP` / `DOWN` + `ENTER` or `1`-`9` go to a place while it is open |
| `P` | Take a photo (saved as `photos/photo_001.bmp` ...) |
| `G` | Fireworks (at night) |
| `LEFT` / `RIGHT` | Select a Ferris-wheel cabin (at the platform), or switch cabin while riding |
| `1` / `2` | **Gouraud** / **Phong** shading |
| `K` | Next season: spring, summer, autumn, winter |
| `L` | See with the eyes of the visitor in front of you (or the nearest one). Then: `LEFT` / `RIGHT` = next person, `UP` / `DOWN` = visitors, riders, parachutists, balloons, `L` = from behind, `Q` = back to yourself |
| `O` | View from a hot-air balloon: `LEFT` / `RIGHT` = next balloon, `L` = from outside, `J` = jump out, `Q` = back |
| `J` | Parachute jump. `A` / `D` = turn, `W` = faster, `S` = brake, `L` = view from outside, `Q` = land at once |
| `N` | Sunset / sunrise: switch between day and night (`D` is already used to move right) |
| `M` | Sound on / off |
| `C` | Toggle walking ↔ free-fly camera (`SPACE` up, `CTRL` down) |
| Mouse wheel | Change field of view (perspective projection) |
| `R` | Ray-tracing demo on/off (inside it: mouse = orbit, wheel = zoom, `B` = bounces, `T` = shadows) |
| `F1` | Debug / demo panel (FPS, camera, projection, lights, draw calls, ride state, selection) |
| `H` | Show / hide the controls panel |
| `F5` | Reload `config.ini` + shaders and rebuild the park |
| `F11` | Fullscreen |
| `ESC` | Pause menu (then `ESC`/click = resume, `X` = quit) |

## 4. How to build

Requirements: Windows 10/11, a GPU with **OpenGL 3.3**, and one of these compilers.

Get the source first (the compiled program is not in the repository, so build it once before running):
```bat
git clone https://github.com/ishrat02/3D-amusement-park-opengl.git
cd 3D-amusement-park-opengl
```

**Option A: Visual Studio (recommended)**
```bat
build_msvc.bat
```
The script finds Visual Studio 2019/2022 automatically through `vswhere`, so a normal command
prompt is enough. The output is `build\AmusementPark.exe`.

**Option B: Visual Studio IDE / CMake**
Open the folder in Visual Studio ("File → Open → Folder") and it picks up `CMakeLists.txt`
directly. From a CMake command line:
```bat
cmake -S . -B build
cmake --build build --config Release
```

**Option C: MinGW g++**
```bat
build_mingw.bat
```

## 5. How to run

```bat
run.bat
```
You can also start `build\AmusementPark.exe` directly. The program finds `shaders\` and `config.ini`
next to the executable, in its parent folders, or in the working directory. A console window
shows log messages (OpenGL version, shader errors, config loading).

## 6. Project architecture

```
src/
  main.cpp                    entry point
  app/Application.*           main loop, camera modes, ride boarding, render passes, HUD data
  app/GameContext.h           player state: credits, tickets, messages
  core/Platform.h, Platform_Win32.cpp   window, OpenGL 3.3 context, keyboard/mouse, timer
  core/Config.*               ALL tunable parameters + config.ini loader
  core/FileUtil.*             file reading, asset path search
  math/MathLib.h              vec2/3/4, mat3/4, translate/rotate/scale, lookAt, perspective,
                              ortho, inverse, normal matrix, easing, frustum, random
  gfx/GL.*                    hand-written OpenGL function loader
  gfx/Shader.*                GLSL program loading (+ #include), uniforms
  gfx/Mesh.*                  Vertex layout, MeshBuilder (procedural primitives), GPU Mesh
  gfx/Material.h              Phong material parameters (ka, kd, ks, shininess, emissive)
  gfx/Lighting.*              light types, day/night cycle, per-frame light selection
  gfx/ShadowMap.*             depth texture + light-space matrix
  gfx/PostProcess.*           ambient occlusion + glow: off-screen framebuffers, blur passes, final image
  gfx/Renderer.*              shadow pass, sky pass, scene pass (Gouraud OR Phong program)
  gfx/Font5x7.*               pixel font (HUD and 3D letters)
  audio/SoundSynth.*          all sounds, computed from oscillators, noise and filters
  audio/AudioOutput.*         sound card output on its own thread (Win32 waveOut)
  scene/Camera.h              view & projection matrices
  scene/Collision.*           player collision + walkable platforms
  scene/Interaction.*         proximity interaction system
  scene/StaticBatch.*         static geometry merged per 20 m cell + frustum culling
  scene/PlantShapes.*         grows the models of trees, conifers and bushes
  scene/Vegetation.*          all plants of the park, levels of detail, shadows
  scene/Grass.*               blades of grass around the player
  scene/Props.*               reusable models: flower beds, benches, lamps, booths, fences, signs ...
  anim/RideController.*       STOPPED/STARTING/RUNNING/STOPPING state machine
  anim/PathCurve.*            Catmull-Rom spline, arc-length table, track frames + banking
  rides/Ride.h                ride base class
  rides/RollerCoaster.*  FerrisWheel.*  PirateShip.*  ChairSwing.*  TrainRide.*
  rides/Carousel.*  DropTower.*  BumperCars.*  TeaCups.*
  rides/RideShapes.*          turned shapes, smooth solids and round fences for the rides
  park/Park.*, ParkLayout.cpp the park: layout, interactions, lights
  park/Door.*                 animated hinged gate leaves
  park/CanToss.*              game booth: rules, rigid-body physics of balls and cans
  park/Teddy.*                the teddy bears: prizes of the can toss
  park/Fireworks.*            show in the night sky
  park/Popcorn.*              popped kernels, boxes, corn jumping in the machine
  park/Soda.*                 paper cup with lid and straw
  park/Parachutes.*           flying, landing and canopies of the parachutists and of the player
  park/Balloons.*             balloon stand, the player's balloon, hot-air balloons
  people/Person.*             figure: skeleton, walk cycle, standing and sitting poses
  people/PersonShape.cpp      body, clothes, face and hair as smooth solids
  people/Sculpt.h             distance functions -> triangle mesh (surface nets)
  people/Crowd.*              visitors: way points, steering, riders, level of detail
  people/PlayerHands.*        the player's own arms with popcorn, soda or teddy bear
  people/Conversation.*       talking to visitors: topics, answers, lip movement
  ui/TextRenderer.*  HUD.*    2D overlay
  raytracing/RayTracer.*      ray-tracing demo (camera + shader driver)
shaders/
  season.glsl                 colours of the leaves, snow, open sky above a point
  lighting.glsl               THE Phong illumination model (shared by both shading modes)
  gouraud.vert / gouraud.frag Gouraud shading
  phong.vert / phong.frag     Phong shading
  surface.glsl                procedural surface patterns + bump mapping
  common_frag.glsl            shadow lookup (PCF), fog, tone mapping, glow mask
  shadow.vert / shadow.frag   depth pass
  sky.vert / sky.frag         procedural sky
  motion.glsl                 vertex animation: wind in trees and flags, fountain drops
  sky_common.glsl             sky colour and clouds (background and reflections)
  fullscreen.vert, ssao / ssao_blur / bloom_down / bloom_up / post_composite.frag   post-processing
  ui.vert / ui.frag           HUD
  raytrace.vert / raytrace.frag  ray tracer
docs/ IMPLEMENTATION_NOTES.md, REQUIREMENTS.md, images/
config.ini                    runtime parameters (F5 to reload)
```

**Frame structure** (`Application::render`):
1. Collect lights → choose the 16 most relevant point lights and 4 spotlights for the camera.
2. **Shadow pass**: the scene depth from the sun → `ShadowMap`.
3. **Scene pass**: the scene with the Gouraud *or* Phong program.
4. **Sky pass**: a procedural sky where no object covers it, then the transparent parts (falling water, fireworks).
5. **Post-processing**: ambient occlusion from the depth buffer, glow from the self-illuminated pixels (skipped with `AMBIENT_OCCLUSION = 0` and `BLOOM = 0`).
6. **HUD pass**: orthographic 2D text and panels.

## 7. Lighting implementation

* **What**: the Phong reflection model with ambient, diffuse and specular terms, several light types and per-object materials.
* **Why**: it gives objects their 3D appearance (shape from shading, highlights, light colour, night lighting).
* **How**: `shaders/lighting.glsl::computeLighting()` sums the contributions of the directional light, the point lights and the spotlights. The CPU side (`gfx/Lighting.cpp`, `park/Park.cpp::collectLights`, `gfx/Renderer.cpp::uploadLighting`) gathers all lights, selects the most important ones and uploads them as uniform arrays.
* **Formulas**:
  ```
  I_ambient  = k_a I_a
  I_diffuse  = k_d I_l max(N·L, 0)
  I_specular = k_s I_l max(R·V, 0)^n        R = reflect(-L, N) = 2(N·L)N - L
  I          = I_ambient + Σ_lights att · (I_diffuse + I_specular)
  att        = 1 / (1 + k_l d + k_q d²) · window(d/radius)
  spot cone  = smoothstep(cos θ_outer, cos θ_inner, dot(-L, spotDir))
  ```
  Ambient and diffuse are multiplied by the surface colour; specular uses the light colour (white highlights).
* **Where**: `shaders/lighting.glsl`, `src/gfx/Lighting.*`, `src/gfx/Material.h`, `src/gfx/Renderer.cpp`.

## 8. Transformation implementation

* **What**: the model (M), view (V) and projection (P) matrices; `clip = P · V · M · vertex`.
* **How**: every matrix is built by hand in `src/math/MathLib.h` (`translate`, `rotateX/Y/Z`, `rotate`, `scale`, `lookAt`, `perspective`, `ortho`, `inverse`, `normalMatrix`). The vertex shaders compute `gl_Position = uProjection * uView * uModel * position`.
* **Hierarchical transforms** (parent × child):
  * Ferris wheel: `T(hub) · Rz(θ) · T(R cos a_i, R sin a_i, 0) · Rz(−θ) · Rz(sway)` (`FerrisWheel::cabinMatrix`)
  * Pirate ship: `T(pivot) · Rz(θ(t))` → hull with its arms (`PirateShip::shipMatrix`)
  * Chair swing: `T(lift) · R_tilt · Ry(φ)` → `Ry(−a_i) · T(R,0,0)` → `Rz(θ_swing)` (`ChairSwing::chairMatrix`)
  * Carousel: `Ry(φ)` → `Ry(−a_i) · T(r, y_i, 0)` → horse → rider (`Carousel::horseMatrix`)
  * Tea cups: three rotations inside each other, `Ry(α₁) · T(R₁) · Ry(α₂) · T(R₂) · Ry(α₃)` (`TeaCups::cupMatrix`)
  * Coaster and train: the track frame at arc length s (`PathCurve::transform`) → car → seat → camera
  * Doors: `T(hinge) · Ry(angle)`
  * People: root → hips → torso → shoulder → elbow, and hip → knee → ankle (`skeleton::boneMatrices`); passengers: `M_seat(t) · M_local`
  * Props: `T(position) · Ry(yaw) · local part transforms` (`scene/Props.cpp`)
* **Normals** use the normal matrix `(M⁻¹)ᵀ` so they stay correct under non-uniform scaling.

## 9. Gouraud shading
Lighting runs **per vertex** in `shaders/gouraud.vert` (it calls `computeLighting`). The rasteriser
interpolates the resulting colour linearly across each triangle, and `gouraud.frag` only applies
the shadow factor, fog and tone mapping. Press **`1`**.

## 10. Phong shading
`shaders/phong.vert` passes the world position and normal. The rasteriser interpolates them, and
`shaders/phong.frag` normalises the normal and calls `computeLighting` **per pixel**. Press **`2`**.

**Where to see the difference:**
* At the **shading demo** (left of the main avenue, just inside the entrance): low-poly spheres and a floor made of only 4 quads under a spotlight. With Gouraud the spot pool and the sharp highlights disappear or turn into star/diamond shapes. With Phong they are round and smooth.
* The red **hub of the Ferris wheel**, the **fountain**, and street-light pools at night (`N`).

## 11. Animation system
`anim/RideController` implements the state machine and a smooth power envelope
(`easeInOutSine`). Each ride uses its own motion law:

| Ride | Motion |
|---|---|
| Ferris wheel | ω = ω_max · power(t), θ += ω dt; cabins counter-rotate to stay upright; pendulum sway from pivot acceleration |
| Pirate ship | θ(t) = A(t) · sin(φ), dφ/dt = √(g/L) (pendulum frequency), A(t) = A_max · power(t) |
| Chair swing | ω = ω_max · power(t); equilibrium tan θ = ω²(R + L sin θ)/g; damped spring lag; top rises and tilts |
| Roller coaster | arc-length physics dv/dt = −g·T_y − μ − k v², plus a station drive, a chain lift and a brake law v ≤ √(2 a d) |
| Train | constant acceleration to cruise speed; braking starts at d = v²/(2a) and brakes with a = v²/(2d), so it stops exactly at the station |
| Carousel | ω = ω_max · power(t); each horse moves up and down with y = A sin(4φ + 2πi/3), so it stands still together with the platform |
| Sky Drop | free fall a = −g + c v², then a magnetic brake a = min(k·v, a_max) − g, which approaches the speed g/k |
| Bumper cars | rigid bodies on a plane: motor, sideways tyre friction, collision impulses that also turn the cars |
| Tea cups | platform and turntables turn against each other; the cup follows ω̇ = torque/I − c ω |
| People | hip, knee and ankle angles are splines through gait curves, opposite legs and arms in antiphase; dφ/dt = 2π v / stride, so feet hardly slide; mesh bent by skinning |
| Doors | progress p ∈ [0,1], angle = lerp(closed, open, smoothstep(p)) |

## 12. Interaction system
`scene/Interaction.*`: each interactive object registers a position, a radius, a prompt function
and actions for `E`, `F` and the arrow keys. Every frame the closest object in range is chosen with
`score = distance − 1.5 · dot(viewDir, dirToObject)`, which prefers what you are looking at. Its prompt
appears at the bottom of the screen. All interactables are defined in `park/Park.cpp::registerInteractions`.

## 13. Camera system
`scene/Camera.h` holds the position, forward and up vectors and computes `V = lookAt(...)` and
`P = perspective(...)`. `Application` provides four camera modes:
* **WALK**: yaw/pitch from the mouse, WASD on the ground plane, collision with a circle-vs-box/circle test, smooth steps onto platforms
* **FLY** (`C`): free movement without collision, as an alternate view
* **RIDE**: every frame the camera takes the world matrix of a seat (`Ride::seatMatrix`), using its position, forward and up. The camera therefore inherits the cabin/car orientation (roll in banked coaster turns, pirate-ship swing). The mouse adds a relative head rotation.
* **SIT** (`E` at a bench): the camera glides from the standing to the sitting eye position (smoothstep; the turn takes the shorter way round) and the mouse turns the head within ±125°. `E` or a movement key gets up in front of the bench. One place per bench is always free.

## 14. Perspective projection
`perspective(fovY, aspect, near, far)` in `MathLib.h` builds the standard OpenGL matrix
(`f = 1/tan(fovY/2)`, `w_clip = −z_eye`). The FOV can be changed with the mouse wheel. FOV, near
and far are set in `config.ini` and shown in the F1 panel.

## 15. Shadow implementation
Shadow mapping in two passes: (1) render depth from the sun with an orthographic light camera (once for the whole park, once finely around the viewer)
(`ShadowMap::computeLightSpace`, `shaders/shadow.*`, 4096² depth texture); (2) for every pixel,
transform its world position into light space and compare depths using hardware compare
(`sampler2DShadow`) with 3×3 PCF (`common_frag.glsl::shadowFactor`). Acne is reduced with a
normal offset, a depth bias and `glPolygonOffset`.

## 16. Ray tracing (optional, implemented)
Press `R`. `shaders/raytrace.frag` traces one primary ray per pixel (`P(t) = O + tD`). It does
ray–sphere and ray–plane intersection, Phong shading, **shadow rays**, and **iterative
reflections** up to `B` bounces. The scene has a mirror sphere, plastic/metal spheres, a checker
plane and a rotating "mini Ferris wheel" of 8 spheres. The park itself stays rasterised.

## 17. Important equations
See section 7 (lighting), section 11 (animation) and the formula sheet in `docs/IMPLEMENTATION_NOTES.md`.

## 18. Parameter configuration
All parameters live in **`src/core/Config.h`** (defaults) and **`config.ini`** (overrides). Edit
`config.ini` while the program runs and press **F5**: values such as `FERRIS_WHEEL_SPEED`,
`PIRATE_MAX_AMPLITUDE`, `SWING_MAX_RPM`, `COASTER_LIFT_SPEED`, `SUN_INTENSITY`, `SHININESS_SCALE`,
`SPECULAR_SCALE`, `SURFACE_DETAIL`, `SURFACE_BUMP`, `BLOOM`, `AMBIENT_OCCLUSION`, `WIND`, `GRASS_BLADES`, `SOUND_VOLUME`, `CAMERA_BOB`, `CAMERA_SPEED`, `FOV`, `VISITORS`, `RIDER_FILL`, `CAROUSEL_RPM`, `TOWER_HEIGHT`, `BUMPER_SPEED`, `BUMPER_RUN_TIME`, `TEA_CUPS_RPM`, `FERRIS_WHEEL_RADIUS` and `FERRIS_WHEEL_CABINS` take effect
immediately (the park is rebuilt; your position is kept).

## Assets
No external assets are used. All geometry is generated procedurally in code, the font is a
hand-made 5×7 pixel font, and the sky, clouds and stars are procedural. See `assets/README.md`.

## License
MIT, see [`LICENSE`](LICENSE).
