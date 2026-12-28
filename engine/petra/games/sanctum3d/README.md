# Sanctum 3D — Full 3D Gothic Cathedral & Cloister Showcase

> *"Pulchritudo splendor veritatis"* — Beauty is the splendor of truth.
> Flagship full-3D architectural showcase of the **Petra Game Engine**, written 100% in pure **Stone** (`allow_ffi: false`, zero external graphics or audio libraries, zero GC).

## Overview

**Sanctum 3D** (`main.stone`) exercises Petra's pure `@sanctuary` 3D graphics pipeline (`render3d/mesh3d.stone`) to procedurally construct and render a **2,521-triangle 3D Gothic Cathedral & Courtyard** in twilight:

- **Checkered Stone Cathedral Plaza & Tiered Sanctuary Steps** (`14×14` honed limestone & moonlit abbey slate flagstones with stepped balustrades)
- **Main Stone Nave, Side Aisles, Cruciform Transept Wings & Octagonal Apse** crowned by steep pitched blue-slate roofs and golden ridge cresting
- **8 Double-Tier Gothic Flying Buttresses** (4 pairs along both nave flanks) with outer buttress piers, pointed limestone pinnacles, and sloped stone arches
- **Twin Tall West Bell Towers** with carved stringcourses, framed stained-glass lancets, 4 corner spirelets, octagonal spire drums, soaring octagonal slate spires, and radiant glowing golden 3D Latin crosses
- **Central Crossing Lantern Tower & Grand Spire** with glowing golden lantern clerestory windows and a soaring golden Latin cross crowning the skyline
- **West Facade Portal & Rose Window**: recessed Gothic pointed lancet arch portal with carved trumeau mullion + luminous 12-petal radial stained-glass Rose Window (ruby, Chartres sapphire, Byzantine gold, emerald)
- **Flanking Cloister Colonnade Arcades** with carved limestone pillars, capitals, pitched slate roofs, and **4 glowing amber courtyard torch braziers**

## 3D Pipeline Features

- Right-handed `Vec3`, `Vec4`, and `Mat4` (`perspective`, `look_at`, `translate`, `rotate_x/y/z`, `scale`, `mul_mat4`, `transform_point`)
- Exact view-space **near-plane clipping** (0, 1, or 2 output triangles with smooth attribute interpolation)
- World-space + screen-space **backface culling**
- Exact **Z-buffered barycentric triangle rasterizer** (`Frame3D` with `pixels: Vec<i64>` and `zbuf: Vec<f64>`)
- **Two-light Phong/Gouraud illumination** combining cool silver-blue directional moonlight (+ Blinn-Phong specular), dual warm golden-amber courtyard/portal torch point lights, subtle procedural limestone/slate coursing, emissive stained glass & golden finials, and atmospheric twilight depth fog

## Generated Media Assets

Running the native `-O3` release binary writes two self-contained media artifacts directly from Stone:

- [`sanctum3d_cathedral.ppm`](sanctum3d_cathedral.ppm) — `480×320` binary PPM (`P6`, `460,800` RGB bytes) dramatic 3/4 twilight architectural hero shot via `Fs.write_ppm`
- [`sanctum3d_organ.wav`](sanctum3d_organ.wav) — `3.00 s` (`66,150` samples, 16-bit PCM mono @ `22,050 Hz`) multi-stop Cathedral Pipe Organ Dorian cadence (16' Bourdon, 8' Principal, 4' Octave, 2' Superoctave) with 3 bronze Sanctus chimes and 4-tap stone-vault reverb via `Fs.write_wav`

## Native `-O3` Performance (`480×320` RGB, 2,521 3D Triangles)

- **Native Binary Size**: ~`328 KB` (`stone build --release`, `17/29` runtime checks elided by Demonstratio)
- **Hero Frame (`480×320` RGB + stars & crescent moon)**: `~33.3 ms` (`1,409` drawn / `1,112` culled / `161,097` Z-tested pixels)
- **30-Frame 360° 3D Orbit Benchmark (`480×320` RGB)**: `~1,116 ms` → **`26.9 3D FPS`**, **`67,764 tris/sec`**, **`5.80M Z-tested pixels/sec`**
- **3.00 s Cathedral Organ & Chime WAV Synthesis**: `~38.0 ms` (**79× faster than real-time**)
- **Memory Management (`STONE_MEM_STATS=1`)**: `gc_sweeps=0` (100% deterministic ownership drops, zero GC pauses)

## Verification, Testing & Build

From the Stone workspace root:

```bash
# 1. Type-check, ownership-check, and run Demonstratio static proofs
./target/release/stone check --prove engine/petra/render3d/mesh3d.stone
./target/release/stone check --prove engine/petra/games/sanctum3d/main.stone

# 2. Run unit & property tests
./target/release/stone test engine/petra/render3d/mesh3d.stone
./target/release/stone test engine/petra/games/sanctum3d/main.stone

# 3. Run exhaustive BFS finite-state model checking
./target/release/stone verify engine/petra/render3d/mesh3d.stone
./target/release/stone verify engine/petra/games/sanctum3d/main.stone

# 4. Compile natively with -O3 and execute the 3D hero render + 360° orbit benchmark
./target/release/stone build --release engine/petra/games/sanctum3d/main.stone -o /tmp/stone_sanctum3d
STONE_MEM_STATS=1 /tmp/stone_sanctum3d
rm -f /tmp/stone_sanctum3d
```
