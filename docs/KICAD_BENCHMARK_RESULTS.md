# Stone-KiCad 10 — 100% Pure Self-Hosted Zero-Rust, Zero-C Clean-Sweep Benchmark Report

**Date:** 2026-12-30  
**Host:** AMD Ryzen 7 2700X (16 logical CPUs, 62 GiB RAM), Linux `x86_64`, `Homebrew clang/LLVM 23.1.8`  
**Stone Compiler & Runtime:** **100% Pure Self-Hosted Stone `0.2.0`** ([`compiler-stone/`](../compiler-stone/README.md) `16` pure-Stone modules + [`runtime/`](../runtime/rt.stone) `14` freestanding modules, `1,072` Stone fns, **`0` `.rs`, `0` `.c`, `0` `.h`, `0` `Cargo.toml`, `0` Rust on disk or `PATH`**, **`6.54 MiB`** / `6,859,104 B` stripped compiler binary, DOUBLE 3-way bit-for-bit LLVM 23 IR fixed point `seed.ll == stage2.ll == stage3.ll` at SHA-256 `b777213772a50dfcb60eaeb55e393756d0036683be825a38fb9115763040e0f3` AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` at SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`, plus verified Linux ARM64, macOS ARM64, macOS x86-64, and Windows 11 runtime seeds).  
**Stone-KiCad Implementation:** **`16` pure-Stone modules** under [`ports/stone-kicad/src/`](../ports/stone-kicad/src/main.stone) (14 headless CLI/FFI engine modules + 2 Native OpenGL 3.3 Desktop GUI modules `gl.stone` and `gui.stone`).  
**Corpus:** Deterministic KiCad 10 generator ([`generate_corpus.py`](../ports/stone-kicad/bench/generate_corpus.py))  
- **T1 (`t1_small.kicad_pcb`):** 83.6 KB, 500 tracks, 24 vias, 48 pads, 12 footprints, 2 zones, 7 planted core DRC violations  
- **T2 (`t2_medium.kicad_pcb`):** 2.08 MB, 15,000 tracks, 600 vias, 480 pads, 120 footprints, 8 zones, 16 planted core DRC violations  
- **T3 (`t3_large.kicad_pcb`):** 13.36 MB, 100,000 tracks, **4,000 vias, 1,600 pads, 400 footprints**, 16 zones, 25 planted core DRC violations  
- **T4 (`t4_hierarchical.kicad_sch`):** 518.3 KB, 20 sheets, 334 symbols, 1,316 pins, 8 planted core ERC violations  
- **Fuzz Suite (`fuzz_malformed/`):** 100 adversarial malformed `.kicad_pcb` inputs

> **Methodology & Parity Transparency Notes:**
> 1. **DRC vs. ERC Parity:** Under `--all-rules`, T1/T2/T3 PCB DRC violation counts match upstream `kicad-cli 10.0.9` (`65 / 351 / 451` capped violation counts across `12` rules). On T4 schematic ERC under `--all-rules`, `stone-kicad` reports **`595` violations** matching `blood-kicad-cli` (`595/595`), whereas upstream `kicad-cli 10.0.9` reports **`633`** (difference: `40` `label_dangling` + annotation diffs).
> 2. **Rival Baseline Scope:** `cpp-kicad-ref` runs default DRC/ERC rules (not `--all-rules`). Upstream `kicad-cli 10.0.9` is packaged via Flatpak on this Linux host, which adds **`~263 ms`** of Flatpak container startup overhead to each cold CLI invocation.
> 3. **Stripped Binary Footprint Evolution:** Current live `--release` stripped binaries built with Stone `0.2.0` are **`2.03 MiB`** (`2,123,656 B`) for `stone-kicad` CLI, **`765.3 KiB`** (`783,696 B`) for `libstone_kicad.so`, and **`1.90 MiB`** (`1,991,752 B`) for `stone-kicad-gui` (reflecting subsequent pure-Stone runtime security hardening, X.509/TLS 1.3 checks, and lexical crypto DI infrastructure; the earlier benchmark-session builds were `965 KB` CLI / `378 KB` `.so` / `973 KB` GUI).

---

## 1. Live 4-Way Clean-Sweep Benchmark Results (Quiet CPU)

### Cold CLI Wall-Clock (ms, median of 7 runs after 2 warmups; 5 runs for T2 exports)

