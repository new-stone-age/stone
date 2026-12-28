# Petra Game Engine

> *"Super hanc petram aedificabo Ecclesiam meam."* — Matthew 16:18
> **Built upon the Rock.** A zero-GC, statically verified **2D + 2.5D + Full 3D** game engine written 100% in **Stone**.

## Unified 2D / 2.5D / 3D Architecture

Petra is organized into six pure modular subsystems under `engine/petra/` (`allow_ffi: false`, zero external C/GPU/audio libraries), wired through Stone's typed capability offices (`Fs`, `Stdio`, `Clock`) and statically verified by Stone's **Demonstratio** proof engine (`--prove`) and built-in BFS **finite-state model checker (`verify`)**:

| Dimension | Module | Path | Responsibilities |
|---|---|---|---|
| **Core** | **ECS & Determinism** | `core/ecs.stone` | Zero-GC Structure-of-Arrays (SoA) `World`, generational entity handles (`Entity { id, gen }`), 60 Hz `FixedClock` accumulator with spiral-of-death clamping, deterministic `ReplayLog` with rolling checksum, and BFS `verify` proof that stale handles never access recycled slots. |
| **2D Physics** | **Collision & Stability** | `physics/physics.stone` | `@sanctuary` AABB overlap & minimum-translation penetration manifolds, 1D impulse + Coulomb masonry friction, Kay–Kajiya 2D slab ray-AABB intersection, iterative gravity & block-stacking solver, and architectural `evaluate_stability` load/balance scorer (`[0.0, 100.0]`). |
| **2D Render** | **Software 2D Rasterizer** | `render/raster.stone` | `@sanctuary` bounds-safe RGB `Framebuffer`, multi-stop Vespers twilight sky gradient, crescent moon & starfield, Bresenham lines & thick struts, shaded ashlar stone blocks, Gothic pointed lancet arches with diamond lead cames, 12-petal radial stained-glass rose window, additive candlelight glow, 24-bit ANSI truecolor preview, and binary PPM (`P6`) exporter (`Fs.write_ppm`). |
| **2.5D Render** | **2.5D DDA Raycaster** | `render25d/raycast.stone` | Reusable `@sanctuary` 2.5D DDA raycasting library (`Map25D`, `Camera25D`, `RayHit`, `ColumnBounds`, `cast_ray`, `render_column_bounds`) with fisheye-free perpendicular wall projection, clamped screen/texture bounds, directional side-contrast shading, checkered floor & ceiling gradients, distance fog, and BFS `verify` pipeline safety proof. |
| **3D Render** | **Full 3D Graphics Pipeline** | `render3d/mesh3d.stone` | Pure `@sanctuary` 3D engine: `Vec3`, `Vec4`, `Mat4` (perspective FOV, `look_at`, translate/rotate/scale), `Vertex3D`/`Tri3D`/`Mesh3D` architectural builders (`add_box`, `add_pyramid`, `add_octagonal_prism`, `add_octagonal_spire`, `add_pitched_roof`, `add_sloped_beam`, `add_pointed_arch_portal`, `add_rose_window_3d`, `add_cross_3d`, `add_checkered_ground`), `Frame3D` RGB + Z-buffer, view-space **near-plane clipping**, **backface culling**, **Z-buffered barycentric triangle rasterizer**, **two-light Phong/Gouraud shading** (cool moonlight + dual warm amber torch point lights + twilight fog), and BFS `verify` proof (`petra_3d_pipeline_state_safety`). |
| **Audio** | **Procedural Synthesizer** | `audio/synth.stone` | `@sanctuary` 16-bit PCM WAV synthesizer (`22,050 Hz`), authentic inharmonic cathedral bronze bell partials, Gregorian Dorian pipe-organ/choral chord voices, 4-tap stone-vault cathedral reverb, peak normalization, and native RIFF WAV exporter (`Fs.write_wav`). |

---

## Flagship Showcases (2D, 2.5D, and Full 3D)

### 1. `Lapis` — 2D Physics Gothic Cathedral Builder (`games/lapis/main.stone`)

Spawns 24 Gothic masonry components (foundation ashlar plinth, outer flying buttresses, side-aisle piers, twin nave pillars, portal piers & tympanum, clerestory arch, twin bell towers, crossing lantern, spire drum, and golden finial) under real 2D gravity (`420.0 px/s²`) and iterative stacking impulses across 180 fixed-timestep frames (`dt = 1/60s`), verified by BFS model `lapis_cathedral_construction_order`:
- **Assets**: `games/lapis/lapis_cathedral.ppm` (`320×240` RGB) & `games/lapis/lapis_chime.wav` (`3.20 s` bronze bell consecration chime)
- **Performance (`-O3`)**: `~2,725 ticks/sec` ECS+physics (`45×` real-time), `~85 FPS` 2D software rasterization, `100.0 / 100.0` structural stability

