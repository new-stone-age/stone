<div align="center">

<img src="assets/icon.svg" width="96" height="96" alt="Stone">

# Stone

**Welcome to the New Stone Age.** *Systems software built to last. Carved in Stone.*

A memory-safe, statically verified, Post-Quantum, 100% pure self-hosted systems programming language (`0` `.rs`, `0` `.c`, `0` `.h`, `0` Cargo files in compiler, runtime, or bootstrap). Stone compiles full-language programs directly to LLVM 23 IR (native executables, `.so`/`.dylib`/`.dll`, `.a`, auto C11/C++20 headers, and `466 B` `wasm_math.wasm` / `83 B` minimal `wasm32`) and ships **5 live-verified zero-LLVM direct machine-code backends** for standalone executables on Linux (`x86_64` and `ARM64`), Windows 11 (`x86_64`), and macOS (`x86_64` and Apple Silicon `ARM64`) with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode required. Ships with resumable algebraic effect handlers, first-class `extern "C"` FFI, built-in pure-Stone Post-Quantum Cryptography (ML-KEM-768, WOTS+/XMSS, hardware AES-NI + 4-way Karatsuba PCLMULQDQ, live PQ-TLS 1.3, RFC 8878 Zstandard) PLUS zero-C swappable lexical DI to audited host OpenSSL 3.5+ (`pkg/openssl`) or AWS-LC (`pkg/awslc`), 5 Standard Canon modules, 63 first-party packages (including reusable glTF 2.0 PBR 3D engine `pkg/engine3d`), 3 native suites, 6 full showcases (including SOLSTICE 3D), and a 16-module KiCad 10 CLI/FFI + Native OpenGL 3.3 GUI port.

<img src="promo/media-kit/stone_og_card_1200x630.png" alt="Stone 0.2.0 — Welcome to the New Stone Age" width="760">

**[Flagship Website (`site/index.html`)](site/index.html)** · **[Getting Started](site/getting-started.html)** · **[45s Launch Film](site/media/stone_commercial.mp4)** · **[Play SOLSTICE 3D](site/solstice/index.html)** · **[Security Policy](SECURITY.md)**

</div>

---

## Core Architecture and Verified Capabilities

Stone pairs compile-time CFG ownership without lifetime annotations, capability offices (including first-class `Unsafe` for raw pointers and FFI) and resumable algebraic effect handlers, static contract proving (`Demonstratio`) with runtime-enforced `ensures`, `must_use` checking on `Result`/`Option`, debug checked signed integer overflow, Perceus-style deterministic RC-1 + in-place reuse + scope-drop memory management (with a 64 MiB tracing cycle fallback), and both self-contained pure-Stone and swappable zero-C host-library cryptography in one self-hosted toolchain. Inside the language, Stone uses classical stewardship and logic terms (`covenant`, `office`, `steward`, `entrust`, `@sanctuary`, `canon`, `Demonstratio`) for traits, capabilities, memory ownership, purity, and static verification. See [`SECURITY.md`](SECURITY.md) for security boundaries, sanitizer results, and cryptographic audit status.

