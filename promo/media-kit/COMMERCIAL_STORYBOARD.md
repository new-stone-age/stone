# Stone 0.2.0 — 45-Second Launch Commercial Storyboard

Production shot list, audio cue sheet, and voiceover script for `promo/stone_commercial.mp4` (`1920x1080`, 16:9, 45.0 seconds; poster frame at `promo/stone_commercial_poster.png`).

> **Note:** This storyboard documents the rendered `promo/stone_commercial.mp4` video from the initial `v0.2.0` cut (prior to deleting `runtime/stone_rt.c`). For the latest live-verified numbers — 100% pure-Stone 14-module runtime (`0` `.c` files), `2,695.44 MiB/s` pure-Stone AES-NI, `#1` `1.01 s` 1BRC, and native OpenGL 3.3 `stone-kicad-gui` (`325.5 ms`) — see [README.md](../../README.md) and [site/index.html](../../site/index.html).

Palette follows [BRAND_GUIDELINES.md](BRAND_GUIDELINES.md): Obsidian Slate (`#0B0E1D`), Masonry Slate (`#131830`), Raw Limestone (`#F6F1E6`), Carved Stone (`#DFD7C5`), Chiseled Gold (`#E2B64C`), and Verified Emerald (`#5FD394`).

## Production Specs

- **Master File:** `promo/stone_commercial.mp4`
- **Poster Frame:** `promo/stone_commercial_poster.png`
- **Resolution & Format:** `1920x1080` (1080p HD, 16:9), H.264 + AAC
- **Total Duration:** `0:45.0` (6 scenes, 7.0–8.0 seconds each)
- **Audio Direction:** Minimalist architectural score built on warm low cello and analog synth fifths, dry stone-chisel transients on scene cuts and metric locks, and a clean harmonic chime resolving the final keystone frame.

---

## 6-Scene Shot List (`0:00–0:45`)

### Scene 1 (`0:00–0:07.5`, 7.5s) — Zero-Rust LLVM 23 Self-Hosting
- **Visual:** Warm architectural sunlight rakes across dressed limestone blocks and a steel drafting square, resolving into an Obsidian Slate (`#0B0E1D`) frame with a hairline Chiseled Gold rule and a 3-stage bootstrap convergence readout.
- **On-Screen Text:**
  - Headline: `Systems software, built to last.`
  - Secondary title: `Stone 0.2.0 · 100% Pure Self-Hosted`
  - Fixed-point telemetry (Verified Emerald): `0 .rs files · 2.86 MB stripped · seed.ll == stage2.ll == stage3.ll (0 B diff)`
  - Hash line: `LLVM 23 IR · 16,395,634 B · 814 fns · sha256: a91972fa...`
- **Motion:** Slow 4% push-in on dressed limestone (3.5s), crisp dissolve into the 3-way fixed-point line, clean chisel cut at `0:07.5`.

### Scene 2 (`0:07.5–0:14.5`, 7.0s) — Demonstratio Proofs, Algebraic Effects & `extern "C"` FFI
- **Visual:** Overhead dark Masonry Slate (`#131830`) engineering drafting grid. Left pane shows a pure Stone contract and algebraic effect handler; right pane shows live x86-64 guard elimination (`48 99 48 f7 f9`).
- **On-Screen Text:**
  - Headline: `Proven before it runs.`
  - Code card:
    ```stone
    @sanctuary
    pub fn quotient(n: i64, d: i64) -> i64
        requires { d > 0 }
    {
        n / d
    }
    ```
  - Prover readout (Verified Emerald): `Demonstratio: 0 division guards -> 48 99 48 f7 f9 (cqo; idiv rcx)`
  - Capability strip: `Resumable 0/1/multi-shot algebraic effects · office/steward/entrust · extern "C" FFI · BFS verify`
- **Motion:** `requires { d > 0 }` highlights in Chiseled Gold at `0:09.2`; division guards collapse into 5 bytes of `cqo; idiv rcx` in Verified Emerald at `0:11.4`.

