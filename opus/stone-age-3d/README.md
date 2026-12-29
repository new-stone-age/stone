# SOLSTICE: The New Stone Age (`opus/stone-age-3d/`)

**A 100% pure-Stone 3D Paleolithic Valley & Tribe Simulation** (`0` `.c`, `0` `.h`, `0` `.rs`, `0` external models, `0` C wrappers).

- **Native Desktop Edition (`src/main.stone`):** Direct OpenGL 3.3 Core + GLFW3 via Stone's `extern "C"` FFI, procedural 78×78 alpine valley heightfield, animated glacial river with Fresnel specular reflections, procedural sky dome with sunset scattering, twinkling starfield & northern aurora borealis, up to 6 flickering 3D hearth point lights, articulated Paleolithic tribe villagers, woolly mammoth & valley elk herds, standing monoliths & trilithon stone arches, rising ember/smoke particles, and a 1-draw-call instanced GPU HUD.
- **Browser WebAssembly Edition (`src/wasm_sim.stone` → `web/index.html`):** Compiles the pure `@sanctuary` simulation kernel directly to a tiny zero-import `wasm32` module (`web/solstice_sim.wasm`) driving an interactive WebGL2 3D viewport that works offline by double-clicking `web/index.html`.
- **Formally Verified Simulation Core (`src/world.stone`):** 27 pure `@sanctuary` functions, `Demonstratio` static contract proofs (`requires { total > 0 }`), built-in exhaustive BFS model check (`verify "solstice_tribe_safety"` — `1,560` reachable states verified, `0` violations), and unit tests.

## Screenshots (Live Native OpenGL 3.3 Core 4× MSAA)

| Ember Dusk | Solstice Day | Aurora Night |
| :---: | :---: | :---: |
| ![Ember Dusk](out/solstice3d_dusk.png) | ![Solstice Day](out/solstice3d_day.png) | ![Aurora Night](out/solstice3d_night.png) |

## Quick Build & Play

### 1. Native 60 FPS OpenGL 3.3 Desktop App (Linux)

```sh
./bootstrap/bin/stone build --release \
  --link /usr/lib64/libglfw.so.3 --link /usr/lib64/libGL.so.1 \
  opus/stone-age-3d/src/main.stone -o opus/stone-age-3d/out/solstice3d
./opus/stone-age-3d/out/solstice3d
```

### 2. Offline Browser WebAssembly + WebGL2 Edition

```sh
./bootstrap/bin/stone build --emit wasm opus/stone-age-3d/src/wasm_sim.stone -o opus/stone-age-3d/web/solstice_sim.wasm
xdg-open opus/stone-age-3d/web/index.html   # or double-click web/index.html
```

### 3. Verify Formal Proofs, Unit Tests & BFS Model

```sh
./bootstrap/bin/stone check --prove opus/stone-age-3d/src/main.stone
./bootstrap/bin/stone test opus/stone-age-3d/src/world.stone
./bootstrap/bin/stone test opus/stone-age-3d/src/wasm_sim.stone
./bootstrap/bin/stone verify opus/stone-age-3d/src/world.stone
```

## Controls

| Input | Action |
|---|---|
| `Left-Drag` | Orbit 3D camera (or look around in First-Person mode) |
| `Right-Drag` / `WASD` / `Arrows` | Pan across valley (or walk in First-Person mode) |
| `Q` / `E` or `-` / `=` | Zoom out / zoom in |
| `F` | Toggle **First-Person Village Walk** vs Orbit Camera |
| `1` | Build **Sacred Hearth** (adds live flickering 3D point light) |
| `2` | Build **Hide Shelter** (+2 autonomous tribe villagers) |
| `3` | Erect **Carved Standing Monolith** |
| `4` | Raise **Megalithic Trilithon Arch** |
| `5` | Stoke All Hearths (+warmth & fuel) |
| `6` | Summon **Woolly Mammoth** into valley |
| `T` | Cycle Solstice Time of Day (Dawn / Day / Dusk / Aurora Night) |
| `Space` | Pause / Resume simulation |
| `H` / `R` / `P` / `Esc` | Toggle HUD / Reset Camera / Save Screenshot / Quit |