| Subsystem | Verified Capability (`new-stone-age/stone` v0.2.0) |
|---|---|
| **Zero-Rust, Zero-C 100% Pure Self-Hosting** | Stone's entire compiler ([`compiler-stone/`](compiler-stone/README.md): `16` pure-Stone modules — `ast`, `lexer`, `parser`, `typeck`, `ownership`, `verifier`, `codegen_c`, `codegen_wasm`, `codegen_llvm`, `codegen_x64`, `main`, `arm64`, `driver`, `fmt`, `lint`, `lsp`; **`78/78` compiler unit tests**) **AND entire freestanding runtime** (`runtime/`: `14` pure-Stone modules, `1,072` Stone fns — `rt`, `ffi`, `mem`, `val`, `obj`, `str`, `vec`, `map`, `offices`, `parallel`, `json`, `net_media`, `crypto`, `zstd`) are written **100% in Stone** (`0` `.rs`, `0` `.c`, `0` `.h` files in compiler, runtime, or bootstrap). Full-language builds require LLVM 23 + OS libc (`libc`/`libm`/`libpthread` on Linux, `libSystem` on macOS, UCRT/Kernel32/Advapi32/Crypt32/Winsock2 on Windows 11) via direct `extern "C"` with compile-time `Ptr.target_os()`/`Ptr.target_arch()` branch pruning. Bootstraps from pure LLVM 23 IR seeds (`bootstrap/stonec_seed.ll.gz` + 5 OS runtime seeds) to a **DOUBLE 3-way bit-for-bit fixed point** (`seed.ll == stage2.ll == stage3.ll` at `c352b3bc...` AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` at `7dfbbc6e...`, `0 B` diff). Live stripped compiler binary: **`6.55 MiB`** (`6,863,632 B`, **`6.6×` smaller** than `blood 0.0.20` at `42.9 MiB` / `45.0 MB`). |
| **5 Live-Verified Zero-LLVM Targets (`env -i`)** | Direct machine-code emission for standalone native-subset executables with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode (full-language apps use the LLVM 23 backend), supporting `const`, `if`-expr, `match`, `mut`, `>6`/`>8` stack args, IEEE-754 `f64` (SSE2 / ARMv8 scalar FP), structs, dynamic `Vec<i64>` (`mmap` / `VirtualAlloc` IAT) with OOB trap (`EXIT=101`), and zero-libc `Stdio.println(f64)`:<br>• **Linux `x86_64` ELF64**: **`2,010 B`** (`native_hello.stone`), live `EXIT=0` / OOB `101`<br>• **Linux `ARM64` (`aarch64`) ELF64**: **`2,624 B`** (`native_hello.stone`), live via `qemu-aarch64-static`, `0` invalid opcodes, `EXIT=0` / OOB `101`<br>• **Windows 11 `x86_64` PE32+ `.exe`**: **`3,072 B`** (`native_hello.stone`, `KERNEL32.dll` / `VirtualAlloc`), live on Windows 11 Home Build 26300 (`EXIT=0` / OOB `101`)<br>• **macOS `x86_64` Mach-O**: **`4,244 B`**, live on macOS 26.7.4 (`25G429`) + Apple `codesign --verify --verbose=4` (`valid on disk`, `EXIT=0` / OOB `101`)<br>• **Apple Silicon `ARM64` Mach-O**: **`16,628 B`**, Apple `codesign --verify --verbose=4` on macOS 26.7.4 (`valid on disk`, `4/4` SHA-256 slots, `0` invalid opcodes). |
| **Bare-Metal & OS Kernels (Optional, Zero Hosted Overhead)** | Zero-libc, zero-relocation flat PIE compilation (`--no-runtime`, `--freestanding-elf`, `--emit obj`, `--cpu`, `--linker-script`/`-T`, `--kernel-mode`, `--target-features`) across **AArch64** (`aarch64-unknown-none-elf`), **x86-64** (`x86_64-unknown-none-elf` with `noredzone` + `-mattr=-sse,-sse2,-avx`), and **RISC-V 64** (`riscv64-unknown-none-elf`). Includes volatile naturally-aligned MMIO (`Ptr.mmio_read/write_u8/16/32/64`), multi-operand & custom-constraint inline asm (`Ptr.asm*`) + x86-64 port I/O (`Ptr.port_in/out_u8/16/32`), `@naked`, `@section`, `@align_fn`, `@repr(C)`/`@packed`/`@align(N)` structs + fixed arrays `[T; N]` + `Ptr.size_of/align_of/offset_of/field_ptr`, `Ptr.global_slot_aligned`, `Ptr.rodata_bytes`, `@embed_bytes`, GOT-free `Ptr.extern_sym`, `nobuiltin` on `@export memcpy/memmove/memset`, fences, and relaxed/seq_cst/bitwise atomics. Verified via [`tests/stone/baremetal_verify.sh`](tests/stone/baremetal_verify.sh) (`8/8` checks, `llvm-readelf -r` `0` relocations, entry @ `0x0`, `llvm-objdump -d`, compile-time `const` folding) + `3/3` host tests ([`tests/stone/baremetal_aarch64.stone`](tests/stone/baremetal_aarch64.stone)). |
| **Ownership, `Unsafe` Office, Effects & FFI** | Compile-time CFG ownership, view, partial-move, NLL, `must_use` on unused `Result`/`Option` statements, and linear-type verification with zero lifetime annotations; first-class **`Unsafe` capability office** gating raw-pointer (`Ptr.*` memory/MMIO/ASM/atomic) and `extern "C"` FFI calls via `needs { Unsafe }` or lexical `entrust { Unsafe } { ... }` (zero runtime overhead in hosted & `--no-runtime` bare-metal, NOT granted by `Host`, transitively forbidden in `@sanctuary`); resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect` / `perform` / `handle ... with { ... resume(...) }`); capability offices and stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`, deterministic `MockCrypto(seed)`, zero-C `OpenSslCrypto`/`OpenSslTls` & `AwsLcCrypto`/`AwsLcTls` propagated across `Parallel.*`); first-class `extern "C" { fn ... }` FFI with `ptr`, zero-copy `Bytes.as_ptr()`/`push_f32x8`/`read_i64_le`, and `--link`. |
| **Static Proofs (`Demonstratio`), Contracts & `verify`** | Built-in static contract prover discharging div-by-zero, bounds, and `requires`/`ensures` obligations with check elision across LLVM 23, direct x86-64, and direct ARM64; unproven `ensures` contracts trap deterministically at runtime; debug checked signed integer overflow ON by default at `-O0` (`stone build`/`run`/`test`), OFF in `--release` (`0%` overhead), overridable via `--overflow-checks`/`--no-overflow-checks` (explicit `.wrapping_*` & unsigned `u*` remain wrapping). Built-in exhaustive BFS `verify` model checker that fails closed as `INCONCLUSIVE` if truncated. |
| **16-Module KiCad 10 CLI/FFI & Native OpenGL 3.3 GUI** | [`ports/stone-kicad/`](ports/stone-kicad/src/main.stone) (14 headless CLI/FFI modules + 2 OpenGL 3.3 GUI modules `gl.stone` & `gui.stone`): PCB DRC, Sch ERC, Copper Zones (`zones.stone`), `.kicad_dru` custom rules DSL (`dru.stone`), 3D STEP AP214 (`17.84 ms`) & VRML 2.0 (`17.89 ms`) (`export3d.stone`), `.kicad_sym`/`.kicad_mod` library loader (`lib.stone`), Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full). **16/16** default Oracle Parity; T1/T2/T3 DRC `--all-rules` match upstream KiCad 10.0.9 (`65/351/451` violations across `12` rules; T3 DRC **`81.97 ms`** vs C++20 `160.59 ms` default rules / Blood `503.63 ms` / KiCad `6,194 ms` incl. `~263 ms` Flatpak startup); T4 ERC **`11.10 ms`** (`595` violations matching Blood vs `633` upstream KiCad 10.0.9), **`46.68 MB`** peak RSS, live stripped **`2.03 MiB`** CLI / **`765.3 KiB`** `.so` / **`1.90 MiB`** GUI, ASan+LSan+UBSan clean (`0` errors, `0` leaks). Full report: [`docs/KICAD_BENCHMARK_RESULTS.md`](docs/KICAD_BENCHMARK_RESULTS.md). |
| **Post-Quantum Crypto, Swappable Zero-C DI & Zstd** | **Built-in pure Stone** (`runtime/crypto.stone` + `runtime/zstd.stone`, zero OpenSSL / zero `libzstd` required): inline LLVM 23 x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`Ptr.cpu_has_aesni()` runtime `cpuid` dispatch + portable fallback) at **`2,695.44 MiB/s` raw encrypt / `3,246.39 MiB/s` raw decrypt** (256 MiB), NIST FIPS 202/203/SP 800-38D KATs, WOTS+/XMSS (`XmssSecretKey` private linear fields), live HTTPS PQ-TLS 1.3 (`example.com` 200, `cloudflare.com` 301), and `55/55` bidirectional RFC 8878 `zstd` CLI interop — **unaudited** ([`SECURITY.md`](SECURITY.md)).<br>**Zero-C Swappable Lexical DI (`pkg/openssl` & `pkg/awslc`):** Need externally audited or FIPS-validated crypto today? Swap at the entrypoint via `entrust { Host, OpenSslCrypto, OpenSslTls }` (OpenSSL 3.5+) or `entrust { Host, AwsLcCrypto, AwsLcTls }` (AWS-LC, fail-closed if absent) via dynamic `dlopen` (`0` `.c`/`.h`, `0` `--link`), automatically routing `pkg/{http,grpc,pg,redis,jwt}` and `Parallel.*` workers. |
| **Perceus RC Elision, Reuse & Tooling** | Perceus-style deterministic RC-1 + scope drops: single-threaded non-atomic RC, lock-free unique-owner (`rc == 1`) release, O(1) `tmp`-steal ownership transfer (`stone_ll_assign_move`/`bind_move`), `rc == 1` in-place string concat reuse (`stone_ll_str_concat_reuse`), and immutable-local non-materialization, backed by a 64 MiB cycle fallback (`2.42 MB` peak RSS, `0` GC sweeps across 200k churn; `--no-cycle-gc` wired natively into `@main`; `stone_json` `14.95 ms` / `6.70×` vs Node / `58.87×` vs `jq`; `stone_kv` `16.94 ms` / `4.09×` vs Python dict / `11.33×` vs SQLite3; `stone_search` SIMD `6.34 ms` / `1.56×` faster than `GNU grep -c` at `2.41 MB` RSS). OS-CSPRNG-seeded (`getrandom(2)` + `/dev/urandom` `O_CLOEXEC` fallback on Linux) 128-bit keyed SipHash-1-3 `Map`/`Set` by default. Content-hashed incremental `stone check` cache (`~2.2 ms`), `466 B` `wasm_math.wasm` (`83 B` minimal `@export`), `stone fmt`, `stone lint`, and JSON-RPC 2.0 `stone lsp`. |
| **Verification Gates & Ecosystem** | `sh bootstrap/build-standalone.sh` (DOUBLE 3-way fixed point, `0 B` diff), `bash compiler-stone/bootstrap.sh` (`8/8` stages), `bash tests/stone/baremetal_verify.sh` (`8/8` multi-arch bare-metal checks), `python3 bench/hillclimb.py` (**`100.00 / 100.00`**), **`68/68`** `canon/` (5) + `pkg/` (63, including `pkg/engine3d`, `pkg/openssl`, `pkg/awslc`) modules passing `stone test` (`0` failures), **`12/12`** `tests/stone/*.stone` pure-Stone regression & fuzz suites (`79/79` tests under `--asan`+LSan & `--ubsan`, incl. `17`-suite continuous mutation fuzzer `tests/stone/fuzz_suite.stone` covering `44` parser/decoder entrypoints, + `3/3` BFS `verify` models), **`16/16`** compiler unit suites (**`78/78` tests**), 3 native suites, 6 `opus/` showcases (incl. SOLSTICE 3D), and the Petra 2D/2.5D/3D engine. |

