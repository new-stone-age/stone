<div align="center">

<img src="assets/icon.svg" width="96" height="96" alt="Stone">

# Stone

**Systems software built to last. Carved in Stone.**

A memory-safe, statically verified, Post-Quantum, 100% pure self-hosted systems programming language (`0` Rust files, `0` Cargo files, `0` C11 emitted for Stone code). Stone compiles directly to LLVM 23 IR (native executables, `.so`/`.dylib`/`.dll`, `.a`, auto C11/C++20 headers, and `201–282 B` WebAssembly `wasm32`) and ships **5 live-verified zero-LLVM direct machine-code backends** for Linux (`x86_64` and `ARM64`), Windows 11 (`x86_64`), and macOS (`x86_64` and Apple Silicon `ARM64`) with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode required. Ships with resumable algebraic effect handlers, first-class `extern "C"` FFI, self-contained Post-Quantum Cryptography (ML-KEM-768, WOTS+/XMSS, hardware AES-NI, live PQ-TLS 1.3, RFC 8878 Zstandard), 5 Standard Canon modules, 60 first-party packages, 3 native suites, the Petra 2D/2.5D/3D engine, and a 14-module KiCad 10 headless CLI/FFI port.

<img src="promo/stone_launch_hero.png" alt="Stone 0.2.0 — Systems software built to last" width="760">

</div>

---

## Core Architecture and Verified Capabilities

Stone pairs compile-time CFG ownership without lifetime annotations, capability offices and resumable algebraic effect handlers, static contract proving (`Demonstratio`), deterministic RC-1 + scope-drop memory management (with a 64 MiB tracing cycle fallback), and self-contained cryptography in one self-hosted toolchain. Inside the language, Stone uses classical stewardship and logic terms (`covenant`, `office`, `steward`, `entrust`, `@sanctuary`, `canon`, `Demonstratio`) for traits, capabilities, memory ownership, purity, and static verification. See [`SECURITY.md`](SECURITY.md) for security boundaries, sanitizer results, and cryptographic audit status.

