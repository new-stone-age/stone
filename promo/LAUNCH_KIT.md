# Stone 0.2.0 — Launch Kit

Launch index for **Stone 0.2.0** (*Welcome to the New Stone Age. Systems software built to last. Carved in Stone.*), published by ModularDevLabs under the MIT License at `https://github.com/ModularDevLabs/stone`.

Every figure below comes from reproducible zero-Rust, zero-C runs (`0` `.rs`, `0` `.c`, `0` `.h` across compiler, runtime, and bootstrap) on Linux x86-64, Linux ARM64 (`qemu-aarch64-static`), Windows 11 Home (Build 26300), and macOS 26.7.4 (`25G429`): `sh bootstrap/build-standalone.sh` (double 3-way bit-for-bit LLVM 23 IR fixed point), `bash compiler-stone/bootstrap.sh` (`8/8` stages), `9/9` `tests/stone/*.stone` suites (`47/47` tests + `3/3` BFS `verify` models), `66/66` `canon/` + `pkg/` tests via `./bootstrap/bin/stone test`, `python3 bench/hillclimb.py` (`100.00 / 100.00`), `bench/1brc/stone_1brc.stone` (#1 overall), `opus/stone-age-3d/` (SOLSTICE 3D), and `ports/stone-kicad/` (headless CLI/FFI + Native OpenGL 3.3 Desktop GUI).

---

## Launch Hub & Flagship Assets

| Asset | Path | Notes |
|---|---|---|
| Getting Started Guide (Web + MD) | [`../site/getting-started.html`](../site/getting-started.html) · [`../docs/GETTING_STARTED.md`](../docs/GETTING_STARTED.md) | 10-minute copy-paste walkthrough (running `.stone` vs native apps, `bootstrap/install.sh`, Hello World, ownership, `Demonstratio`, `try`/`catch`, `office`/`steward`, multi-shot effects, `verify`, CLI cheat sheet) |
| Flagship Website | [`../site/index.html`](../site/index.html) | Editorial obsidian/paper Stone 0.2.0 launch site with interactive benchmarks, on-page Getting Started, Demonstratio slider, BFS `verify`, offices/effects, lifetime comparison, and 5-target byte inspector (`../site/llms.txt` for AI agents) |
| Static Launch Hub | [`index.html`](index.html) | Single-page Stone 0.2.0 launch overview, asset gallery, 1BRC #1, KiCad 10 CLI/FFI + OpenGL 3.3 GUI, and quickstart commands |
| KiCad 10 Benchmark Card (16:9) | [`stone_kicad_benchmark_card.png`](stone_kicad_benchmark_card.png) | KiCad 10 benchmark comparison vs C++20 `-O3`, `blood-kicad-cli`, and `kicad-cli 10.0.9` |
| 45s 1080p Commercial | [`stone_commercial.mp4`](stone_commercial.mp4) | 6-scene HD launch film; poster at [`stone_commercial_poster.png`](stone_commercial_poster.png) |
| Hero Launch Banner (16:9) | [`stone_launch_hero.png`](stone_launch_hero.png) | Faceted limestone keystone lockup for GitHub README, blog header, and social cards |
| Announcement Card (16:9) | [`stone_announcement_card.png`](stone_announcement_card.png) | Stone 0.2.0 release graphic |
| Ecosystem Summary Card (16:9) | [`stone_ecosystem_card.png`](stone_ecosystem_card.png) | Zero-LLVM targets, pure-Stone crypto, and 65-module overview |
| Open Graph Preview (1200×630) | [`media-kit/stone_og_card_1200x630.png`](media-kit/stone_og_card_1200x630.png) | Social link card for X, HN, LinkedIn, and Discord |
| Vector Emblem | [`../assets/icon.svg`](../assets/icon.svg) | Faceted architectural keystone SVG mark |
| Astra GTM Strategy & Deck | [`astra-gtm/README.md`](astra-gtm/README.md) | Positioning critique, copy deck (`astra-gtm/LAUNCH_COPY_DECK.md`), and presentation ([`astra-gtm/index.html`](astra-gtm/index.html)) |

### In-Tree Showcases & Workloads

1. **One Billion Row Challenge (`bench/1brc/stone_1brc.stone`) — #1 Overall** — `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in **`1.01 s` median** (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `361 KiB` stripped) on the zero-C pure-Stone runtime, beating AVX2 C++20, AVX2 Rust, and DuckDB 2.0.1.
2. **KiCad 10 Headless CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`)** — Headless CLI/FFI (`965 KB` CLI, `378 KB` `.so`: Zones, `.kicad_dru` custom rules DSL, 3D STEP AP214 & VRML 2.0, `.kicad_sym`/`.kicad_mod` library loader, Gerbers, Drill, SVG, DRC, ERC) plus a Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets) that opens a 100k-track T3 PCB, runs 451 DRC rules, and renders its first 1280×720 frame in **`325.5 ms`** (`12.9×` faster than `pcbnew`).
3. **Petra 3D Alpine Terrain** — Z-buffered Phong heightfield rasterizer ([`../assets/showcase/petra_terrain_3d.png`](../assets/showcase/petra_terrain_3d.png))
4. **Petra 2.5D Sandstone Labyrinth** — DDA textured raycaster ([`../assets/showcase/petra_raycast_25d.png`](../assets/showcase/petra_raycast_25d.png))
5. **Petra 2D Orbital Mechanics** — Multi-body RK4 simulation and rasterizer ([`../assets/showcase/petra_orbital_2d.png`](../assets/showcase/petra_orbital_2d.png))
6. **`opus/sanctum-playable`** — Browser WebAssembly demo ([`../opus/sanctum-playable/web/index.html`](../opus/sanctum-playable/web/index.html), screenshot [`../assets/showcase/sanctum_playable.png`](../assets/showcase/sanctum_playable.png))
7. **Networking & GPU Packages** — `suites/basilica-net/`, `pkg/pqc` (ML-KEM-768 + WOTS+/XMSS), and `pkg/gpu` + `pkg/shader` (WebGPU-style command encoder + Khronos SPIR-V emitter)

---

## Media Kit (`promo/media-kit/`)

| Document | Contents |
|---|---|
| [`media-kit/README.md`](media-kit/README.md) | Asset inventory, verified metrics table, MIT press usage terms, and verification commands |
| [`media-kit/PRESS_RELEASE.md`](media-kit/PRESS_RELEASE.md) | Release announcement, technical fact sheet, and reproduction steps |
| [`media-kit/COMMERCIAL_STORYBOARD.md`](media-kit/COMMERCIAL_STORYBOARD.md) | 45-second shot list (`0:00–0:45`), audio cues, and narration for `stone_commercial.mp4` |
| [`media-kit/FOUNDER_FAQ.md`](media-kit/FOUNDER_FAQ.md) | Direct answers to engineering, architecture, and audit questions |
| [`media-kit/SOCIAL_PLAYBOOK.md`](media-kit/SOCIAL_PLAYBOOK.md) | Launch-day copy and reproducible commands for Show HN, X, Reddit, LinkedIn, and YouTube |
| [`media-kit/BRAND_GUIDELINES.md`](media-kit/BRAND_GUIDELINES.md) | Color tokens (Obsidian Slate `#0B0E1D`, Masonry Slate `#131830`, Raw Limestone `#F6F1E6`, Carved Stone `#DFD7C5`, Chiseled Gold `#E2B64C`, Verified Emerald `#5FD394`), type pairing, and `assets/icon.svg` usage |

---

## Verified Stone 0.2.0 Release Summary

- **100% Pure Self-Hosted Compiler + 100% Pure-Stone Freestanding Runtime (`0` `.rs`, `0` `.c`, `0` `.h` across compiler, runtime, and bootstrap):**
  - Compiler: `compiler-stone/` (6 Stone modules: `main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`).
  - Runtime: `runtime/` (14 pure-Stone freestanding modules: `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`). Calls OS libc/libm/libpthread (Linux), libSystem (macOS ARM64/x86-64), and UCRT/Kernel32/Advapi32/Winsock2 (Windows 11) directly via `extern "C"` with compile-time 3-OS branch pruning (`Ptr.target_os()` / `Ptr.target_arch()`).
  - **Double 3-Way Bit-for-Bit Pure LLVM 23 IR Fixed Point (`sh bootstrap/build-standalone.sh`, `0 B` diff):**
    - Compiler seed `bootstrap/stonec_seed.ll.gz` (`2.1 MB` gz, `20,332,893 B` raw, `861` fns): `seed.ll == stage2.ll == stage3.ll`, SHA-256 `cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1`
    - Runtime Linux seed `bootstrap/stone_rt_seed.ll.gz` (`603 KB` gz, `4,255,298 B` raw, `928` fns): `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`, SHA-256 `3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e`
    - Cross-OS runtime seeds: `bootstrap/stone_rt_seed_macos_arm64.ll.gz` (`598 KB`), `bootstrap/stone_rt_seed_macos_x64.ll.gz` (`603 KB`), `bootstrap/stone_rt_seed_windows.ll.gz` (`608 KB`) — all cross-compiled & OS-import verified to native Mach-O / COFF `.obj` with zero POSIX leaks on Windows.
  - Stripped compiler binary: **`5.7 MB`** (`7.9×` smaller than `blood 0.0.20` at `45.0 MB`). `--no-cycle-gc` CLI flag wired natively into `@main`.
- **Verification Gates (`0` Rust, `0` C):** `sh bootstrap/build-standalone.sh`, `bash compiler-stone/bootstrap.sh` (`8/8` stages), **`9/9` `tests/stone/*.stone` suites (`47/47` tests + `3/3` BFS `verify` models)**, **`66/66` `canon/` (5) + `pkg/` (61, including `pkg/engine3d`) modules passing `stone test` (`0` failures)**, `python3 bench/hillclimb.py` (**`100.00 / 100.00`**), cached check **`1.9 ms`**, WebAssembly `wasm32` **`201 B`**, and 5 zero-LLVM `env -i` targets.
- **Language Capabilities:** Compile-time ownership and linear types without lifetime annotations; resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`); capability offices and stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`); first-class `extern "C" { fn ... }` FFI with `@sanctuary` purity; Demonstratio static contract prover + exhaustive BFS `verify` model checker; deterministic RC-1 + scope drops (`2.42 MB` peak RSS, `0` GC sweeps across 200k churn; `--no-cycle-gc` wired natively into `@main`).
- **5 Live-Verified Zero-LLVM Direct Machine-Code Targets (`env -i`, zero `clang`/`gcc`/`ld`/`link.exe`/Xcode; `f64`, structs, dynamic `Vec<i64>`, OOB trap `EXIT=101`):**
  - **Linux `x86_64` ELF64:** `1,598 B` (`native_hello`) / `2,081 B` (full `f64`+struct+`Vec`), live `EXIT=0` / OOB `101`
  - **Linux `ARM64` (`aarch64`) ELF64:** `2,448 B` (`native_hello`) / `2,920 B` (full `f64`+struct+`Vec`), live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes
  - **Windows 11 `x86_64` PE32+ `.exe`:** `2,560 B` / `3,072 B` with `VirtualAlloc`, verified live on Windows 11 Home Build 26300
  - **macOS `x86_64` Mach-O:** `4,244 B`, verified live on macOS 26.7.4 (`25G429`) + Apple `codesign --verify --verbose=4` `valid on disk`
  - **Apple Silicon `ARM64` Mach-O:** `16,628 B`, Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, `4/4` SHA-256 slots