---

## KiCad 10 Headless Engine & Native OpenGL 3.3 GUI (`ports/stone-kicad/`)

`ports/stone-kicad/` is a **16-module** pure-Stone KiCad 10 engine (14 headless CLI/FFI modules for PCB/schematic analysis & manufacturing export + 2 Native OpenGL 3.3 Desktop GUI modules `gl.stone` and `gui.stone`). Compiled directly to native machine code by Stone's pure LLVM 23 compiler, it beats the `-O3` C++20 reference (`cpp-kicad-ref`, default rules), Blood `10.99`, and `kicad-cli 10.0.9` (Flatpak, `~263 ms` startup overhead) across every benchmarked workload while holding `46.68 MB` peak RSS and zero sanitizer findings.

<div align="center">
<img src="promo/stone_kicad_benchmark_card.png" alt="Stone-KiCad 10 Pure-Stone Benchmark Comparison" width="760">
</div>

| Workload | `stone-kicad` (Pure-Stone) | `cpp-kicad-ref` (`-O3`, default rules) | `blood-kicad-cli` (`10.99`) | `kicad-cli` (`10.0.9`, Flatpak) | Parity / Output |
|---|---:|---:|---:|---:|---|
| **T3 DRC 16T (100k segs, 400 FPs, 1,600 pads, 4,000 vias)** | **81.97 ms** `--all-rules` (`76.94 ms` default) | 160.59 ms | 503.63 ms | 6,194.36 ms | **451/451** violations across 12 rules (matches KiCad 10.0.9) |
| **T4 ERC (20 sheets, `--all-rules`)** | **11.10 ms** (`10.29 ms` default) | 20.01 ms | 58.76 ms | 1,089.13 ms | **595** matching Blood (upstream KiCad 10.0.9 reports `633`) |
| **T2 RS-274X Gerbers (+ zones)** | **20.50 ms** | 27.37 ms | 163.07 ms | 972.04 ms | Full Gerber output |
| **T2 Excellon Drill** | **16.77 ms** | 29.94 ms | 53.00 ms | 758.55 ms | Full drill export |
| **T2 SVG 1.1 (+ zones)** | **14.98 ms** (3-layer) / **17.33 ms** (full) | 41.03 ms | 40.14 ms | 874.13 ms | Full vector export |
| **T2 3D STEP AP214 / VRML 2.0** | **17.84 ms** STEP / **17.89 ms** VRML | — | — | — | ISO 10303-21 AP214 & VRML 2.0 |
| **T3 Peak RSS / Live Stripped Size** | **46.68 MB** · `2.03 MiB` CLI / `765.3 KiB` `.so` | 141.99 MB · `263.3 KiB` | 286.26 MB · `28.66 MiB` | 784.64 MB | ASan+LSan+UBSan clean |