### 2. `Pilgrim's Quest` — 2.5D DDA Raycasted Cloister Exploration (`games/pilgrims_quest/main.stone`)

Real-time **2.5D DDA raycasted** pilgrimage through a 16×16 cruciform Stone Abbey with 4 procedural architectural materials (carved ashlar limestone, Gothic lancet arch colonnades, glowing Golden Sanctuary Altar, and stained-glass mosaic windows), perspective checkered floor, warm lantern distance fog, minimap HUD, and BFS deadlock-freedom proof (`pilgrims_quest_state_machine`):
- **Assets**: `games/pilgrims_quest/pilgrims_quest_frame.ppm` (`320×200` RGB) & `games/pilgrims_quest/pilgrims_fanfare.wav` (`3.20 s` Gregorian organum fanfare)
- **Details**: See [`games/pilgrims_quest/README.md`](games/pilgrims_quest/README.md)

### 3. `Sanctum 3D` — Full 3D Gothic Cathedral & Courtyard (`games/sanctum3d/main.stone`)

Procedurally constructs and renders a **2,521-triangle Full 3D Gothic Cathedral & Cloister Courtyard** featuring a checkered stone plaza, tiered sanctuary steps, main nave & cruciform transept with pitched slate roofs, 8 double-tier flying buttresses, twin tall west bell towers & soaring central crossing spire with radiant golden 3D Latin crosses, recessed Gothic pointed lancet portal, glowing 12-petal stained-glass rose window, and flanking torch-lit cloister colonnades:
- **Assets**: `games/sanctum3d/sanctum3d_cathedral.ppm` (`480×320` RGB hero twilight shot) & `games/sanctum3d/sanctum3d_organ.wav` (`3.00 s` multi-stop Cathedral Pipe Organ & Sanctus Chime WAV)
- **Native `-O3` Performance (`480×320` RGB, `gc_sweeps=0`)**: **`26.9 3D FPS`** across a real 30-frame 360° 3D camera orbit (**`67,764 tris/sec`**, **`5.80M Z-tested pixels/sec`**), `38.0 ms` WAV synthesis (**79× faster than real-time**)
- **Details**: See [`games/sanctum3d/README.md`](games/sanctum3d/README.md)

---

## Build, Verify & Run

From the Stone workspace root:

```bash
# 1. Static type, ownership, effect, and Demonstratio proof checks
./target/release/stone check --prove engine/petra/core/ecs.stone
./target/release/stone check --prove engine/petra/physics/physics.stone
./target/release/stone check --prove engine/petra/render/raster.stone
./target/release/stone check --prove engine/petra/render25d/raycast.stone
./target/release/stone check --prove engine/petra/render3d/mesh3d.stone
./target/release/stone check --prove engine/petra/audio/synth.stone
./target/release/stone check --prove engine/petra/games/lapis/main.stone
./target/release/stone check --prove engine/petra/games/pilgrims_quest/main.stone
./target/release/stone check --prove engine/petra/games/sanctum3d/main.stone

# 2. Unit & property-based tests
./target/release/stone test engine/petra/core/ecs.stone
./target/release/stone test engine/petra/physics/physics.stone
./target/release/stone test engine/petra/render/raster.stone
./target/release/stone test engine/petra/render25d/raycast.stone
./target/release/stone test engine/petra/render3d/mesh3d.stone
./target/release/stone test engine/petra/audio/synth.stone
./target/release/stone test engine/petra/games/lapis/main.stone
./target/release/stone test engine/petra/games/pilgrims_quest/main.stone
./target/release/stone test engine/petra/games/sanctum3d/main.stone

# 3. Exhaustive BFS finite-state model checking
./target/release/stone verify engine/petra/core/ecs.stone
./target/release/stone verify engine/petra/render25d/raycast.stone
./target/release/stone verify engine/petra/render3d/mesh3d.stone
./target/release/stone verify engine/petra/games/lapis/main.stone
./target/release/stone verify engine/petra/games/pilgrims_quest/main.stone
./target/release/stone verify engine/petra/games/sanctum3d/main.stone

# 4. Compile & run Sanctum 3D natively with -O3
./target/release/stone build --release engine/petra/games/sanctum3d/main.stone -o /tmp/stone_sanctum3d
STONE_MEM_STATS=1 /tmp/stone_sanctum3d
rm -f /tmp/stone_sanctum3d
```