- **One Billion Row Challenge (`bench/1brc/stone_1brc.stone`) — #1 Overall:**
  - `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` Peak RSS, `361 KiB` stripped, 5/5 exact SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`) on the zero-C pure-Stone runtime.
  - Beats original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`).
- **KiCad 10 Headless CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`):**
  - **Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets):** opens 100k-track T3 PCB + runs 451 DRC rules + renders first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, **`12.9×` faster**).
  - **Headless CLI/FFI:** Zones, `.kicad_dru` custom rules DSL, 3D STEP AP214 (`17.84 ms`) & VRML 2.0 (`17.89 ms`), `.kicad_sym`/`.kicad_mod` library loader, Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full). **16/16 default Oracle Parity** + **12/12 exact rule-for-rule `--all-rules` parity**:
    - T3 DRC (`451/451` violations): **`81.97 ms`** vs C++20 `-O3` `160.59 ms` (`1.96×`), `blood-kicad-cli` `503.63 ms` (`6.14×`), `kicad-cli 10.0.9` `6,194 ms` (`75.56×`)
    - T4 ERC (`595/595` violations): **`11.10 ms`** vs C++20 `-O3` `20.01 ms` (`1.80×`), `blood-kicad-cli` `58.76 ms` (`5.29×`)
    - Headless footprint & sanitizers: **`46.68 MB` peak RSS**, `965 KB` stripped CLI, `378 KB` `.so`, ASan+LSan+UBSan clean.
- **Hardware AES-NI + PCLMULQDQ Post-Quantum Crypto, Live PQ-TLS 1.3 & Zstandard (100% Pure Stone, `0` OpenSSL, `0` `libzstd`, `0` C):**
  - Pure-Stone LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`runtime/crypto.stone` + runtime `cpuid` dispatch & portable software fallback): Raw AES-256-GCM Encrypt **`2,695.44 MiB/s`** (`2.7×` faster than the retired C runtime), Decrypt **`3,246.39 MiB/s`**.
  - FIPS 203 ML-KEM-768, WOTS+/XMSS, FIPS 202 SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`).
  - *Audit disclosure:* Not independently audited (`SECURITY.md`).

