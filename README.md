<div align="center">

<img src="assets/icon.svg" width="96" height="96" alt="Stone">

# Stone

**Welcome to the New Stone Age.** *Systems software built to last. Carved in Stone.*

A memory-safe, statically verified, Post-Quantum, 100% pure self-hosted systems programming language (`0` `.rs`, `0` `.c`, `0` `.h`, `0` Cargo files in compiler, runtime, or bootstrap). Stone compiles directly to LLVM 23 IR (native executables, `.so`/`.dylib`/`.dll`, `.a`, auto C11/C++20 headers, and `201 B` WebAssembly `wasm32`) and ships **5 live-verified zero-LLVM direct machine-code backends** for Linux (`x86_64` and `ARM64`), Windows 11 (`x86_64`), and macOS (`x86_64` and Apple Silicon `ARM64`) with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode required. Ships with resumable algebraic effect handlers, first-class `extern "C"` FFI, self-contained pure-Stone Post-Quantum Cryptography (ML-KEM-768, WOTS+/XMSS, hardware AES-NI + 4-way Karatsuba PCLMULQDQ, live PQ-TLS 1.3, RFC 8878 Zstandard), 5 Standard Canon modules, 61 first-party packages (including reusable glTF 2.0 PBR 3D engine `pkg/engine3d`), 3 native suites, the SOLSTICE 3D showcase, and a KiCad 10 CLI/FFI + Native OpenGL 3.3 GUI port.

<img src="promo/media-kit/stone_og_card_1200x630.png" alt="Stone 0.2.0 — Welcome to the New Stone Age" width="760">

**[Flagship Website (`site/index.html`)](site/index.html)** · **[Getting Started](site/getting-started.html)** · **[45s Launch Film](site/media/stone_commercial.mp4)** · **[Play SOLSTICE 3D](site/solstice/index.html)** · **[Security Policy](SECURITY.md)**

</div>

---

## Core Architecture and Verified Capabilities

Stone pairs compile-time CFG ownership without lifetime annotations, capability offices and resumable algebraic effect handlers, static contract proving (`Demonstratio`), deterministic RC-1 + scope-drop memory management (with a 64 MiB tracing cycle fallback), and self-contained cryptography in one self-hosted toolchain. Inside the language, Stone uses classical stewardship and logic terms (`covenant`, `office`, `steward`, `entrust`, `@sanctuary`, `canon`, `Demonstratio`) for traits, capabilities, memory ownership, purity, and static verification. See [`SECURITY.md`](SECURITY.md) for security boundaries, sanitizer results, and cryptographic audit status.

