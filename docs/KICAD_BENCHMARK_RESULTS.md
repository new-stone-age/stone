# Stone-KiCad 10 — 100% Pure Self-Hosted Zero-Rust Clean-Sweep Benchmark Report

**Date:** 2026-12-27  
**Host:** AMD Ryzen 7 2700X (16 logical CPUs, 62 GiB RAM), Linux `x86_64`, `Homebrew clang/LLVM 23.1.8`  
**Stone Compiler:** **100% Pure Self-Hosted Stone `0.2.0`** ([compiler-stone/](file:///home/bazzite/.t3/projects/stone/compiler-stone/main.stone), **`0` `.rs` files, `0` `Cargo.toml`, `0` Rust on disk or `PATH`**, `2.86 MB` stripped binary, 3-way bit-for-bit LLVM 23 IR fixed point `seed.ll == stage2.ll == stage3.ll`, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`)  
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
| **Stripped Compiler Binary** | **2.86 MB** (`0` Rust files) | Clang/LLVM | 45.0 MB (`15.7×` larger) | — |

---

## 2. Full Compiler Feature Comparison — Pure-Stone `0.2.0` vs. Blood `0.0.20`

| Dimension | **Stone `0.2.0` (100% Pure Self-Hosted)** | `blood 0.0.20` |
|---|---|---|
| **Compiler Language & Independence** | **100% Stone (`0` `.rs`, `0` `Cargo.toml`, 3-way fixed point `seed.ll == stage2.ll == stage3.ll`)** | 100% Blood |
| **Primary Native Backend** | **Direct Stone AST → LLVM 23 IR** (zero C11 for Stone code; exe, `.so`, `.a`, auto C11/C++20 `.h`, `< 1 KB` Wasm32) | Direct Blood → LLVM IR |
| **Zero-LLVM Direct Machine-Code Backends** | **Both x86-64 (Linux ELF64, Win11 PE32+ w/ `VirtualAlloc`, macOS Mach-O) AND ARM64 (`aarch64` Linux ELF64 live-verified via `qemu-aarch64-static`, Apple Silicon Mach-O SHA-256 signed)** — IEEE-754 `f64` (SSE2 / ARMv8 FP), structs, dynamic `Vec<i64>` (`mmap`/`VirtualAlloc`, OOB exit `101`), `const`, `if`-expr, `match`, `mut`, `>6`/`>8` args, Demonstratio proof-elided div | Native x64 & ARM64 dev backends |
| **Algebraic Effects & C FFI** | **Both capability effects (`office`/`steward`/`entrust`/`@sanctuary` incl. virtual-root `MemFs` & `FixedClock`) AND resumable 0-shot, single-shot & true multi-shot `resume(...)` algebraic effect handlers (`effect`/`perform`/`handle ... with`) + first-class `extern "C" { fn ... }` FFI** | Algebraic effect handlers & C FFI |
| **Static Proofs & Formal Model Checking** | **Built-in Demonstratio prover (div-by-zero rejection + LLVM/x64/ARM64 check elision) + built-in exhaustive BFS `verify` model checker (`4/4` `stone-kicad` models = 872 states)** | External tools only |
| **Built-In Post-Quantum Crypto & Zstd** | **ML-KEM-768, WOTS+, hardware AES-NI AES-256-GCM, live PQ-TLS 1.3 (`example.com` 200 / `cloudflare.com` 301), RFC 8878 Zstd (`55/55` bidirectional `zstd` CLI interop)** (`0` OpenSSL, `0` `libzstd`) | Stdlib / external bindings |
| **Full Native Toolchain** | `build`, `run`, `test` (unit + `Tape` property tests), `check` (`1.5 ms` cache), `verify`, `fmt`, `lint`, `lsp` | `build`, `run`, `test`, `check`, `fmt`, `lint`, `lsp` |
| **Oracle Parity & Scorecard** | **16/16 default Oracle Parity + 12/12 exact `--all-rules` parity (`451/451` T3 DRC, `595/595` T4 ERC) + `65/65` `canon/`+`pkg/` + `100.00 / 100.00` hillclimb + ASan/LSan/UBSan clean** | Production compiler |