See [`docs/KICAD_BENCHMARK_RESULTS.md`](docs/KICAD_BENCHMARK_RESULTS.md) for methodology, warm parse throughput (`322.2 MB/s`), and full T1–T4 parity notes.

### Native OpenGL 3.3 Desktop GUI (`stone-kicad-gui`)

[`ports/stone-kicad/src/gl.stone`](ports/stone-kicad/src/gl.stone) + [`ports/stone-kicad/src/gui.stone`](ports/stone-kicad/src/gui.stone) (**`1.90 MiB` / `1,991,752 B`** live stripped) call `/usr/lib64/libglfw.so.3` and `/usr/lib64/libGL.so.1` directly via Stone's `extern "C"` FFI (`0` C wrappers, `0` wxWidgets). It renders 100k-track analytic SDF copper traces, drilled pads/vias, hatched copper zones, 3D Phong-lit PCB + extruded IC packages, 20-sheet schematics, and live 16-thread DRC/ERC overlays. Verified on both hardware OpenGL 3.3 (NVIDIA RTX 3080 Ti) and headless Mesa 26.3.1 `llvmpipe`; on `t3_large.kicad_pcb` (100,000 tracks) over the same Mesa 26.3.1 `llvmpipe` backend, `stone-kicad-gui` opens, parses, runs 16-thread DRC (451 violations across 12 rules), and renders its first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs. KiCad 10.0.9 `pcbnew` taking **`4.20 s`** and **`451.0 MB` RSS** without running DRC (`12.9×` faster open-to-first-frame).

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