| Subsystem | Verified Capability (`ModularDevLabs/stone` v0.2.0) |
|---|---|
| **Zero-Rust, Zero-C 100% Pure Self-Hosting** | Stone's entire compiler ([`compiler-stone/`](compiler-stone/README.md): 6 modules — `main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`) **AND entire freestanding runtime** (`runtime/`: 14 pure-Stone modules — `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`) are written **100% in Stone** (`0` `.rs`, `0` `.c`, `0` `.h` files in compiler, runtime, or bootstrap). Calls OS `libc`/`libm`/`libpthread` (Linux), `libSystem` (macOS ARM64/x86-64), and UCRT/Kernel32/Advapi32/Winsock2 (Windows 11) directly via `extern "C"` with compile-time `Ptr.target_os()`/`Ptr.target_arch()` branch pruning. Bootstraps from pure LLVM 23 IR seeds (`bootstrap/stonec_seed.ll.gz` + `bootstrap/stone_rt_seed.ll.gz` plus verified macOS ARM64, macOS x86-64, and Windows 11 runtime seeds) to a **DOUBLE 3-way bit-for-bit fixed point** (`seed.ll == stage2.ll == stage3.ll` at `cb40d7b4...` AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` at `3b5393ef...`, `0 B` diff). Stripped compiler binary: **`5.7 MB`** (`7.9×` smaller than `blood 0.0.20` at `45.0 MB`). |
| **5 Live-Verified Zero-LLVM Targets (`env -i`)** | Direct machine-code emission with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode, supporting `const`, `if`-expr, `match`, `mut`, `>6`/`>8` stack args, IEEE-754 `f64` (SSE2 / ARMv8 scalar FP), structs, dynamic `Vec<i64>` (`mmap` / `VirtualAlloc` IAT) with OOB trap (`EXIT=101`), and zero-libc `Stdio.println(f64)`:<br>• **Linux `x86_64` ELF64**: `1,598 B` `native_hello` / `2,081 B` full (`f64`+struct+`Vec`), live `EXIT=0` / OOB `101`<br>• **Linux `ARM64` (`aarch64`) ELF64**: `2,448 B` `native_hello` / `2,920 B` full (`f64`+struct+`Vec`), live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes, `EXIT=0` / OOB `101`<br>• **Windows 11 `x86_64` PE32+ `.exe`**: `2,560 B` `native_hello` / `3,072 B` full w/ `VirtualAlloc`, live on Windows 11 Home Build 26300 (`EXIT=0` / OOB `101`)<br>• **macOS `x86_64` Mach-O**: `4,244 B`, live on macOS 26.7.4 (`25G429`) + Apple `codesign --verify --verbose=4` (`valid on disk`, `EXIT=0` / OOB `101`)<br>• **Apple Silicon `ARM64` Mach-O**: `16,628 B`, Apple `codesign --verify --verbose=4` on macOS 26.7.4 (`valid on disk`, `4/4` SHA-256 slots, `0` invalid opcodes). |
| **Ownership, Effects & `extern "C"` FFI** | Compile-time CFG ownership, view, partial-move, NLL, and linear-type verification with zero lifetime annotations; resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect` / `perform` / `handle ... with { ... resume(...) }`); capability offices and stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`); first-class `extern "C" { fn ... }` FFI with `ptr`, zero-copy `Bytes.as_ptr()`/`push_f32x8`/`read_i64_le`, `--link`, and `@sanctuary` purity enforcement. |
| **Static Proofs (`Demonstratio`) & `verify`** | Built-in static contract prover discharging div-by-zero and contract obligations with check elision across LLVM 23, direct x86-64, and direct ARM64 (unproven paths keep deterministic runtime traps). Built-in exhaustive BFS `verify` model checker that fails closed as `INCONCLUSIVE` if truncated. |
| **14-Module KiCad 10 Clean Sweep** | Headless CLI/FFI engine ([`ports/stone-kicad/`](ports/stone-kicad/src/main.stone), not KiCad's wxWidgets/OpenGL desktop GUI): PCB DRC, Sch ERC, Copper Zones (`zones.stone`), `.kicad_dru` custom rules DSL (`dru.stone`), 3D STEP AP214 (`17.84 ms`) & VRML 2.0 (`17.89 ms`) (`export3d.stone`), `.kicad_sym`/`.kicad_mod` library loader (`lib.stone`), Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full). **16/16** default Oracle Parity + **12/12** exact rule-for-rule `--all-rules` parity (`451/451` T3 DRC in **`81.97 ms`** vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms`; `595/595` T4 ERC in **`11.10 ms`** vs C++20 `20.01 ms` / Blood `58.76 ms`), **`46.68 MB`** peak RSS, `965 KB` stripped CLI / `378 KB` `.so`, ASan+LSan+UBSan clean (`0` errors, `0` leaks). Full report: [`docs/KICAD_BENCHMARK_RESULTS.md`](docs/KICAD_BENCHMARK_RESULTS.md). |
| **Post-Quantum Crypto, TLS 1.3 & Zstd** | 100% pure Stone (`runtime/crypto.stone` + `runtime/zstd.stone`), zero OpenSSL, zero `libzstd`: inline LLVM 23 x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ intrinsics (`Ptr.cpu_has_aesni()` runtime `cpuid` dispatch + portable software fallback) at **`2,695.44 MiB/s` raw encrypt / `3,246.39 MiB/s` raw decrypt** (256 MiB, `2.7×` faster than the retired C runtime; `307.58 MiB/s` high-level hex-string API), NIST FIPS 202/203/SP 800-38D KATs (SHA3-256, ML-KEM-768, AES-256-GCM), WOTS+/XMSS, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), and `55/55` bidirectional RFC 8878 `zstd` CLI interop (`-1`..`-19`). Not independently audited ([`SECURITY.md`](SECURITY.md)). |
| **Deterministic Memory & Tooling** | Deterministic RC-1 + scope drops with 64 MiB cycle fallback (`2.42 MB` peak RSS, measured `0` GC sweeps across 200k churn; `--no-cycle-gc` CLI flag wired natively into `@main` via `stone_ll_set_no_cycle_gc(true)`). OS-CSPRNG-seeded 128-bit keyed SipHash-1-3 `Map`/`Set` by default. Content-hashed incremental `stone check` cache (`1.9 ms`), `201 B` WebAssembly `wasm32`, `stone fmt`, `stone lint`, and JSON-RPC 2.0 `stone lsp`. |
| **Verification Gates & Ecosystem** | `sh bootstrap/build-standalone.sh` (DOUBLE 3-way fixed point, `0 B` diff), `bash compiler-stone/bootstrap.sh` (`8/8` stages), `python3 bench/hillclimb.py` (**`100.00 / 100.00`**), **`66/66`** `canon/` (5) + `pkg/` (61, including `pkg/engine3d`) modules passing `stone test` (`0` failures), **`9/9`** `tests/stone/*.stone` pure-Stone suites (`47/47` tests + `3/3` BFS `verify` models, including `audit_regressions.stone`, `freestanding_ptr.stone`, and `simd_bitops_inline.stone`), 3 native suites, SOLSTICE 3D, and the Petra 2D/2.5D/3D engine. |