### Scene 3 (`0:14.5–0:22.5`, 8.0s) — Five Live Zero-LLVM Native Targets (`env -i`)
- **Visual:** Five monolithic limestone columns stand cleanly across an Obsidian Slate stage under a single `env -i` command strip. Gold conduits feed each target card as verification badges lock left to right.
- **On-Screen Text:**
  - Headline: `One pure-Stone compiler. Five native targets.`
  - Command bar: `env -i ./bootstrap/bin/stone emit-elf | emit-arm64-elf | emit-pe | emit-macho | emit-arm64-macho`
  - Column 1: `Linux x86-64 ELF64` — `1,598 B` / `2,081 B` · live `EXIT=0`
  - Column 2: `Linux ARM64 ELF64` — `2,920 B` · `625 insns` · `qemu-aarch64` live
  - Column 3: `Windows 11 PE32+` — `2,560 B` / `3,072 B` (`VirtualAlloc`) · Build 26300 live
  - Column 4: `macOS x86-64 Mach-O` — `4,244 B` · Apple `codesign` valid on disk
  - Column 5: `Apple Silicon ARM64 Mach-O` — `16,628 B` · `codesign` valid (`4/4` SHA-256 slots)
  - Sub-strip: `0 clang · 0 gcc · 0 ld · 0 link.exe · 0 Xcode · f64, structs, Vec<i64>, OOB EXIT=101`
- **Motion:** Five columns light up sequentially at `0:16.0`, `0:16.4`, `0:16.8`, `0:17.2`, and `0:17.6` with crisp percussive ticks.

### Scene 4 (`0:22.5–0:30.0`, 7.5s) — 14-Module KiCad 10 Clean Sweep, PQ-TLS 1.3 & Zstd
- **Visual:** Split drafting frame. Left half renders clean gold horizontal benchmark bars for the 100k-track T3 `--all-rules` DRC clean sweep (`ports/stone-kicad/`); right half shows live PQ-TLS 1.3 and Zstd telemetry.
- **On-Screen Text:**
  - Headline: `Measured on real silicon workloads.`
  - Left bars (`T3 100k-seg --all-rules DRC · 451/451 exact parity`):
    - `Pure-Stone 0.2.0`: `81.97 ms` (`46.68 MB` RSS · `965 KB` CLI)
    - `C++20 -O3`: `160.59 ms`
    - `Blood 10.99`: `503.63 ms`
    - `KiCad 10.0.9`: `6,194 ms`
  - KiCad detail line: `T4 ERC 11.10 ms (595/595) · STEP AP214 17.84 ms · VRML 2.0 17.89 ms · Headless CLI/FFI`
  - Right panel (`0 OpenSSL · 0 libzstd`):
    - `998.43 MiB/s x86-64 AES-NI`
    - `ML-KEM-768 · WOTS+/XMSS · SHA3-256`
    - `Live PQ-TLS 1.3: example.com 200 · cloudflare.com 301`
    - `55/55 bidirectional zstd CLI (-1..-19)`
  - Small print: `ASan+LSan+UBSan clean. Independent third-party human crypto audit pending (SECURITY.md).`
- **Motion:** Benchmark bars extend smoothly over 1.2s; `451/451 exact` and `200 / 301` telemetry lock in Verified Emerald at `0:26.8`.

### Scene 5 (`0:30.0–0:37.5`, 7.5s) — `65/65` Modules & Petra 2D/2.5D/3D Native Renders
- **Visual:** Clean three-column gallery displaying the three native Stone renders generated with zero external graphics or media libraries, framed in Masonry Slate borders:
  - Left frame: `assets/showcase/petra_terrain_3d.png` — `Petra 3D Phong Alpine Terrain`
  - Center frame: `assets/showcase/petra_raycast_25d.png` — `Petra 2.5D Sandstone Raycaster`
  - Right frame: `assets/showcase/petra_orbital_2d.png` — `Petra 2D Orbital Mechanics`
- **On-Screen Text:**
  - Headline: `65/65 modules passing. Zero GC sweeps.`
  - Telemetry strip: `5 canon/ + 60 pkg/ · 100.00/100 hillclimb · 1.5 ms check cache · 201-282 B wasm32`
  - Memory badge: `Deterministic RC-1 + scope drops · 2.42 MB peak RSS · 0 GC sweeps (200k churn)`
- **Motion:** Three panels glide into frame over 0.9s with subtle 3% crop drift inside each render, holding sharp for inspection.

### Scene 6 (`0:37.5–0:45.0`, 7.5s) — Closing Keystone Lockup
- **Visual:** Clean fade to the faceted limestone keystone mark (`assets/icon.svg` / `promo/stone_launch_hero.png`) centered over Obsidian Slate (`#0B0E1D`). Gold blueprint hairlines settle around the mark as the repository URL and zero-Rust bootstrap command resolve below.
- **On-Screen Text:**
  - Primary lockup: `STONE 0.2.0 — Systems software built to last.`
  - Repository URL: `github.com/ModularDevLabs/stone`
  - Bootstrap command: `sh bootstrap/build-standalone.sh`
  - Footer: `MIT License · Zero Rust · ModularDevLabs`