| Subsystem | Verified Capability (`ModularDevLabs/stone` v0.2.0) |
|---|---|
| **Zero-Rust 100% Pure Self-Hosting** | Stone's one and only compiler lives in [`compiler-stone/`](compiler-stone/README.md) (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`), written 100% in Stone (`0` `.rs` files, `0` `Cargo.toml`, `0` `Cargo.lock`). Bootstraps from `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gzipped, `16,395,634 B` uncompressed, `814` functions) plus `runtime/stone_rt.c` (`654 KB` C11 OS/crypto runtime library; zero C11 emitted for Stone code) to a 3-way bit-for-bit LLVM 23 IR fixed point (`seed.ll == stage2.ll == stage3.ll`, `0 B` diff, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`). Stripped compiler binary: **`2.86 MB`** (`2,999,800 B`, `15.7×` smaller than `blood 0.0.20`). |
| **5 Live-Verified Zero-LLVM Targets (`env -i`)** | Direct machine-code emission with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode, supporting `const`, `if`-expr, `match`, `mut`, `>6`/`>8` stack args, IEEE-754 `f64` (SSE2 / ARMv8 scalar FP), structs, dynamic `Vec<i64>` (`mmap` / `VirtualAlloc` IAT) with OOB trap (`EXIT=101`), and zero-libc `Stdio.println(f64)`:<br>• **Linux `x86_64` ELF64**: `1,598 B` `native_hello` / `2,081 B` full (`f64`+struct+`Vec`), live `EXIT=0` / OOB `101`<br>• **Linux `ARM64` (`aarch64`) ELF64**: `2,920 B`, live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes, `EXIT=0` / OOB `101`<br>• **Windows 11 `x86_64` PE32+ `.exe`**: `2,560 B` `native_hello` / `3,072 B` full w/ `VirtualAlloc`, live on Windows 11 Home Build 26300 (`EXIT=0` / OOB `101`)<br>• **macOS `x86_64` Mach-O**: `4,244 B`, live on macOS 26.7.4 (`25G429`) + Apple `codesign --verify --verbose=4` (`valid on disk`, `EXIT=0` / OOB `101`)<br>• **Apple Silicon `ARM64` Mach-O**: `16,628 B`, Apple `codesign --verify --verbose=4` on macOS 26.7.4 (`valid on disk`, `4/4` SHA-256 slots, `0` invalid opcodes). |
| **Ownership, Effects & `extern "C"` FFI** | Compile-time CFG ownership, view, partial-move, NLL, and linear-type verification with zero lifetime annotations; resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect` / `perform` / `handle ... with { ... resume(...) }`); capability offices and stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`); first-class `extern "C" { fn ... }` FFI with `@sanctuary` purity enforcement. |
| **Static Proofs (`Demonstratio`) & `verify`** | Built-in static contract prover discharging div-by-zero and contract obligations with check elision across LLVM 23, direct x86-64, and direct ARM64 (unproven paths keep deterministic runtime traps). Built-in exhaustive BFS `verify` model checker that fails closed as `INCONCLUSIVE` if truncated. |
| **14-Module KiCad 10 Clean Sweep** | Headless CLI/FFI engine ([`ports/stone-kicad/`](ports/stone-kicad/src/main.stone), not KiCad's wxWidgets/OpenGL desktop GUI): PCB DRC, Sch ERC, Copper Zones (`zones.stone`), `.kicad_dru` custom rules DSL (`dru.stone`), 3D STEP AP214 (`17.84 ms`) & VRML 2.0 (`17.89 ms`) (`export3d.stone`), `.kicad_sym`/`.kicad_mod` library loader (`lib.stone`), Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full). **16/16** default Oracle Parity + **12/12** exact rule-for-rule `--all-rules` parity (`451/451` T3 DRC in **`81.97 ms`** vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms`; `595/595` T4 ERC in **`11.10 ms`** vs C++20 `20.01 ms` / Blood `58.76 ms`), **`46.68 MB`** peak RSS, `965 KB` stripped CLI / `378 KB` `.so`, ASan+LSan+UBSan clean (`0` errors, `0` leaks). Full report: [`docs/KICAD_BENCHMARK_RESULTS.md`](docs/KICAD_BENCHMARK_RESULTS.md). |
| **Post-Quantum Crypto, TLS 1.3 & Zstd** | Zero OpenSSL, zero `libzstd` (`libc` + `libm` only): x86-64 AES-NI (`998.43 MiB/s`), NIST FIPS 203 ML-KEM-768, WOTS+/XMSS, NIST FIPS 202 SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), and `55/55` bidirectional RFC 8878 `zstd` CLI interop (`-1`..`-19`). ASan+LSan+UBSan clean across `runtime/stone_rt.c`, the compiler driver, and all 14 KiCad modules. Independent third-party human cryptographic audit pending ([`SECURITY.md`](SECURITY.md)). |
| **Deterministic Memory & Tooling** | Deterministic RC-1 + scope drops with 64 MiB cycle fallback (`2.42 MB` peak RSS, measured `0` GC sweeps across 200k churn). OS-CSPRNG-seeded 128-bit keyed SipHash-1-3 `Map`/`Set` by default. Content-hashed incremental `stone check` cache (`1.5 ms`), `201–282 B` WebAssembly `wasm32`, `stone fmt`, `stone lint`, and JSON-RPC 2.0 `stone lsp`. |
| **Verification Gates & Ecosystem** | `sh bootstrap/build-standalone.sh` (90s, 3-way fixed point), `bash compiler-stone/bootstrap.sh` (`8/8` stages), `python3 bench/hillclimb.py` (**`100.00 / 100.00`**), **`65/65`** `canon/` (5) + `pkg/` (60) modules passing `stone test` (`0` failures), plus 6 `tests/stone/` pure-Stone regression suites (`core_language`, `algebraic_effects`, `crypto_tls_zstd`, `memory_and_perf`, `verify_models`, `extern_c_ffi`), 3 native suites, and the Petra 2D/2.5D/3D engine. |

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

---

## Quick Start (Zero Rust, Zero Cargo)

### 1. Bootstrap the Pure-Stone Compiler (Linux, macOS, and Windows 11)

Build and fixed-point verify Stone's compiler (`bootstrap/bin/stone`) directly from the LLVM 23 IR seed (`bootstrap/stonec_seed.ll.gz`) and standalone runtime library (`runtime/stone_rt.c`). No Rust or Cargo is needed on `PATH`:

```sh
# Linux / macOS (90s, proves seed.ll == stage2.ll == stage3.ll with 0 B diff):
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
./bootstrap/bin/stone verify tests/stone/verify_models.stone
bash compiler-stone/bootstrap.sh        # 8/8 stages (fixed point, tests, WASM, x64+ARM64, stone-kicad)
python3 bench/hillclimb.py              # 100.00 / 100.00 pure-Stone scorecard
./bootstrap/bin/stone build --release --no-cycle-gc ports/stone-kicad/src/main.stone -o stone-kicad
```

### 3. Direct Zero-LLVM Machine-Code Executables (5 Targets, `env -i`)

Emit runnable native binaries for Linux, Windows 11, and macOS across `x86_64` and `ARM64` under an empty environment (`env -i`, zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode):

```sh
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone native_hello            # Linux x86_64 ELF64 (1,598 B)
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone native_hello_arm64      # Linux ARM64 ELF64 (2,920 B)
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone native_hello.exe        # Windows 11 x86_64 PE32+ (2,560 B)
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone native_hello_mac        # macOS x86_64 Mach-O (4,244 B, signed)
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone native_hello_arm64_mac  # macOS ARM64 Mach-O (16,628 B, signed)
```

