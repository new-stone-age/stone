# Pilgrim's Quest — 2.5D DDA Raycasted Cloister & Pilgrimage Game

> *"Built upon the Rock."* — A flagship game of the **Petra Game Engine**, written 100% in the **Stone** programming language.

## Overview

**Pilgrim's Quest** (`main.stone`) is a real-time **2.5D Digital Differential Analyzer (DDA) raycasted** exploration game set inside a **16x16 cruciform Stone Abbey & Cloister**. Compiled natively via Stone's `-O3` C/LLVM backend with Demonstratio static proof check-elision, it renders crisp `320x200` RGB perspective frames at **hundreds of frames per second** with zero external graphics or audio libraries.

## Architectural Materials & World

The 16x16 Stone Abbey map encodes four distinct procedurally shaded architectural materials:

| Tile ID | Architectural Material | Procedural 64x64 Shader |
|---|---|---|
| `0` | Cloister Stone Floor | Perspective-correct checkered honed limestone & dark abbey slate flagstones with mortar joints |
| `1` | Carved Limestone Masonry | Staggered running-bond ashlar blocks, recessed lime mortar seams, beveled stone edges & grain |
| `2` | Gothic Lancet Arch Colonnade | Fluted slate-limestone piers, pointed ogive lancet arch recesses, cornice & plinth moldings |
| `3` | Golden Sanctuary Altar | Burnished Byzantine gold-leaf frame, imperial crimson frontal, luminous central Latin Cross & golden aura |
| `4` | Stained-Glass Mosaic Windows | Chartres-style 8-petal rose medallion and diamond-leaded sapphire, ruby, and gold panes |

Additional atmospheric and HUD features rendered per frame:
- Exact fisheye-free perpendicular DDA distance (`delta_dist_x`, `delta_dist_y`) with N/S vs E/W side shading
- Vaulted nocturnal indigo cathedral ceiling gradient with transverse rib shading
- Warm lantern distance-fog with deterministic breath modulation and Golden Sanctuary bounce glow
- Top-left gold-framed **16x16 minimap overlay** showing architectural tiles, uncollected relics, Pilgrim position, and heading ray
- Bottom status bar displaying Lantern Oil and the 3 Golden Relics

## Generated Assets

Running the native binary produces:
- [`pilgrims_quest_frame.ppm`](pilgrims_quest_frame.ppm) — `320x200` binary P6 RGB screenshot of the Grand Nave Sanctuary approach via `Fs.write_ppm`
- [`pilgrims_fanfare.wav`](pilgrims_fanfare.wav) — 3.20-second `22050 Hz` 16-bit mono PCM Gregorian-style Dorian fifth/octave organum fanfare (`D3/A3/D4/A4/D5`) with two-tap stone-nave reverb via `Fs.write_wav`
- Compact `64x20` ASCII 2.5D perspective preview printed directly to stdout

## Verification, Testing & Native Build

From the Stone repository root:

```bash
# 1. Type-check, ownership-check, and run Demonstratio static proofs
./target/release/stone check --prove engine/petra/games/pilgrims_quest/main.stone

# 2. Run unit tests (DDA ray hits, fisheye-free accuracy, wall collision clamping,
#    relic collection, deterministic 60-frame replay, audio & ASCII preview)
./target/release/stone test engine/petra/games/pilgrims_quest/main.stone

# 3. Run BFS finite-state model checker proving deadlock-freedom and
#    non-negative lantern oil / positive pilgrim health across all reachable states
./target/release/stone verify engine/petra/games/pilgrims_quest/main.stone

# 4. Compile to a native -O3 executable and run the 60-frame walkthrough benchmark
./target/release/stone build --release engine/petra/games/pilgrims_quest/main.stone -o /tmp/stone_pilgrims
/tmp/stone_pilgrims
rm -f /tmp/stone_pilgrims
```