[`bench/1brc/stone_1brc.stone`](bench/1brc/stone_1brc.stone) ([report](bench/1brc/README.md)) — built on the 100% pure-Stone zero-C runtime — processes **1,000,000,000 rows (`13.80 GB`, 413 official UTF-8 stations)** in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`) across 16 threads using portable LLVM `<32 x i8>` SIMD + 16-byte `PodVec<Slot>` + parallel sub-block `madvise(MADV_DONTNEED)` (`0` C wrappers, **`420.1 KiB`** / `430,144 B` live stripped binary, **`2.99 GB`** / `2,986 MB` median peak RSS from `<= 200 MB` sub-block `MADV_DONTNEED`, `12.95 s` user CPU) — **#1 overall** in the same-host evaluation session against out-of-tree C++20, Rust, and DuckDB harnesses (see [`bench/1brc/README.md`](bench/1brc/README.md) for full provenance): **`1.77×` faster than original AVX2 C++20 (`1.787 s`)**, **`1.78×` faster than original AVX2 Rust (`1.799 s`)**, **`1.15×` faster than `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`)**, **`1.51×` faster than parity AVX2 Rust (`1.526 s`)**, and **`12.7×` faster than DuckDB 2.0.1 (`12.789 s`)**, with **5/5 exact bit-for-bit SHA-256 identity** (`4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`).

---

## Quick Start (Zero Rust, Zero C, Zero Cargo)

> **New to Stone?** Follow the 10-minute copy-paste walkthrough in **[`site/getting-started.html`](site/getting-started.html)** or **[`docs/GETTING_STARTED.md`](docs/GETTING_STARTED.md)** (running `.stone` files vs building standalone native apps, `sh bootstrap/install.sh [--desktop]`, Hello World, ownership, `Demonstratio` proofs, typed `try`/`catch`, `MemFs`/`FixedClock`/custom capability offices, swappable `pkg/openssl` & `pkg/awslc` crypto DI, multi-shot algebraic effects, `verify`, and CLI cheat sheet).

### 1. Bootstrap the Pure-Stone Compiler (Linux, macOS, and Windows 11)

Build and fixed-point verify Stone's compiler (`bootstrap/bin/stone`, **`6.55 MiB`** / `6,863,632 B` stripped) and 14-module pure-Stone freestanding runtime (`runtime/*.stone`, `1,072` Stone fns) directly from the LLVM 23 IR seeds (`bootstrap/stonec_seed.ll.gz` + 5 OS runtime seeds: `stone_rt_seed.ll.gz`, `stone_rt_seed_linux_arm64.ll.gz`, `stone_rt_seed_macos_arm64.ll.gz`, `stone_rt_seed_macos_x64.ll.gz`, `stone_rt_seed_windows.ll.gz`). Zero `.rs`, zero `.c`, and zero `.h` files in compiler, runtime, or bootstrap:

```sh
# Linux / macOS (proves DOUBLE 3-way fixed point: seed.ll == stage2.ll == stage3.ll AND rt_seed.ll == stage2_rt.ll == stage3_rt.ll, 0 B diff):
git clone https://github.com/new-stone-age/stone && cd stone
sh bootstrap/build-standalone.sh

# Windows 11 PowerShell:
.\bootstrap\build-standalone.ps1
```

### 2. Run Pure-Stone Verification Gates, Tests, and Benchmarks

```sh
for t in tests/stone/*.stone; do ./bootstrap/bin/stone test "$t"; done   # 12/12 suites (79/79 tests incl. 17-suite fuzzer)
bash tests/stone/baremetal_verify.sh    # 8/8 AArch64 + x86-64 + RISC-V 64 zero-reloc gate
./bootstrap/bin/stone verify tests/stone/verify_models.stone             # 3/3 BFS models
bash compiler-stone/bootstrap.sh        # 8/8 stages (fixed point, 75 compiler + 79 core/fuzz tests, WASM, x64+ARM64, stone-kicad)
python3 bench/hillclimb.py              # 100.00 / 100.00 pure-Stone scorecard
./bootstrap/bin/stone build --release --no-cycle-gc ports/stone-kicad/src/main.stone -o stone-kicad
```

### 3. Direct Zero-LLVM Machine-Code Executables (5 Targets, `env -i`)

Emit runnable standalone native-subset binaries for Linux, Windows 11, and macOS across `x86_64` and `ARM64` under an empty environment (`env -i`, zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode):

```sh
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone native_hello            # Linux x86_64 ELF64 (2,010 B)
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone native_hello_arm64      # Linux ARM64 ELF64 (2,624 B)
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone native_hello.exe        # Windows 11 x86_64 PE32+ (3,072 B)
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone native_hello_mac        # macOS x86_64 Mach-O (4,244 B, signed)
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone native_hello_arm64_mac  # macOS ARM64 Mach-O (16,628 B, signed)
```

---

## 63 First-Party Packages (`pkg/`) + 5 Standard Canon Modules (`canon/`)

All **68/68** `canon/` (5) and `pkg/` (63) modules pass `stone test` with **0 failures** under the pure-Stone compiler, alongside all **12/12** regression & fuzz suites in `tests/stone/` (`79/79` tests under `--asan`+LSan & `--ubsan`, including the `17`-suite continuous mutation fuzzer `tests/stone/fuzz_suite.stone` covering `44` parser/decoder entrypoints, + `3/3` BFS `verify` models), **16/16** compiler unit suites (**`78/78` tests**), and the **8/8** multi-arch `tests/stone/baremetal_verify.sh` gate.

| Domain | Modules |
|---|---|
| **Standard Canon (`canon/`)** | `math`, `liturgy` (Gregorian Computus, 12 movable feasts, Divine Office), `text`, `collections`, `verify` |
| **Databases & Columnar** | `sql`, `kv` (LSM+WAL), `pg` (PostgreSQL v3 wire + TLS DI), `redis` (RESP2/3 + TLS DI), `arrow`, `parquet` (Parquet-style `PAR1`), `cache` (LRU+TTL `verify`), `bitmap` (Roaring), `trie` (Radix), `sketch` (Bloom/HLL/Count-Min), `graph` (Dijkstra/Kahn) |
| **Protocols, Crypto DI & Telemetry** | `openssl` (zero-C OpenSSL 3.5+ `OpenSslCrypto`/`OpenSslTls` lexical DI), `awslc` (zero-C AWS-LC `AwsLcCrypto`/`AwsLcTls` fail-closed lexical DI), `http` (+ TLS DI), `tls` (PQ-TLS 1.3 `ML-KEM-768+AES-256-GCM-SHA3-256` + `CryptoRng`/`TlsSocket` + `TlsAbort` + `verify`), `quic` (RFC 9000 v1 + `verify`), `grpc` (+ TLS DI), `proto` (Protobuf v3), `jsonrpc` (2.0), `jwt` (jwt.io HS256 exact + Crypto DI), `ratelimit` (`verify`), `otel` (W3C TraceContext), `metrics` |
| **3D, GPU, UI, Media & Audio** | `engine3d` (reusable pure-Stone glTF 2.0 `.glb` PBR loader, frustum culling, ray-AABB & sphere physics), `gpu` (WebGPU-style 3D rasterizer + `verify`), `shader` (WGSL + Khronos `0x07230203` SPIR-V binary emitter), `ui` (Elm-style declarative UI), `image` (PNG/BMP/PPM/TGA + filters), `audio` (WAV/Biquad/Reverb DSP), `svg`, `tui`, `ansi`, `color` (WCAG 2.1 + Liturgical Palette), `noise` (Perlin/fBm/Worley) |
| **Archives, Formats & Docs** | `compress` (CRC32/Adler32/LZ77/RFC 1950 stored-block Zlib + LZSS/STZ2), `lz4`, `zip` (PKZIP), `tar` (USTAR), `cbor` (RFC 8949), `msgpack`, `toml`, `yaml`, `csv` (RFC 4180), `xml`, `semver`, `pdf` (`%PDF-1.4` + exact xref), `md` (CommonMark), `mermaid` (SVG), `git` (FIPS 180-4 SHA-1 + `git hash-object` parity), `syntax` (5-language highlighter) |
| **Post-Quantum Crypto, Math & Ops** | `pqc` (pure-Stone NIST FIPS 202/203 ML-KEM-768 + linear 4-leaf 67-chain XMSS), `crypto` (NIST SHA3-256/SHAKE-256/SHA-256/HMAC/Merkle + constant-time AES-256-GCM), `regex` (ReDoS-free Thompson NFA), `diff` (Unified Diff), `fuzzy`, `decimal` (`0.1+0.2==0.3`), `rational`, `blas` (GEMM/LU/Cholesky), `kmeans`, `time` (RFC 3339), `schedule` (5-field Cron), `log`, `pool` (`verify`) |

---

## Pure-Stone Multi-Backend Compiler (`compiler-stone/`) & Runtime (`runtime/`)

[`compiler-stone/`](compiler-stone/README.md) (`16` pure-Stone modules: `ast.stone`, `lexer.stone`, `parser.stone`, `typeck.stone`, `ownership.stone`, `verifier.stone`, `codegen_c.stone`, `codegen_wasm.stone`, `codegen_llvm.stone`, `codegen_x64.stone`, `main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`; **`78/78` unit tests**) and `runtime/` (`14` freestanding modules, `1,072` Stone fns: `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`) are written 100% in Stone with **zero `.rs`, zero `.c`, and zero `.h` files** in compiler, runtime, or bootstrap:

- **DOUBLE 3-Way Pure LLVM 23 Fixed Point + 5 OS Runtime Seeds**: `seed.ll == stage2.ll == stage3.ll` (`0 B` diff, `2.86 MiB` / `2,996,142 B` gz, `27,306,801 B` raw, `1,185` `define` / `283` `declare`, SHA-256 `c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb`) AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` (`0 B` diff, `686.3 KiB` / `702,811 B` gz, `4,822,242 B` raw, `964` `define` / `68` `declare`, `62` OS externs, SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`), plus verified cross-OS runtime seeds for Linux ARM64 (`stone_rt_seed_linux_arm64.ll.gz`, `682.2 KiB` gz, `950` fns, `62` OS externs), macOS ARM64 (`stone_rt_seed_macos_arm64.ll.gz`, `681.8 KiB` gz, `950` fns, `61` clean `libSystem` imports), macOS x86-64 (`stone_rt_seed_macos_x64.ll.gz`, `686.0 KiB` gz, `964` fns, `61` clean `libSystem` + `$INODE64` imports), and Windows 11 (`stone_rt_seed_windows.ll.gz`, `692.0 KiB` gz, `964` fns, `67` clean UCRT/Kernel32/Advapi32/Crypt32/Winsock2 imports, `0` POSIX leaks).
- **Algebraic Effect Handlers, Capability Stewards & `extern "C"` FFI**: Supports 0-shot, single-shot, and true multi-shot `resume(...)` delimited continuations (`effect`/`perform`/`handle ... with`), virtual-root `MemFs`, nested `FixedClock`, deterministic `MockCrypto(seed)`, zero-C `OpenSslCrypto`/`OpenSslTls` & `AwsLcCrypto`/`AwsLcTls` stewards propagated into `Parallel.*`, and direct `extern "C" { fn ... }` C-ABI FFI with `@sanctuary` purity checks.
- **Direct LLVM 23 Native & WebAssembly (`stone build`)**: Requires LLVM 23 + OS libc for full-language binaries; emits native executables, shared `.so`/`.dylib`/`.dll`, static `.a` archives, auto-generated C11/C++20 `.h` headers, and valid `\0asm` `wasm32` modules (`466 B` `--release` / `520 B` default for `wasm_math.stone`; `83 B` minimal `@export`). Links against the 100% pure-Stone freestanding runtime (`runtime/rt.stone` -> `runtime/*.stone`, compiled once to cached LLVM bitcode via `--no-runtime`; `--no-cycle-gc` wires natively into `@main` via `stone_ll_set_no_cycle_gc(true)`).
- **Direct Zero-LLVM x86-64 & ARM64 (`emit-elf`, `emit-arm64-elf`, `emit-pe`, `emit-macho`, `emit-arm64-macho`)**: Zero-clang/zero-ld/zero-libc standalone executables (`2,010 B`–`16,628 B`) for Linux x86-64/ARM64, Windows 11 x86-64 (with `VirtualAlloc`), and ad-hoc SHA-256 signed Intel and Apple Silicon macOS Mach-O binaries with IEEE-754 `f64`, structs, and dynamic `Vec<i64>` (`EXIT=101` OOB trap).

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

Dual-licensed under **MIT OR Apache-2.0** — created by ModularDevLabs. See [`LICENSE`](LICENSE), [`LICENSE-MIT`](LICENSE-MIT), and [`LICENSE-APACHE`](LICENSE-APACHE).