---

## KiCad 10 Headless Engine Benchmark (`ports/stone-kicad/`)

`ports/stone-kicad/` is a 14-module pure-Stone headless CLI and FFI engine for KiCad 10 PCB/schematic analysis and manufacturing export (it replaces batch analysis and export workloads, not KiCad's wxWidgets/OpenGL desktop GUI). Compiled directly to native machine code by Stone's pure LLVM 23 compiler, it beats the `-O3` C++20 reference, Blood `10.99`, and `kicad-cli 10.0.9` across every benchmarked workload while holding `46.68 MB` peak RSS and zero sanitizer findings.

<div align="center">
<img src="promo/stone_kicad_benchmark_card.png" alt="Stone-KiCad 10 Pure-Stone Benchmark Comparison" width="760">
</div>

| Workload | `stone-kicad` (Pure-Stone) | `cpp-kicad-ref` (`-O3`) | `blood-kicad-cli` (`10.99`) | `kicad-cli` (`10.0.9`) | Parity / Output |
|---|---:|---:|---:|---:|---|
| **T3 DRC 16T (100k segs, `--all-rules`)** | **81.97 ms** (`76.94 ms` default) | 160.59 ms | 503.63 ms | 6,194.36 ms | **451/451** exact rule-for-rule |
| **T4 ERC (20 sheets, `--all-rules`)** | **11.10 ms** (`10.29 ms` default) | 20.01 ms | 58.76 ms | 1,089.13 ms | **595/595** exact rule-for-rule |
| **T2 RS-274X Gerbers (+ zones)** | **20.50 ms** | 27.37 ms | 163.07 ms | 972.04 ms | Full Gerber output |
| **T2 Excellon Drill** | **16.77 ms** | 29.94 ms | 53.00 ms | 758.55 ms | Full drill export |
| **T2 SVG 1.1 (+ zones)** | **14.98 ms** (3-layer) / **17.33 ms** (full) | 41.03 ms | 40.14 ms | 874.13 ms | Full vector export |
| **T2 3D STEP AP214 / VRML 2.0** | **17.84 ms** STEP / **17.89 ms** VRML | — | — | — | ISO 10303-21 AP214 & VRML 2.0 |
| **T3 Peak RSS / Stripped Size** | **46.68 MB** · `965 KB` CLI / `378 KB` `.so` | 141.99 MB · `263 KB` | 286.26 MB · `30.05 MB` | 784.64 MB | ASan+LSan+UBSan clean |

See [`docs/KICAD_BENCHMARK_RESULTS.md`](docs/KICAD_BENCHMARK_RESULTS.md) for methodology, warm parse throughput (`322.2 MB/s`), and full 16/16 default + 12/12 `--all-rules` parity tables.

### Native OpenGL 3.3 Desktop GUI (`stone-kicad-gui`)

[`ports/stone-kicad/src/gl.stone`](ports/stone-kicad/src/gl.stone) + [`ports/stone-kicad/src/gui.stone`](ports/stone-kicad/src/gui.stone) (`973 KB` stripped) call `/usr/lib64/libglfw.so.3` and `/usr/lib64/libGL.so.1` directly via Stone's `extern "C"` FFI (`0` C wrappers, `0` wxWidgets). It renders 100k-track analytic SDF copper traces, drilled pads/vias, hatched copper zones, 3D Phong-lit PCB + extruded IC packages, 20-sheet schematics, and live 16-thread DRC/ERC overlays. On `t3_large.kicad_pcb` (100,000 tracks) over the same Mesa 26.3.1 OpenGL backend, `stone-kicad-gui` opens, parses, runs all 451 DRC rules, and renders its first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs. KiCad 10.0.9 `pcbnew` taking **`4.20 s`** and **`451.0 MB` RSS** without running DRC (`12.9×` faster open-to-first-frame).

| **2D 100k-Track PCB + Live DRC** | **3D Phong-Lit PCB + ICs** | **20-Sheet Schematic + Live ERC** |
| :---: | :---: | :---: |
| ![stone-kicad-gui 2D 100k tracks](assets/showcase/kicad_gui_t3_2d.png) | ![stone-kicad-gui 3D PCB](assets/showcase/kicad_gui_t2_3d.png) | ![stone-kicad-gui Schematic ERC](assets/showcase/kicad_gui_t4_sch.png) |

### SOLSTICE 3D — Pure-Stone 3D Engine & Blender glTF 2.0 PBR Showcase (`opus/stone-age-3d/`)

[`opus/stone-age-3d/`](opus/stone-age-3d/README.md) is Stone's playable 3D Stone Age world written **100% in Stone (`0 .c`, `0 .h`, `0 .rs`)**:
- **Pure-Stone glTF 2.0 (`.glb`) + PNG + JPEG PBR Asset Pipeline**: Loads 8 original sculpted Blender 5.2.0 LTS `.glb` assets (`8.72 MB`, `72,606` triangles, `24` embedded PBR maps: `baseColor`, `normalMap`, `metallicRoughness`, `emissive`) via pure-Stone `src/{gltf,gltf_gpu,png,jpeg}.stone` with zero C asset libraries, plus a reproducible Blender generator ([`assets_src/build_blender_assets.py`](opus/stone-age-3d/assets_src/build_blender_assets.py)).
- **Native OpenGL 3.3 Core + GLFW3 desktop executable**: Direct `extern "C"` linkage to `libglfw` and `libGL` featuring HDR rendering, SSAO, directional and firelight shadows, reflected glacial water, emerald-violet Northern Aurora, atmospheric lighting, animated woolly mammoths & stags, and interactive village construction.
- **Playable offline Browser Edition ([`opus/stone-age-3d/web/index.html`](opus/stone-age-3d/web/index.html))**: Driven by a **`16,726 B` zero-import `wasm32` kernel** (`stone build --release --emit wasm src/wasm_sim.stone`) + WebGL2 renderer with all 8 Blender models.
- **Formally checked**: `stone verify` proves `solstice_tribe_safety` across **`1,560` reachable states (`0` violations)** alongside **`116` `Demonstratio` static proofs** and **`21/21` passing unit tests**.

| **Aurora Night (OpenGL 3.3 · HDR + SSAO)** | **Ember Dusk (OpenGL 3.3 · HDR + SSAO)** | **Solstice Day (OpenGL 3.3 · HDR + SSAO)** |
| :---: | :---: | :---: |
| ![SOLSTICE 3D Aurora Night](assets/showcase/solstice3d_night.png) | ![SOLSTICE 3D Ember Dusk](assets/showcase/solstice3d_dusk.png) | ![SOLSTICE 3D Solstice Day](assets/showcase/solstice3d_day.png) |

| **Woolly Mammoth (Blender `.glb` PBR)** | **Solstice Sanctuary (Blender `.glb` PBR)** | **Firelit Camp (HDR + Fire Shadows)** |
| :---: | :---: | :---: |
| ![SOLSTICE 3D Woolly Mammoth](assets/showcase/solstice3d_mammoth.png) | ![SOLSTICE 3D Sanctuary](assets/showcase/solstice3d_sanctuary.png) | ![SOLSTICE 3D Firelit Camp](assets/showcase/solstice3d_camp.png) |

### One Billion Row Challenge (`bench/1brc/`)

[`bench/1brc/stone_1brc.stone`](bench/1brc/stone_1brc.stone) ([report](bench/1brc/README.md)) — live re-verified on the 100% pure-Stone zero-C runtime — processes **1,000,000,000 rows (`13.80 GB`, 413 official UTF-8 stations)** in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`) across 16 threads using portable LLVM `<32 x i8>` SIMD + 16-byte `PodVec<Slot>` + parallel `madvise(MADV_DONTNEED)` (`0` C wrappers, **`361 KiB`** stripped binary, `2,986 MB` median peak RSS, `12.95 s` user CPU) — **#1 overall**: **`1.77×` faster than original AVX2 C++20 (`1.787 s`)**, **`1.78×` faster than original AVX2 Rust (`1.799 s`)**, **`1.15×` faster than strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`)**, **`1.51×` faster than strict-parity AVX2 Rust (`1.526 s`)**, and **`12.7×` faster than DuckDB 2.0.1 (`12.789 s`)**, with **5/5 exact bit-for-bit SHA-256 identity** (`4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`).

