# FOR IMMEDIATE RELEASE

**ModularDevLabs Releases Stone 0.2.0: 100% Pure Self-Hosted Compiler and Freestanding Runtime (Zero Rust, Zero C), #1 Overall 1BRC in 1.01s, 2.7 GiB/s Pure-Stone AES-NI, 5 Zero-LLVM Targets, and KiCad 10 CLI/FFI + Native OpenGL 3.3 Desktop GUI**

*Welcome to the New Stone Age. Systems software built to last. Written 100% in Stone with zero `.rs`, zero `.c`, and zero `.h` files in its compiler, runtime, and bootstrap, Stone 0.2.0 compiles both itself and its 14-module freestanding runtime to a double 3-way bit-for-bit LLVM 23 IR fixed point, takes #1 overall on the One Billion Row Challenge (`1.01 s` median), drives raw AES-256-GCM at `2,695.44 MiB/s` encrypt / `3,246.39 MiB/s` decrypt, and opens, checks, and renders a 100,000-track KiCad PCB in a pure-Stone OpenGL 3.3 desktop GUI in `325.5 ms`.*

**December 2026** — ModularDevLabs today released **Stone 0.2.0**, an MIT-licensed systems programming language whose compiler (`compiler-stone/`, 6 Stone modules) and freestanding runtime (`runtime/`, 14 Stone modules) are written 100% in Stone. The compiler, runtime, and bootstrap contain `0` `.rs`, `0` `.c`, and `0` `.h` files. Available at `https://github.com/ModularDevLabs/stone`, Stone 0.2.0 combines compile-time ownership without lifetime annotations, resumable algebraic effect handlers, capability stewardship, first-class `extern "C"` FFI, static contract proofs, deterministic RC-1 memory management, and 100% pure-Stone hardware-accelerated post-quantum cryptography.

### 100% Pure Self-Hosted Compiler + Freestanding Pure-Stone Runtime (Zero Rust, Zero C/H)

Stone's compiler spans six Stone modules (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`), and its freestanding runtime spans 14 pure-Stone modules (`rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`). Rather than shipping a C runtime library, `runtime/*.stone` compiles directly to freestanding LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning — `libc`/`libm`/`libpthread` on Linux, `libSystem` on macOS (ARM64 and x86-64), and UCRT/Kernel32/Advapi32/Winsock2 on Windows 11 — following the same architecture as Rust, Zig, Go, and Blood.

Running `sh bootstrap/build-standalone.sh` with zero Rust and zero C/H runtime source verifies a **double 3-way bit-for-bit pure LLVM 23 IR fixed point** (`0 B` diff):

- **Compiler 3-way fixed point:** `bootstrap/stonec_seed.ll.gz` (`2.1 MB` gz, `20,332,893 B` raw LLVM 23 IR, `861` functions) converges `seed.ll == stage2.ll == stage3.ll` (`0 B` diff, SHA-256 `cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1`).
- **Runtime 3-way fixed point (Linux):** `bootstrap/stone_rt_seed.ll.gz` (`603 KB` gz, `4,255,298 B` raw LLVM 23 IR, `928` functions) converges `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` (`0 B` diff, SHA-256 `3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e`).
- **Cross-OS runtime seeds:** `bootstrap/stone_rt_seed_macos_arm64.ll.gz` (`598 KB`), `bootstrap/stone_rt_seed_macos_x64.ll.gz` (`603 KB`), and `bootstrap/stone_rt_seed_windows.ll.gz` (`608 KB`) — all cross-compiled and OS-import verified to native Mach-O / COFF `.obj` with zero POSIX leaks on Windows.
- **Compiler footprint:** `5.7 MB` stripped binary (`7.9×` smaller than `blood 0.0.20` at `45.0 MB`).
- **Verification gates:** `9/9` `tests/stone/*.stone` suites (`47/47` tests + `3/3` BFS `verify` models), `66/66` `canon/` (5) and `pkg/` (61) modules passing `stone test` with `0` failures, `100.00 / 100.00` on `python3 bench/hillclimb.py` (`201 B` `wasm32`, `1.9 ms` cached check), 5 zero-LLVM `env -i` native targets, and `8/8` stages in `bash compiler-stone/bootstrap.sh`.

"Eliminating both the Rust bootstrap host and every line of C runtime code forced Stone to prove itself from lexer to AES-NI to OpenGL," said the ModularDevLabs team. "One pure-Stone binary now compiles both its own 18.4 MB compiler IR and 3.9 MB freestanding runtime IR to identical 3-way fixed points, leads the One Billion Row Challenge at 1.01 seconds, and drives a native OpenGL 3.3 KiCad desktop GUI 12.9× faster than `pcbnew`."

### One Billion Row Challenge (`bench/1brc/stone_1brc.stone`) — #1 Overall