| Workload | **`stone-kicad` (Pure-Stone, default)** | **`stone-kicad` (`--all-rules` / 3-layer)** | `cpp-kicad-ref` (`-O3 -march=native`, default rules) | `blood-kicad-cli` (`10.99.0-bp.17.4`) | `kicad-cli` (`10.0.9`, Flatpak `~263 ms` startup) | Pure-Stone vs. Field |
|---|---:|---:|---:|---:|---:|---|
| **T1 DRC 16T (500 segs)** | **3.47 ms** *(2.18 min)* | — | 5.24 ms | 12.87 ms | 860.03 ms | **1.51× vs C++20 · 3.71× vs Blood · 248× vs KiCad** |
| **T2 DRC 16T (15k segs)** | **18.70 ms** | — | 29.62 ms | 92.72 ms | 1,660.54 ms | **1.58× vs C++20 · 4.96× vs Blood · 88.8× vs KiCad** |
| **T3 DRC 16T (100k segs)** | **76.94 ms** | **81.97 ms** *(451/451 across 12 rules)* | 160.59 ms | 503.63 ms | 6,194.36 ms | **2.09× vs C++20 · 6.55× vs Blood (`6.14×` `--all-rules`)** |
| **T4 ERC (20 sheets)** | **10.29 ms** | **11.10 ms** *(595 vs Blood; 633 upstream KiCad)* | 20.01 ms | 58.76 ms | 1,089.13 ms | **1.94× vs C++20 · 5.71× vs Blood (`5.29×` `--all-rules`)** |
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
| **Live Stripped CLI / FFI `.so`** | **2.03 MiB CLI (`2,123,656 B`) / 765.3 KiB `.so` (`783,696 B`)** | 263.3 KiB CLI (`5` `ldd` libs) | 28.66 MiB CLI (`30.05 MB`) / 42.80 MiB `.so` | Flatpak bundle |
| **Live Stripped Compiler Binary** | **6.54 MiB (`6,859,104 B`)** (`0` `.rs`, `0` `.c`, `0` `.h`) | Clang/LLVM | 42.9 MiB (`45.0 MB`, `6.6×` larger) | — |

---

## 2. Full Compiler Feature Comparison — Pure-Stone `0.2.0` vs. Blood `0.0.20`

