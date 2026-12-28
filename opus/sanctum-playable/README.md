# Sanctum Playable — Gothic Cathedral Pilgrimage (Stone Native `-O3` & WASM32)

> *"Super hanc petram aedificabo Ecclesiam meam."* — Matthew 16:18

**Sanctum Playable** is a real, interactive **2.5D & 3D Gothic Cathedral Pilgrimage Game** written in **Stone**, running both:
1. **In any web browser at 60 FPS** via [`web/index.html`](web/index.html) powered by a real **6,330-byte** Stone-compiled `wasm32` game engine ([`web/sanctum_engine.wasm`](web/sanctum_engine.wasm) built from [`wasm_engine.stone`](wasm_engine.stone)) — works over HTTP **and** directly via `file://` with an automatic byte-exact inlined WASM fallback.
2. **Natively at 186+ FPS (`480×300` RGB)** in the terminal via [`main.stone`](main.stone) with **24-bit TrueColor ANSI half-block (`▀`)** rendering (`80×40` pixels) in both **2.5D Cloister** and **3D Sanctuary Vista** modes, plus `480×300` PPM capture ([`sanctum_victory.ppm`](sanctum_victory.ppm)).

---

## Architecture & Floorplan

Both the `wasm32` browser core and the native `-O3` binary share the exact same **16×16 Gothic Abbey & Cloister floorplan** packed as 48-bit octal row words (3 bits/cell):

| Tile ID | Architectural Element | Properties |
|---:|---|---|
| `0` | Open Cloister Stone Floor | Walkable checkered masonry + royal crimson/gold Grand Nave runner |
| `1` | Carved Limestone Masonry | Procedural ashlar brick, recessed mortar seams, cornice trim |
| `2` | Gothic Lancet Arch Colonnade | Pointed stone arch tracery, carved capitals, recessed cloister bays |
| `3` | Golden Sanctuary Altar | Eastern apse (`x=13..14, y=7..8`) with gilded reredos, crimson frontal & 3D hovering Cross |
| `4` | Chartres Stained-Glass Window | Self-luminous sapphire, ruby, amber-gold & emerald rose/lancet panes |
| `5` | Collectible Relic Pedestal | 4 Sacred Relics floating & rotating in 3D: `(5.5, 1.5)`, `(12.5, 3.5)`, `(9.5, 12.5)`, `(3.5, 12.5)` |

---

## Playing in the Browser (Stone WASM32 Engine)

Open `opus/sanctum-playable/web/index.html` directly in any modern browser (`file://` works out of the box) or serve via HTTP:

```bash
python3 -m http.server 8080 --directory opus/sanctum-playable/web
# Open http://localhost:8080/
```

### Browser Controls
- **W / S / Up / Down**: Walk forward / backward (collision via Stone WASM `step_move_x` / `step_move_y`)
- **A / D**: Strafe left / right
- **Q / E / Left / Right** or **Drag / Double-Click Canvas (Pointer Lock)**: Look around
- **M**: Toggle **2.5D Cloister Mode** (Stone WASM DDA raycaster) ↔ **3D Sanctuary Vista Mode** (Stone WASM 3D perspective vault & ribs)
- **Space**: Stoke Sanctuary Lantern (+22% oil, warm golden pulse & Gregorian fifth chord)
- **R**: Restart Pilgrimage
- **On-screen Touch/Click Buttons**: Full mobile & mouse playability
- **WebAudio Liturgical Synthesizer**: Procedural Gregorian Dorian fifth chime on relic pickup and full triumphal organum fanfare + cathedral bell upon reaching the Golden Sanctuary Altar with all 4 relics!

---

## Playing Natively (`-O3` Terminal & High-Res PPM)

### Build & Run Automated `--demo` Walkthrough + FPS Benchmark
```bash
./target/release/stone build --release opus/sanctum-playable/main.stone -o /tmp/sanctum_playable
/tmp/sanctum_playable --demo
```