On the full `1,000,000,000`-row (`13.80 GB`, 413 UTF-8 weather stations) One Billion Row Challenge, pure-Stone (`bench/1brc/stone_1brc.stone`) finishes **#1 overall**:

- **Throughput & latency:** **`1.01 s` median** (**`1.00 s` min**), **`13.66 GB/s`**, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` peak RSS, `361 KiB` stripped binary, and `5/5` exact output SHA-256 (`4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`).
- **Head-to-head margins:** Beats original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`).

### Five Live-Verified Zero-LLVM Native Machine-Code Targets

For fast standalone builds without `clang`, `gcc`, `ld`, `link.exe`, or Xcode, Stone 0.2.0 ships direct x86-64 and ARM64 emitters that run under an empty environment (`env -i`). Both direct backends support IEEE-754 `f64`, structs, dynamic `Vec<i64>`, and deterministic out-of-bounds traps (`EXIT=101`):

- **Linux `x86_64` ELF64:** `1,598 B` (`native_hello.stone`) / `2,081 B` (full `f64` + struct + `Vec`), verified live (`EXIT=0`, OOB `EXIT=101`).
- **Linux `ARM64` (`aarch64`) ELF64:** `2,920 B` full `f64` + struct + `Vec` (`625` instructions, `0` invalid opcodes), verified live via `qemu-aarch64-static`.
- **Windows 11 `x86_64` PE32+ `.exe`:** `2,560 B` / `3,072 B` with `VirtualAlloc`, verified live on Windows 11 Home Build 26300.
- **macOS `x86_64` Mach-O:** `4,244 B`, verified live on macOS 26.7.4 (`25G429`) and validated by Apple `codesign --verify --verbose=4` (`valid on disk`).
- **Apple Silicon `ARM64` Mach-O:** `16,628 B`, validated by Apple `codesign --verify --verbose=4` on macOS 26.7.4 (`valid on disk`, `4/4` SHA-256 slots).

### KiCad 10 Headless CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`)

To measure pure self-hosted Stone 0.2.0 on an industrial EDA workload, ModularDevLabs built `ports/stone-kicad/`, shipping both a 14-module headless CLI/C-FFI engine (copper zones, `.kicad_dru` custom rules DSL, 3D STEP AP214 `17.84 ms` and VRML 2.0 `17.89 ms`, `.kicad_sym`/`.kicad_mod` libraries, RS-274X Gerbers `20.50 ms`, Excellon Drill `16.77 ms`, SVG `14.98 ms` 3-layer / `17.33 ms` full) and a **Native OpenGL 3.3 Desktop GUI** (`ports/stone-kicad/src/{gl,gui}.stone`) written directly in Stone with zero C wrappers and zero wxWidgets.

- **Headless CLI/FFI (`16/16` default + `12/12` exact `--all-rules` parity):** `451/451` T3 100,000-track DRC in `81.97 ms` (`76.94 ms` default) vs. C++20 `-O3` `160.59 ms`, Blood `503.63 ms`, and KiCad `6,194 ms`; `595/595` T4 20-sheet ERC in `11.10 ms` (`10.29 ms` default) vs. C++20 `20.01 ms`, Blood `58.76 ms`, and KiCad `1,089 ms`; `46.68 MB` peak RSS; `965 KB` stripped CLI / `378 KB` stripped `.so`; ASan+LSan+UBSan clean.
- **Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`):** `973 KB` stripped binary (zero C wrappers, zero wxWidgets) opens the 100k-track T3 PCB, runs all 451 DRC rules, and renders its first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs. KiCad 10.0.9 `pcbnew` at `4.20 s` (`451.0 MB` RSS) — **`12.9×` faster** at 43% lower memory footprint.

### Algebraic Effects, `extern "C"` FFI, Static Proofs, and Deterministic Memory

Stone 0.2.0 ships both scoped capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, including virtual-root `MemFs` and nested `FixedClock`) and resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`, `perform`, `handle ... with`, `resume(...)`). Native C interoperability is built into the language through first-class `extern "C" { fn ... }` declarations with `@sanctuary` purity enforcement.

Compile-time safety combines ownership and linear types (without lifetime annotations), the `Demonstratio` static contract prover, and an exhaustive BFS `verify` model checker. At runtime, Stone manages memory through deterministic RC-1 reference counting and scope drops, holding `2.42 MB` peak RSS and `0` GC sweeps across 200,000 allocation churn iterations.

### 100% Pure-Stone Hardware AES-NI, Post-Quantum Cryptography, Live PQ-TLS 1.3, and Zstandard

Without linking OpenSSL or `libzstd` — and with zero C files — Stone's pure-Stone runtime (`runtime/crypto.stone`, `runtime/zstd.stone`) and `pkg/pqc/` implement LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ with runtime `cpuid` dispatch and a portable software fallback:

- **Raw AES-256-GCM Encrypt:** **`2,695.44 MiB/s`** (`2.7×` faster than the retired C runtime).
- **Raw AES-256-GCM Decrypt:** **`3,246.39 MiB/s`**.
- **Post-Quantum & Transport Stack:** NIST FIPS 203 ML-KEM-768, WOTS+/XMSS, NIST FIPS 202 SHA3-256, live HTTPS hybrid Post-Quantum TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), and `55/55` bidirectional `zstd` CLI interoperability (`-1` through `-19`), passing ASan+LSan+UBSan cleanly.

**Security disclosure:** Stone's cryptographic and TLS 1.3 implementations pass NIST FIPS 202/203 and SP 800-38D Known Answer Tests, live public internet interoperability checks, and ASan+LSan+UBSan suites. No independent third-party human cryptographic audit has been performed (see `SECURITY.md`).

---

## Technical Fact Sheet

- **Release:** Stone 0.2.0 (*Systems software built to last. Carved in Stone.*)
- **Organization:** ModularDevLabs
- **License:** MIT (`LICENSE`)
- **Repository:** `https://github.com/ModularDevLabs/stone`
- **Compiler & Freestanding Runtime:** 100% pure Stone (`compiler-stone/` 6 modules + `runtime/` 14 freestanding modules; `0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap; `5.7 MB` stripped compiler, `7.9×` smaller than `blood 0.0.20` at `45.0 MB`)
- **Double 3-Way LLVM 23 Fixed Point (`0 B` diff):**
  - Compiler (`bootstrap/stonec_seed.ll.gz`, `2.1 MB` gz, `20,332,893 B` raw, `861` fns): `cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1`
  - Runtime Linux (`bootstrap/stone_rt_seed.ll.gz`, `603 KB` gz, `4,255,298 B` raw, `928` fns): `3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e`
  - Cross-OS Runtime Seeds: `stone_rt_seed_macos_arm64.ll.gz` (`598 KB`), `stone_rt_seed_macos_x64.ll.gz` (`603 KB`), `stone_rt_seed_windows.ll.gz` (`608 KB`) — Mach-O / COFF `.obj` verified, zero POSIX leaks on Windows
- **1BRC #1 Overall (`bench/1brc/stone_1brc.stone`):** `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in `1.01 s` median (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` RSS, `361 KiB` stripped, 5/5 SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`)
- **Hardware AES-NI & PQ Crypto (100% Pure Stone, zero OpenSSL/libzstd):** `2,695.44 MiB/s` AES-256-GCM encrypt / `3,246.39 MiB/s` decrypt, ML-KEM-768, WOTS+/XMSS, SHA3-256, live PQ-TLS 1.3 (`example.com` 200, `cloudflare.com` 301), `55/55` `zstd` CLI interop; independent third-party human crypto audit pending (`SECURITY.md`)
- **Zero-LLVM Native Targets (`env -i`):** Linux `x86_64` ELF64 (`1,598 B` / `2,081 B`), Linux `ARM64` ELF64 (`2,920 B`), Windows 11 `x86_64` PE32+ (`2,560 B` / `3,072 B`), macOS `x86_64` Mach-O (`4,244 B`), Apple Silicon `ARM64` Mach-O (`16,628 B`)
- **Verification Gates:** `9/9` `tests/stone/*.stone` suites (`47/47` tests + `3/3` BFS `verify` models), `66/66` `canon/`+`pkg/` modules, `100.00 / 100.00` `bench/hillclimb.py` (`201 B` `wasm32`, `1.9 ms` cached check), 5 zero-LLVM `env -i` targets, `8/8` `compiler-stone/bootstrap.sh`
- **KiCad 10 CLI/FFI + Native OpenGL 3.3 GUI (`ports/stone-kicad/`):** Headless `81.97 ms` T3 DRC (`451/451`), `11.10 ms` T4 ERC (`595/595`), `46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`; Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets) `325.5 ms` T3 open+451 DRC+first 1280×720 frame (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster)
- **Media Assets:** `site/index.html`, `promo/stone_commercial.mp4` (45s 1080p HD), `promo/media-kit/`, `promo/astra-gtm/index.html`

## Verification Commands

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone

# 1. Double 3-way pure LLVM 23 IR fixed-point bootstrap (0 Rust, 0 C/H runtime)
sh bootstrap/build-standalone.sh

# 2. 8-stage bootstrap verification and 100.00 / 100.00 scorecard
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py

# 3. Direct zero-LLVM native emission under an empty environment (env -i)
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone hello_x64
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone hello_arm64
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone hello_win11.exe
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone hello_macos_x64
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone hello_macos_arm64
```

## About ModularDevLabs

ModularDevLabs builds open-source systems languages, compilers, and low-dependency developer tools. Stone 0.2.0 is available under the MIT License at `https://github.com/ModularDevLabs/stone`.

### Media Contact

ModularDevLabs Press Desk — `https://github.com/ModularDevLabs/stone` (open an issue or discussion tagged `press`).