---

## Tagline Bank

- **Hero motto:** `Welcome to the New Stone Age.`
- **Primary tagline:** `Stone — Systems software built to last.`
- **Short mark:** `Carved in Stone.`
- **GitHub description:** `100% pure self-hosted systems language & freestanding runtime (0 .rs, 0 .c, 0 .h; pure LLVM 23 IR). #1 1BRC (1.01 s), 5 zero-LLVM targets, KiCad 10 CLI/FFI + OpenGL 3.3 GUI (325.5 ms), 2,695 MiB/s pure-Stone AES-NI + PQ-TLS 1.3, algebraic effects, Demonstratio proofs, and 66/66 modules.`
- **Technical summary:** `0 .rs / 0 .c / 0 .h, double 3-way LLVM 23 IR fixed point (5.7 MB compiler, 14-module pure-Stone runtime + 3-OS seeds), 1BRC #1 in 1.01 s (13.66 GB/s), 2,695.44 MiB/s enc / 3,246.39 MiB/s dec pure-Stone AES-NI + live PQ-TLS 1.3, KiCad 10 OpenGL 3.3 GUI in 325.5 ms (12.9x vs pcbnew) & T3 DRC in 81.97 ms, 5 env -i targets, 9/9 suites + 66/66 modules.`

---

## Quick Verification Commands (Zero Rust, Zero C)

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone

# 1. Zero-Rust, zero-C standalone LLVM 23 bootstrap (double 3-way bit-for-bit fixed point)
sh bootstrap/build-standalone.sh
# Windows 11 PowerShell: .\bootstrap\build-standalone.ps1

# 2. Full 8-stage verification + 100.00/100.00 hill-climb scorecard
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py

# 3. Direct zero-LLVM emission across all 5 targets under env -i
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone out_linux_x64
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone out_linux_arm64
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone out_win11.exe
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone out_mac_x64
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone out_mac_arm64
```