- **Motion:** Subtle horizontal light sweep across the keystone facets (`0:38.0–0:40.0`), then hold steady for five seconds so viewers can read the URL and command without pausing.

---

## Audio and Sound-Design Cue Sheet

| Time | Layer | Cue Description | Mixing / Level Notes |
|---|---|---|---|
| `0:00.0–0:07.5` | Score Open | Warm low cello sustained D2 (`73.42 Hz`) with soft analog synth fifth (A2 `110 Hz`) over faint limestone room tone | Enter smoothly at `-18 LUFS`; clean low-pass rolloff above `7 kHz` |
| `0:07.5` | Cut Foley | Dry stone-chisel transient marking the cut into the drafting table | Tight `-14 LUFS`, 120 ms decay, zero artificial reverb tail |
| `0:07.5–0:14.5` | Prover Bed | Minimal plucked cello ostinato (92 BPM) under the `Demonstratio` code pane; damped mallet tap when `48 99 48 f7 f9` locks at `0:11.4` | `-20 LUFS` under VO, `-15 LUFS` music-only mix; carve `-4 dB` at `350 Hz–2.8 kHz` |
| `0:14.5–0:22.5` | Target Ticks | Five pitched chisel clicks spaced 0.4s apart (`0:16.0`–`0:17.6`) as the five x86-64 and ARM64 target columns lock in | Dry percussive clicks (`-16 LUFS`) stepping cleanly up a pentatonic figure |
| `0:22.5–0:30.0` | Benchmark Pulse | Low synth pulse doubles in subdivision under the KiCad 10 bars; clean harmonic ping when PQ-TLS 1.3 and `55/55` Zstd settle | Steady momentum at `-16 LUFS` (`-20 LUFS` under VO) |
| `0:30.0–0:37.5` | Showcase Lift | Open-fifth cello and upper string pad bloom across the three Petra renders and `65/65` telemetry | Lift to `-13 LUFS` with clean headroom |
| `0:37.5–0:45.0` | End Resolve | Final chisel downbeat at `0:37.5` followed by a clear harmonic chime (D4 + A4 overtone) decaying naturally to silence by `0:44.8` | Acoustic decay to `-inf`, no hard gate cutoff |

---

## Voiceover Script

Written for a calm, plainspoken studio narrator (~112 words total, ~145 WPM). Leave breathing room on the opening limestone shot and finish speaking by `0:43.2` so the closing harmonic chime decays cleanly.

- **`0:01.0–0:07.0` (Scene 1 — 17 words):**
  "Stone zero point two. One hundred percent self-hosted in Stone, with zero Rust and a three-way LLVM twenty-three fixed point."
- **`0:08.0–0:14.0` (Scene 2 — 19 words):**
  "Compile-time proofs drop division guards to five bytes. Multi-shot algebraic effects, scoped capabilities, and C FFI are built in."
- **`0:15.0–0:22.0` (Scene 3 — 22 words):**
  "Under an empty environment, one compiler writes five direct native targets: Linux, Windows eleven, and Apple codesign-valid macOS on x86-64 and ARM64."
- **`0:23.0–0:29.5` (Scene 4 — 22 words):**
  "On a hundred-thousand-track KiCad board, pure Stone beats C++20 and Blood in eighty-two milliseconds, with built-in Post-Quantum TLS and Zstandard."
- **`0:30.5–0:37.0` (Scene 5 — 17 words):**
  "Sixty-five passing modules, Petra 2D and 3D software renders, and deterministic memory with zero garbage-collection sweeps."
- **`0:38.2–0:43.2` (Scene 6 — 15 words):**
  "Stone zero point two. MIT licensed. Clone and bootstrap on GitHub under ModularDevLabs."

### Recording Notes

- **Pronunciation guide:**
  - `Demonstratio`: "deh-mon-STRAH-tee-oh"
  - `ELF64`: "elf sixty-four"
  - `PE32+`: "P-E thirty-two plus"
  - `Mach-O`: "mock-oh"
  - `ARM64`: "arm sixty-four"
  - `KiCad`: "key-cad"
  - `X25519MLKEM768`: on-screen text only; narrator reads "Post-Quantum TLS"
- **Loudness target:** Mix final stereo master to `-14 LUFS` integrated (`-1.0 dBTP` true peak) for YouTube, X, LinkedIn, and HTML5 `<video>`.