| Dimension | **Stone `0.2.0` (100% Pure Self-Hosted)** | `blood 0.0.20` |
|---|---|---|
| **Compiler & Runtime Independence** | **100% Stone (`compiler-stone/` `16` modules + `runtime/` `14` freestanding modules, `1,072` Stone fns; `0` `.rs`, `0` `.c`, `0` `.h`, `0` `Cargo.toml`; DOUBLE 3-way fixed point `seed.ll == stage2.ll == stage3.ll` + `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` + 5 OS runtime seeds; Perceus-style RC elision & in-place reuse)** | 100% Blood |
| **Primary Native Backend** | **Direct Stone AST → LLVM 23 IR** (requires LLVM 23 + OS libc for full language; zero `.c`/`.h` files; exe, `.so`, `.a`, auto C11/C++20 `.h`, `466 B` `wasm_math.wasm` / `83 B` minimal `wasm32`; direct OS `extern "C"` calls with `Ptr.target_os()`/`Ptr.target_arch()` pruning) | Direct Blood → LLVM IR |
| **Zero-LLVM Direct Machine-Code Backends** | **5 standalone targets (0 clang/ld/libc for standalone native subset):** x86-64 (Linux ELF64 `2,010 B`, Win11 PE32+ `3,072 B` w/ `VirtualAlloc`, macOS Mach-O `4,244 B`) AND ARM64 (`aarch64` Linux ELF64 `2,624 B` live-verified via `qemu-aarch64-static`, Apple Silicon Mach-O `16,628 B` SHA-256 signed) — IEEE-754 `f64`, structs, dynamic `Vec<i64>` (OOB exit `101`), `const`, `if`-expr, `match`, `mut`, `>6`/`>8` args, Demonstratio proof-elided div | Native x64 & ARM64 dev backends |
| **Algebraic Effects, Offices & C FFI** | **Both capability offices (`office`/`steward`/`entrust`/`@sanctuary` incl. first-class `Unsafe` office gating `Ptr.*` & FFI, virtual-root `MemFs`, `FixedClock`, `MockCrypto`, and zero-C `pkg/openssl` & `pkg/awslc` lexical crypto/TLS DI) AND resumable 0-shot, single-shot & true multi-shot `resume(...)` algebraic effect handlers (`effect`/`perform`/`handle ... with`) + first-class `extern "C" { fn ... }` FFI** | Algebraic effect handlers & C FFI |
| **Static Proofs & Formal Model Checking** | **Built-in Demonstratio prover (div-by-zero & `requires`/`ensures` check elision + deterministic runtime `ensures` traps + debug checked signed overflow + `must_use` on `Result`/`Option`) + built-in exhaustive BFS `verify` model checker (`4/4` `stone-kicad` models = 872 states)** | External tools only |
| **Built-In Post-Quantum Crypto, Swappable DI & Zstd** | **100% pure-Stone `runtime/crypto.stone` + `runtime/zstd.stone` (ML-KEM-768, WOTS+/XMSS, inline LLVM 23 x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ at `2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec, live PQ-TLS 1.3, `55/55` RFC 8878 Zstd interop — unaudited, see `SECURITY.md`) PLUS zero-C lexical DI swap to audited `pkg/openssl` (OpenSSL 3.5+) or `pkg/awslc` (AWS-LC)** | Stdlib / external bindings |
| **Full Native Toolchain** | `build` (incl. `--no-cycle-gc` wired natively into `@main` via `stone_ll_set_no_cycle_gc(true)`), `run`, `test` (unit + `Tape` property tests + `--asan`/`--ubsan`/`--tsan`), `check` (`~2.2 ms` cached), `verify`, `fmt`, `lint`, `lsp` | `build`, `run`, `test`, `check`, `fmt`, `lint`, `lsp` |
| **Oracle Parity & Scorecard** | **16/16 default Oracle Parity + T1/T2/T3 DRC `--all-rules` match upstream KiCad 10.0.9 (`65/351/451` across 12 rules) + T4 ERC `595` vs Blood (`633` upstream KiCad) + `12/12` `tests/stone/*.stone` regression & fuzz suites (`79/79` tests incl. `17`-suite fuzzer + `3/3` BFS `verify` models) + `16/16` compiler unit suites (`77/77`) + `68/68` `canon/`+`pkg/` + `8/8` bare-metal gate + `100.00 / 100.00` hillclimb + ASan/LSan/UBSan clean** | Production compiler |

---

## 3. Native OpenGL 3.3 Desktop GUI (`stone-kicad-gui`) vs. KiCad 10.0.9 `pcbnew`

Built 100% in pure Stone ([`gl.stone`](../ports/stone-kicad/src/gl.stone) + [`gui.stone`](../ports/stone-kicad/src/gui.stone), **`1.90 MiB` / `1,991,752 B` live stripped binary**, `0` C wrappers, `0` wxWidgets) calling `/usr/lib64/libglfw.so.3` and `/usr/lib64/libGL.so.1` via Stone `extern "C"` FFI with OpenGL 3.3 Core Vertex Pulling (`GL_RGBA32F` data textures + analytic capsule/pad SDF fragment shaders + 3D Phong PCB/IC renderer + 20-sheet schematic/ERC viewer):

| Desktop Metric (`t3_large.kicad_pcb`, 100,000 tracks, Mesa 26.3.1 OpenGL `llvmpipe`) | **`stone-kicad-gui` (Pure-Stone, `1.90 MiB` live stripped)** | **`KiCad 10.0.9 pcbnew` (Flatpak)** | Ratio |
|---|---:|---:|---:|
| **Cold Open-to-First-Frame / Settle** | **325.5 ms** *(incl. parse `46 ms` + 16T 451-violation DRC across 12 rules `31 ms` + GPU pack `4.6 ms` + upload `4 ms` + first 1280×720 render)* | **4,200 ms** *(open only, no DRC run)* | **12.9× faster** |
| **Peak Memory RSS** | **256.9 MB** *(incl. Mesa OpenGL context)* | **451.0 MB** *(784.6 MB w/ DRC)* | **1.76× lower** |

*(Note: Hardware OpenGL 3.3 rendering was verified pixel-perfect on `NVIDIA GeForce RTX 3080 Ti/PCIe/SSE2`; the apples-to-apples cold-start benchmark and headless `--screenshot` captures were recorded on Mesa 26.3.1 `llvmpipe` on the same Linux host for both `stone-kicad-gui` and `KiCad 10.0.9 pcbnew`.)*