---

## 60 First-Party Packages (`pkg/`) + 5 Standard Canon Modules (`canon/`)

All **65/65** `canon/` (5) and `pkg/` (60) modules pass `stone test` with **0 failures** under the pure-Stone compiler, alongside the 6 regression suites in `tests/stone/`.

| Domain | Modules |
|---|---|
| **Standard Canon (`canon/`)** | `math`, `liturgy` (Gregorian Computus, 12 movable feasts, Divine Office), `text`, `collections`, `verify` |
| **Databases & Columnar** | `sql`, `kv` (LSM+WAL), `pg` (PostgreSQL v3 wire), `redis` (RESP2/3), `arrow`, `parquet` (Parquet-style `PAR1`), `cache` (LRU+TTL `verify`), `bitmap` (Roaring), `trie` (Radix), `sketch` (Bloom/HLL/Count-Min), `graph` (Dijkstra/Kahn) |
| **Protocols & Telemetry** | `http`, `tls` (PQ-TLS 1.3 `ML-KEM-768+AES-256-GCM-SHA3-256` + `verify`), `quic` (RFC 9000 v1 + `verify`), `grpc`, `proto` (Protobuf v3), `jsonrpc` (2.0), `jwt` (jwt.io HS256 exact), `ratelimit` (`verify`), `otel` (W3C TraceContext), `metrics` |
| **GPU, UI, Media & Audio** | `gpu` (WebGPU-style 3D rasterizer + `verify`), `shader` (WGSL + Khronos `0x07230203` SPIR-V binary emitter), `ui` (Elm-style declarative UI), `image` (PNG/BMP/PPM/TGA + filters), `audio` (WAV/Biquad/Reverb DSP), `svg`, `tui`, `ansi`, `color` (WCAG 2.1 + Liturgical Palette), `noise` (Perlin/fBm/Worley) |
| **Archives, Formats & Docs** | `compress` (CRC32/Adler32/LZ77/RFC 1950 stored-block Zlib + LZSS/STZ2), `lz4`, `zip` (PKZIP), `tar` (USTAR), `cbor` (RFC 8949), `msgpack`, `toml`, `yaml`, `csv` (RFC 4180), `xml`, `semver`, `pdf` (`%PDF-1.4` + exact xref), `md` (CommonMark), `mermaid` (SVG), `git` (FIPS 180-4 SHA-1 + `git hash-object` parity), `syntax` (5-language highlighter) |
| **Post-Quantum Crypto, Math & Ops** | `pqc` (pure-Stone NIST FIPS 202/203 ML-KEM-768 + 4-leaf 67-chain XMSS), `crypto` (NIST SHA3-256/SHAKE-256/SHA-256/HMAC/Merkle + constant-time AES-256-GCM), `regex` (ReDoS-free Thompson NFA), `diff` (Unified Diff), `fuzzy`, `decimal` (`0.1+0.2==0.3`), `rational`, `blas` (GEMM/LU/Cholesky), `kmeans`, `time` (RFC 3339), `schedule` (5-field Cron), `log`, `pool` (`verify`) |

---

## Pure-Stone Multi-Backend Compiler (`compiler-stone/`)

[`compiler-stone/`](compiler-stone/README.md) (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`) is written 100% in Stone with zero Rust files and zero C11 emitted for Stone code:

- **3-Way Pure LLVM 23 Fixed Point**: `seed.ll == stage2.ll == stage3.ll` (`0 B` diff, `16,395,634 B`, `814` functions, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`), producing a `2.86 MB` (`2,999,800 B`) stripped binary.
- **Algebraic Effect Handlers, Capability Stewards & `extern "C"` FFI**: Supports 0-shot, single-shot, and true multi-shot `resume(...)` delimited continuations (`effect`/`perform`/`handle ... with`), virtual-root `MemFs` and nested `FixedClock` stewards, and direct `extern "C" { fn ... }` C-ABI FFI with `@sanctuary` purity checks.
- **Direct LLVM 23 Native & WebAssembly (`stone build`)**: Emits native executables, shared `.so`/`.dylib`/`.dll`, static `.a` archives, auto-generated C11/C++20 `.h` headers, and `201–282 B` valid `\0asm` `wasm32` modules. Links against `runtime/stone_rt.c` (`654 KB` C11 OS/crypto runtime library).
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
- **Flagship Website:** [`site/index.html`](site/index.html) · [`site/llms.txt`](site/llms.txt)
- **45-Second Launch Commercial (1080p HD):** [`promo/stone_commercial.mp4`](promo/stone_commercial.mp4)
- **Go-To-Market Media Kit:** [`promo/media-kit/README.md`](promo/media-kit/README.md) · [`promo/LAUNCH_KIT.md`](promo/LAUNCH_KIT.md)

## License

MIT License. See [`LICENSE`](LICENSE).
