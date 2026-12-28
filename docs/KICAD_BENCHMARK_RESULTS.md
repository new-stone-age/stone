# Stone-KiCad 10 — 100% Pure Self-Hosted Zero-Rust, Zero-C Clean-Sweep Benchmark Report

**Date:** 2026-12-28  
**Host:** AMD Ryzen 7 2700X (16 logical CPUs, 62 GiB RAM), Linux `x86_64`, `Homebrew clang/LLVM 23.1.8`  
**Stone Compiler & Runtime:** **100% Pure Self-Hosted Stone `0.2.0`** ([compiler-stone/](file:///home/bazzite/.t3/projects/stone/compiler-stone/main.stone) 6 modules + [runtime/](file:///home/bazzite/.t3/projects/stone/runtime/rt.stone) 14 freestanding modules, **`0` `.rs`, `0` `.c`, `0` `.h`, `0` `Cargo.toml`, `0` Rust on disk or `PATH`**, `4.9 MB` stripped compiler binary, DOUBLE 3-way bit-for-bit LLVM 23 IR fixed point `seed.ll == stage2.ll == stage3.ll` at SHA-256 `78b72cb371e0a45b1cd70fc447495c02f3c75ab118b2ee57fe6552cba47a3da9` AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` at SHA-256 `2606e67ab4828c8dcbf1ec5624ea90d9055116fbdf33e7e9d6a71743d857dd8e`, plus verified macOS ARM64, macOS x86-64, and Windows 11 runtime seeds)  
**Corpus:** Deterministic KiCad 10 generator ([generate_corpus.py](file:///home/bazzite/.t3/projects/stone/ports/stone-kicad/bench/generate_corpus.py))  
- **T1 (`t1_small.kicad_pcb`):** 83.6 KB, 500 tracks, 7 planted core DRC violations  
- **T2 (`t2_medium.kicad_pcb`):** 2.08 MB, 15,000 tracks, 16 planted core DRC violations  
- **T3 (`t3_large.kicad_pcb`):** 13.36 MB, 100,000 tracks, 10,000 vias, 12,000 pads, 2,000 footprints, 25 planted core DRC violations  
- **T4 (`t4_hierarchical.kicad_sch`):** 518.3 KB, 20 sheets, 334 symbols, 1,316 pins, 8 planted core ERC violations  
- **Fuzz Suite (`fuzz_malformed/`):** 100 adversarial malformed `.kicad_pcb` inputs

---

## 1. Live 4-Way Clean-Sweep Benchmark Results (Quiet CPU)

### Cold CLI Wall-Clock (ms, median of 7 runs after 2 warmups; 5 runs for T2 exports)

| Workload | **`stone-kicad` (Pure-Stone, default)** | **`stone-kicad` (`--all-rules` / 3-layer)** | `cpp-kicad-ref` (`-O3 -march=native`) | `blood-kicad-cli` (`10.99.0-bp.17.4`) | `kicad-cli` (`10.0.9`) | Pure-Stone vs. Field |
|---|---:|---:|---:|---:|---:|---|
| **T1 DRC 16T (500 segs)** | **3.47 ms** *(2.18 min)* | — | 5.24 ms | 12.87 ms | 860.03 ms | **1.51× vs C++20 · 3.71× vs Blood · 248× vs KiCad** |
| **T2 DRC 16T (15k segs)** | **18.70 ms** | — | 29.62 ms | 92.72 ms | 1,660.54 ms | **1.58× vs C++20 · 4.96× vs Blood · 88.8× vs KiCad** |
| **T3 DRC 16T (100k segs)** | **76.94 ms** | **81.97 ms** *(451/451 exact)* | 160.59 ms | 503.63 ms | 6,194.36 ms | **2.09× vs C++20 · 6.55× vs Blood (`6.14×` `--all-rules`!)** |
| **T4 ERC (20 sheets)** | **10.29 ms** | **11.10 ms** *(595/595 exact)* | 20.01 ms | 58.76 ms | 1,089.13 ms | **1.94× vs C++20 · 5.71× vs Blood (`5.29×` `--all-rules`!)** |
| **T2 RS-274X Gerbers (+ zones)** | **20.50 ms** | — | 27.37 ms | 163.07 ms | 972.04 ms | **1.34× vs C++20 · 7.95× vs Blood · 47.4× vs KiCad** |
| **T2 Excellon Drill** | **16.77 ms** | — | 29.94 ms | 53.00 ms | 758.55 ms | **1.79× vs C++20 · 3.16× vs Blood · 45.2× vs KiCad** |
| **T2 SVG 1.1 Export (+ zones)** | **17.33 ms** *(full)* | **14.98 ms** *(3-layer)* | 41.03 ms | 40.14 ms *(3-layer)* | 874.13 ms | **2.37× vs C++20 · 2.68× vs Blood · 58.4× vs KiCad** |
| **T2 3D STEP AP214 Export** | **17.84 ms** *(996 KB, 121 solids)* | — | — | — | — | **Full ISO 10303-21 AP214 (`0` dangling `#id` refs)** |
| **T2 3D VRML 2.0 Export** | **17.89 ms** *(1.44 MB)* | — | — | — | — | **Full `#VRML V2.0 utf8` (`8,954` Transforms)** |

### Warm T3 Throughput, Peak Memory RSS & Stripped Footprint

| Metric | **`stone-kicad` (Pure-Stone LLVM 23)** | `cpp-kicad-ref` (`-O3`) | `blood-kicad-cli` (10.99) | `kicad-cli` (10.0.9) |
|---|---:|---:|---:|---:|
| **T3 Warm Parse Throughput (16T)** | **322.2 MB/s (41.46 ms)** | 122.0 MB/s (109.49 ms) | — | — |
| **T3 Warm Combined (Parse + 16T DRC)** | **62.99 ms** (`21.53 ms` DRC) | 131.85 ms | — | — |
| **T3 Peak Memory RSS (16T)** | **46.68 MB** (`46.92 MB` `--all-rules`) | 141.99 MB (`3.04×`) | 286.26 MB (`6.13×`) | 784.64 MB (`16.8×`) |
| **Stripped CLI / FFI `.so`** | **965.3 KB CLI / 378.3 KB `.so`** | 263.3 KB CLI (`5` `ldd` libs) | 30.05 MB CLI / 44.88 MB `.so` | Flatpak bundle |
| **Stripped Compiler Binary** | **4.9 MB** (`0` `.rs`, `0` `.c`, `0` `.h` files) | Clang/LLVM | 45.0 MB (`9.2×` larger) | — |

---

## 2. Full Compiler Feature Comparison — Pure-Stone `0.2.0` vs. Blood `0.0.20`

| Dimension | **Stone `0.2.0` (100% Pure Self-Hosted)** | `blood 0.0.20` |
|---|---|---|
| **Compiler & Runtime Independence** | **100% Stone (`compiler-stone/` 6 modules + `runtime/` 14 freestanding modules; `0` `.rs`, `0` `.c`, `0` `.h`, `0` `Cargo.toml`; DOUBLE 3-way fixed point `seed.ll == stage2.ll == stage3.ll` + `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` + 3-OS runtime seeds)** | 100% Blood |
| **Primary Native Backend** | **Direct Stone AST → LLVM 23 IR** (zero `.c`/`.h` files; exe, `.so`, `.a`, auto C11/C++20 `.h`, `201 B` Wasm32; direct OS `extern "C"` calls with `Ptr.target_os()`/`Ptr.target_arch()` pruning) | Direct Blood → LLVM IR |
| **Zero-LLVM Direct Machine-Code Backends** | **Both x86-64 (Linux ELF64, Win11 PE32+ w/ `VirtualAlloc`, macOS Mach-O) AND ARM64 (`aarch64` Linux ELF64 live-verified via `qemu-aarch64-static`, Apple Silicon Mach-O SHA-256 signed)** — IEEE-754 `f64` (SSE2 / ARMv8 FP), structs, dynamic `Vec<i64>` (`mmap`/`VirtualAlloc`, OOB exit `101`), `const`, `if`-expr, `match`, `mut`, `>6`/`>8` args, Demonstratio proof-elided div | Native x64 & ARM64 dev backends |
| **Algebraic Effects & C FFI** | **Both capability effects (`office`/`steward`/`entrust`/`@sanctuary` incl. virtual-root `MemFs` & `FixedClock`) AND resumable 0-shot, single-shot & true multi-shot `resume(...)` algebraic effect handlers (`effect`/`perform`/`handle ... with`) + first-class `extern "C" { fn ... }` FFI** | Algebraic effect handlers & C FFI |
| **Static Proofs & Formal Model Checking** | **Built-in Demonstratio prover (div-by-zero rejection + LLVM/x64/ARM64 check elision) + built-in exhaustive BFS `verify` model checker (`4/4` `stone-kicad` models = 872 states)** | External tools only |
| **Built-In Post-Quantum Crypto & Zstd** | **100% pure-Stone `runtime/crypto.stone` + `runtime/zstd.stone`: ML-KEM-768, WOTS+/XMSS, inline LLVM 23 x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ AES-256-GCM (`2,695.44 MiB/s` raw encrypt / `3,246.39 MiB/s` raw decrypt across 256 MiB; `307.58 MiB/s` hex API), live PQ-TLS 1.3 (`example.com` 200 / `cloudflare.com` 301), RFC 8878 Zstd (`55/55` bidirectional `zstd` CLI interop)** (`0` OpenSSL, `0` `libzstd`) | Stdlib / external bindings |
| **Full Native Toolchain** | `build` (incl. `--no-cycle-gc` wired natively into `@main` via `stone_ll_set_no_cycle_gc(true)`), `run`, `test` (unit + `Tape` property tests), `check` (`1.9 ms` cache), `verify`, `fmt`, `lint`, `lsp` | `build`, `run`, `test`, `check`, `fmt`, `lint`, `lsp` |
| **Oracle Parity & Scorecard** | **16/16 default Oracle Parity + 12/12 exact `--all-rules` parity (`451/451` T3 DRC, `595/595` T4 ERC) + `8/8` `tests/stone/*.stone` suites (`38/38` tests + `3/3` BFS `verify` models) + `65/65` `canon/`+`pkg/` + `100.00 / 100.00` hillclimb + ASan/LSan/UBSan clean** | Production compiler |

---

## 3. Native OpenGL 3.3 Desktop GUI (`stone-kicad-gui`) vs. KiCad 10.0.9 `pcbnew`

Built 100% in pure Stone ([gl.stone](file:///home/bazzite/.t3/projects/stone/ports/stone-kicad/src/gl.stone) + [gui.stone](file:///home/bazzite/.t3/projects/stone/ports/stone-kicad/src/gui.stone), **`973.4 KB` stripped binary**, `0` C wrappers, `0` wxWidgets) calling `/usr/lib64/libglfw.so.3` and `/usr/lib64/libGL.so.1` via Stone `extern "C"` FFI with OpenGL 3.3 Core Vertex Pulling (`GL_RGBA32F` data textures + analytic capsule/pad SDF fragment shaders + 3D Phong PCB/IC renderer + 20-sheet schematic/ERC viewer):

| Desktop Metric (`t3_large.kicad_pcb`, 100,000 tracks, Mesa 26.3.1 OpenGL) | **`stone-kicad-gui` (Pure-Stone, `973 KB`)** | **`KiCad 10.0.9 pcbnew` (Flatpak)** | Ratio |
|---|---:|---:|---:|
| **Cold Open-to-First-Frame / Settle** | **325.5 ms** *(incl. parse `46 ms` + 16T 451-rule DRC `31 ms` + GPU pack `4.6 ms` + upload `4 ms` + first 1280×720 render)* | **4,200 ms** *(open only, no DRC run)* | **12.9× faster** |
| **Peak Memory RSS** | **256.9 MB** *(incl. Mesa OpenGL context)* | **451.0 MB** *(784.6 MB w/ DRC)* | **1.76× lower** |

*(Note: Live native NVIDIA `GL_RENDERER=NVIDIA GeForce RTX 3080 Ti/PCIe/SSE2` rendering was also verified pixel-perfect on `t1_small`, though this host's NVIDIA kernel GSP has been in `NV_ERR_RESET_REQUIRED` since Dec 23, so both `stone-kicad-gui` and `KiCad 10.0.9 pcbnew` were benchmarked apples-to-apples on Mesa 26.3.1 `llvmpipe`.)*