### Play Interactively in Your Terminal (24-bit TrueColor `▀` Graphics)
```bash
/tmp/sanctum_playable
```
Commands: `w/s/a/d` move, `q/e` turn, `m` toggle 2.5D/3D Vista, `l` stoke lantern, `p` save 480×300 PPM, `demo` run walkthrough, `r` restart, `x` quit.

---

## Exported Stone WASM32 Engine API (`wasm_engine.stone`)

Compiled with:
```bash
./target/release/stone build --emit wasm opus/sanctum-playable/wasm_engine.stone \
  -o opus/sanctum-playable/web/sanctum_engine.wasm
```

| Exported Stone Function | Signature | Role |
|---|---|---|
| `get_map_width` / `get_map_height` | `() -> i64` | Abbey grid dimensions (`16 × 16`) |
| `get_tile` | `(gx: i64, gy: i64) -> i64` | Octal-packed 16×16 floorplan tile lookup (`0..5`) |
| `is_solid_tile` / `is_walkable` | `(tile) / (px, py, r) -> i64` | Solid masonry check & 4-corner clearance test |
| `step_move_x` / `step_move_y` | `(px, py, delta, r) -> f64` | Axis-separated wall-sliding collision physics |
| `cast_ray_dist` | `(px, py, rdx, rdy) -> f64` | Exact fisheye-free 2.5D DDA perpendicular distance |
| `cast_ray_hit` | `(px, py, rdx, rdy) -> i64` | Bit-packed material, wall side, 10-bit `tex_u`, cell `(gx, gy)`, DDA steps |
| `sin_f64` / `cos_f64` | `(angle: f64) -> f64` | Pure `@sanctuary` 13th-order trig (zero host imports) |
| `project_3d_depth` / `project_3d_x` / `project_3d_y` | `(wx, wy, wz, cam..., focal, half) -> f64` | 3D perspective projector for floating relics, Golden Cross & cathedral vaults |
| `get_relic_x` / `get_relic_y` | `(idx: i64) -> f64` | Coordinates of the 4 Sacred Relic pedestals |
| `check_relic_pickup` / `count_relics` | `(px, py, mask) / (mask) -> i64` | 4-bit relic collection & popcount (`0..4`) |
| `step_lantern_oil` | `(oil, drain, boost) -> i64` | Demonstratio-proven `[0, 100]` lantern oil update |
| `is_at_sanctuary` / `compute_pilgrimage_score` | `(...) -> i64` | Sanctuary arrival condition & proof-elided score computation |

---

## Verification Results

| Gate | Command | Result |
|---|---|---|
| WASM Proofs | `stone check --prove opus/sanctum-playable/wasm_engine.stone` | **OK** — 28 static proofs, 18 elidable checks, 0 disproven |
| WASM Tests | `stone test opus/sanctum-playable/wasm_engine.stone` | **5 passed, 0 failed** |
| WASM Build | `stone build --emit wasm opus/sanctum-playable/wasm_engine.stone -o opus/sanctum-playable/web/sanctum_engine.wasm` | **6,330 bytes** (`\0asm` v1, 1/1 checks elided) |
| Node.js WASM Test | `WebAssembly.instantiate` calling all 23 Stone exports | **ALL EXPORTS VERIFIED** (exact DDA, collision, 3D projection, relics & score) |
| Native Proofs | `stone check --prove opus/sanctum-playable/main.stone` | **OK** — 116 static proofs, 70 elidable checks, 0 disproven |
| Native Tests | `stone test opus/sanctum-playable/main.stone` | **6 passed, 0 failed** (including 64-trial `Tape` property test) |
| BFS Model Check | `stone verify opus/sanctum-playable/main.stone` | **1 verified, 0 violated** (`sanctum_playable_progression_safety`, 78 states) |
| Native `-O3` Bench | `/tmp/sanctum_playable --demo` (60 frames @ `480×300` RGB) | **186.5 FPS** (`321 ms`), `SanctuaryReached`, 4/4 relics, `sanctum_victory.ppm` (432,015 B) |