---

## Quick Start (Zero Rust, Zero C, Zero Cargo)

> **New to Stone?** Follow the 10-minute copy-paste walkthrough in **[`site/getting-started.html`](site/getting-started.html)** or **[`docs/GETTING_STARTED.md`](docs/GETTING_STARTED.md)** (running `.stone` files vs building standalone native apps, `sh bootstrap/install.sh [--desktop]`, Hello World, ownership, `Demonstratio` proofs, typed `try`/`catch`, `MemFs`/`FixedClock`/custom capability offices, multi-shot algebraic effects, `verify`, and CLI cheat sheet).

### 1. Bootstrap the Pure-Stone Compiler (Linux, macOS, and Windows 11)

Build and fixed-point verify Stone's compiler (`bootstrap/bin/stone`, `5.7 MB` stripped) and 14-module pure-Stone freestanding runtime (`runtime/*.stone`) directly from the LLVM 23 IR seeds (`bootstrap/stonec_seed.ll.gz` + OS runtime seeds: `stone_rt_seed.ll.gz`, `stone_rt_seed_macos_arm64.ll.gz`, `stone_rt_seed_macos_x64.ll.gz`, `stone_rt_seed_windows.ll.gz`). Zero `.rs`, zero `.c`, and zero `.h` files in compiler, runtime, or bootstrap:

```sh
# Linux / macOS (proves DOUBLE 3-way fixed point: seed.ll == stage2.ll == stage3.ll AND rt_seed.ll == stage2_rt.ll == stage3_rt.ll, 0 B diff):
git clone https://github.com/ModularDevLabs/stone && cd stone
sh bootstrap/build-standalone.sh

# Windows 11 PowerShell:
.\bootstrap\build-standalone.ps1
```

### 2. Run Pure-Stone Verification Gates, Tests, and Benchmarks

```sh
./bootstrap/bin/stone test tests/stone/core_language.stone
./bootstrap/bin/stone test tests/stone/algebraic_effects.stone
./bootstrap/bin/stone test tests/stone/crypto_tls_zstd.stone
./bootstrap/bin/stone test tests/stone/memory_and_perf.stone
./bootstrap/bin/stone test tests/stone/extern_c_ffi.stone
./bootstrap/bin/stone test tests/stone/freestanding_ptr.stone
./bootstrap/bin/stone test tests/stone/simd_bitops_inline.stone
./bootstrap/bin/stone test tests/stone/audit_regressions.stone
./bootstrap/bin/stone verify tests/stone/verify_models.stone
bash compiler-stone/bootstrap.sh        # 8/8 stages (fixed point, tests, WASM, x64+ARM64, stone-kicad)
python3 bench/hillclimb.py              # 100.00 / 100.00 pure-Stone scorecard (201 B wasm32, 1.9 ms check)
./bootstrap/bin/stone build --release --no-cycle-gc ports/stone-kicad/src/main.stone -o stone-kicad
```

