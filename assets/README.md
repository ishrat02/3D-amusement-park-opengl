# Assets

This project intentionally uses **no external asset files**:

* All 3D models (rides, buildings, trees, benches, lamps, cars, letters ...) are generated
  procedurally in C++ from primitives (`src/gfx/Mesh.cpp`, `src/scene/Props.cpp`, ride classes).
* The HUD / 3D-letter font is a hand-made 5x7 pixel font (`src/gfx/Font5x7.cpp`).
* Sky, clouds and stars are computed in `shaders/sky.frag`.
* There are no textures or sounds, so there is nothing to download or license.

The `textures/`, `models/` and `sounds/` folders suggested in the original brief are therefore
not needed. The program has no runtime dependency on online services.