### 3. Direct Zero-LLVM Machine-Code Executables (5 Targets, `env -i`)

Emit runnable native binaries for Linux, Windows 11, and macOS across `x86_64` and `ARM64` under an empty environment (`env -i`, zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode):

```sh
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone native_hello            # Linux x86_64 ELF64 (1,598 B)
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone native_hello_arm64      # Linux ARM64 ELF64 (2,448 B; 2,920 B full)
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone native_hello.exe        # Windows 11 x86_64 PE32+ (2,560 B)
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone native_hello_mac        # macOS x86_64 Mach-O (4,244 B, signed)
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone native_hello_arm64_mac  # macOS ARM64 Mach-O (16,628 B, signed)
```

---

## 61 First-Party Packages (`pkg/`) + 5 Standard Canon Modules (`canon/`)

All **66/66** `canon/` (5) and `pkg/` (61) modules pass `stone test` with **0 failures** under the pure-Stone compiler, alongside all **9/9** regression suites in `tests/stone/` (`47/47` tests + `3/3` BFS `verify` models).

| Domain | Modules |
|---|---|
| **Standard Canon (`canon/`)** | `math`, `liturgy` (Gregorian Computus, 12 movable feasts, Divine Office), `text`, `collections`, `verify` |
| **Databases & Columnar** | `sql`, `kv` (LSM+WAL), `pg` (PostgreSQL v3 wire), `redis` (RESP2/3), `arrow`, `parquet` (Parquet-style `PAR1`), `cache` (LRU+TTL `verify`), `bitmap` (Roaring), `trie` (Radix), `sketch` (Bloom/HLL/Count-Min), `graph` (Dijkstra/Kahn) |
| **Protocols & Telemetry** | `http`, `tls` (PQ-TLS 1.3 `ML-KEM-768+AES-256-GCM-SHA3-256` + capability offices `CryptoRng`/`TlsSocket` + `TlsAbort` + `verify`), `quic` (RFC 9000 v1 + `verify`), `grpc`, `proto` (Protobuf v3), `jsonrpc` (2.0), `jwt` (jwt.io HS256 exact), `ratelimit` (`verify`), `otel` (W3C TraceContext), `metrics` |
| **3D, GPU, UI, Media & Audio** | `engine3d` (reusable pure-Stone glTF 2.0 `.glb` PBR loader, frustum culling, ray-AABB & sphere physics), `gpu` (WebGPU-style 3D rasterizer + `verify`), `shader` (WGSL + Khronos `0x07230203` SPIR-V binary emitter), `ui` (Elm-style declarative UI), `image` (PNG/BMP/PPM/TGA + filters), `audio` (WAV/Biquad/Reverb DSP), `svg`, `tui`, `ansi`, `color` (WCAG 2.1 + Liturgical Palette), `noise` (Perlin/fBm/Worley) |
| **Archives, Formats & Docs** | `compress` (CRC32/Adler32/LZ77/RFC 1950 stored-block Zlib + LZSS/STZ2), `lz4`, `zip` (PKZIP), `tar` (USTAR), `cbor` (RFC 8949), `msgpack`, `toml`, `yaml`, `csv` (RFC 4180), `xml`, `semver`, `pdf` (`%PDF-1.4` + exact xref), `md` (CommonMark), `mermaid` (SVG), `git` (FIPS 180-4 SHA-1 + `git hash-object` parity), `syntax` (5-language highlighter) |
| **Post-Quantum Crypto, Math & Ops** | `pqc` (pure-Stone NIST FIPS 202/203 ML-KEM-768 + 4-leaf 67-chain XMSS), `crypto` (NIST SHA3-256/SHAKE-256/SHA-256/HMAC/Merkle + constant-time AES-256-GCM), `regex` (ReDoS-free Thompson NFA), `diff` (Unified Diff), `fuzzy`, `decimal` (`0.1+0.2==0.3`), `rational`, `blas` (GEMM/LU/Cholesky), `kmeans`, `time` (RFC 3339), `schedule` (5-field Cron), `log`, `pool` (`verify`) |

---

## Pure-Stone Multi-Backend Compiler (`compiler-stone/`) & Runtime (`runtime/`)

[`compiler-stone/`](compiler-stone/README.md) (6 modules: `main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`) and `runtime/` (14 freestanding modules: `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`) are written 100% in Stone with **zero `.rs`, zero `.c`, and zero `.h` files** in compiler, runtime, or bootstrap:

- **DOUBLE 3-Way Pure LLVM 23 Fixed Point + 3-OS Runtime Seeds**: `seed.ll == stage2.ll == stage3.ll` (`0 B` diff, `2.1 MB` gz, `20,332,893 B` raw, `861` functions, SHA-256 `cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1`) AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` (`0 B` diff, `603 KB` gz, `4,255,298 B` raw, `928` functions, SHA-256 `3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e`), plus verified cross-OS runtime seeds for macOS ARM64 (`stone_rt_seed_macos_arm64.ll.gz`, `598 KB` gz, `63` clean `libSystem` imports), macOS x86-64 (`stone_rt_seed_macos_x64.ll.gz`, `603 KB` gz, `62` clean `libSystem` + `$INODE64` imports), and Windows 11 (`stone_rt_seed_windows.ll.gz`, `608 KB` gz, `71` clean UCRT/Kernel32/Advapi32/Winsock2 imports, `0` POSIX leaks).
- **Algebraic Effect Handlers, Capability Stewards & `extern "C"` FFI**: Supports 0-shot, single-shot, and true multi-shot `resume(...)` delimited continuations (`effect`/`perform`/`handle ... with`), virtual-root `MemFs` and nested `FixedClock` stewards, and direct `extern "C" { fn ... }` C-ABI FFI with `@sanctuary` purity checks.
- **Direct LLVM 23 Native & WebAssembly (`stone build`)**: Emits native executables, shared `.so`/`.dylib`/`.dll`, static `.a` archives, auto-generated C11/C++20 `.h` headers, and `201 B` valid `\0asm` `wasm32` modules. Links against the 100% pure-Stone freestanding runtime (`runtime/rt.stone` -> `runtime/*.stone`, compiled once to cached LLVM bitcode via `--no-runtime`; `--no-cycle-gc` wires natively into `@main` via `stone_ll_set_no_cycle_gc(true)`) and calls OS system libraries directly via `extern "C"` with compile-time `Ptr.target_os()`/`Ptr.target_arch()` branch pruning.
- **Direct Zero-LLVM x86-64 & ARM64 (`emit-elf`, `emit-arm64-elf`, `emit-pe`, `emit-macho`, `emit-arm64-macho`)**: Standalone machine-code executables for Linux x86-64/ARM64, Windows 11 x86-64 (with `VirtualAlloc`), and ad-hoc SHA-256 signed Intel and Apple Silicon macOS Mach-O binaries with IEEE-754 `f64`, structs, and dynamic `Vec<i64>` (`EXIT=101` OOB trap).

---

## Native Graphics, Engine (`engine/petra/`) and Product Suites (`suites/`)

All three renders below come directly from compiled native Stone `-O3` binaries with zero external graphics libraries and measured `0` GC sweeps:

| **3D: Alpine Terrain** ([`examples/petra_showcases.stone`](examples/petra_showcases.stone)) | **2.5D: Sandstone Colonnade** ([`examples/petra_showcases.stone`](examples/petra_showcases.stone)) | **2D: Orbital Mechanics** ([`examples/petra_showcases.stone`](examples/petra_showcases.stone)) |
| :---: | :---: | :---: |
| ![Petra 3D Alpine Terrain](assets/showcase/petra_terrain_3d.png) | ![Petra 2.5D Sandstone Hall](assets/showcase/petra_raycast_25d.png) | ![Petra 2D Orbital Mechanics](assets/showcase/petra_orbital_2d.png) |
| **5,002 triangles** · Z-buffered per-pixel Phong · 640×400 in 415 ms | **640 DDA ray columns** · 4 procedural textures + radar HUD · 40 ms | **4-body RK4 solver** · `dE/E = 0.00275 ppm` · Hohmann transfer · 60 ms |

- **Petra Engine (`engine/petra/`)**: Generational SoA ECS (`verify` checked), 2D physics and rasterizer (`render/raster.stone`), 2.5D DDA raycaster (`render25d/raycast.stone`, 555.6 FPS at 320×200), 3D Z-buffered Phong triangle rasterizer (`render3d/mesh3d.stone`), and WAV DSP synth (`audio/synth.stone`). Also includes a `6,330 B` Stone-compiled WebAssembly 60 FPS interactive engine (`opus/sanctum-playable/`).
- **Native CLI and Storage Suites (`suites/`)**: `suites/cathedral-cli/` (`scribe`, `cantor`, `mason`), `suites/scriptorium/` (`breviary`, `codex`, `vellum` WAL ledger), and `suites/basilica-net/` (`basilica` HTTP/1.1 router and SLO circuit-breaker benchmarked at `42,990 req/sec` at flat `8.5 MB` RSS, tested over live TCP with `curl`).
- **Full-Stack Integration Binary (`opus/cathedral-studio/`)**: Single native `-O3` binary uniting 640×400 3D rasterization, zero-OpenSSL ML-KEM-768 + AES-256-GCM vault and PQ-TLS 1.3 handshake, byte-exact `%PDF-1.4` writer, and an in-memory HTTP/1.1 + Prometheus dispatch loop benchmarked at `187,946 req/sec` (`5.32 us/req`) in `205 ms` total with measured `0` GC sweeps.

## Documentation, Security, and Media Kit

- **Security Policy & Disclosures:** [`SECURITY.md`](SECURITY.md)
- **KiCad 10 Benchmark Report:** [`docs/KICAD_BENCHMARK_RESULTS.md`](docs/KICAD_BENCHMARK_RESULTS.md)
- **Language & Compiler Docs:** [`docs/LANGUAGE_SPEC.md`](docs/LANGUAGE_SPEC.md) · [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) · [`docs/HILL_CLIMB_LOG.md`](docs/HILL_CLIMB_LOG.md)
- **AI Agent Skill, MCP Server & LLM References:** [`SKILL.md`](SKILL.md) · [`AGENTS.md`](AGENTS.md) · [`tools/stone-mcp.py`](tools/stone-mcp.py) · [`site/llms.txt`](site/llms.txt) · [`site/llms-full.txt`](site/llms-full.txt)
- **Flagship Website & Web Guide:** [`site/index.html`](site/index.html) · [`site/getting-started.html`](site/getting-started.html)
- **Contributing & Changelog:** [`CONTRIBUTING.md`](CONTRIBUTING.md) · [`CHANGELOG.md`](CHANGELOG.md)
- **45-Second Launch Commercial (1080p HD):** [`site/media/stone_commercial.mp4`](site/media/stone_commercial.mp4) · [`promo/stone_commercial.mp4`](promo/stone_commercial.mp4)
- **Go-To-Market Media Kit:** [`promo/media-kit/README.md`](promo/media-kit/README.md) · [`promo/LAUNCH_KIT.md`](promo/LAUNCH_KIT.md)

## License

MIT License. See [`LICENSE`](LICENSE).
