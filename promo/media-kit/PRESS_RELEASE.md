# FOR IMMEDIATE RELEASE

**ModularDevLabs Releases Stone 0.2.0: 100% Pure Self-Hosted LLVM 23 Systems Language With 5 Zero-LLVM Native Targets, Multi-Shot Algebraic Effects, and a 14-Module KiCad 10 Clean Sweep**

*Systems software built to last. Written 100% in Stone with zero Rust files, Stone 0.2.0 compiles itself to a 3-way bit-for-bit LLVM 23 IR fixed point, writes runnable x86-64 and ARM64 executables without external linkers, and runs 100,000-track PCB rule checks in 82.0 milliseconds.*

**December 2026** — ModularDevLabs today released **Stone 0.2.0**, an MIT-licensed systems programming language whose sole compiler (`compiler-stone/`) is written 100% in Stone. The repository contains zero `.rs` files and zero Rust toolchain dependency. Available at `https://github.com/ModularDevLabs/stone`, Stone 0.2.0 combines compile-time ownership without lifetime annotations, resumable algebraic effect handlers, capability stewardship, first-class `extern "C"` FFI, static contract proofs, deterministic RC-1 memory management, and self-contained post-quantum cryptography.

### 100% Self-Hosted Pure LLVM 23 Bootstrap (Zero Rust)

Stone's compiler spans six Stone modules (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`). Running `sh bootstrap/build-standalone.sh` (~90 seconds with zero Rust on `PATH`) compiles `bootstrap/stonec_seed.ll.gz` (`1.7 MB` compressed, `16,395,634 B` LLVM 23 IR, `814` functions) alongside `runtime/stone_rt.c` (`654 KB` C11 OS and crypto runtime; zero C11 is emitted for Stone source code) and rebuilds the compiler through three stages to a bit-for-bit LLVM 23 IR fixed point:

- **Fixed-point proof:** `seed.ll == stage2.ll == stage3.ll` (`0 B` diff, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`).
- **Compiler footprint:** `2.86 MB` stripped binary (`15.7x` smaller than `blood 0.0.20`).
- **Verification gates:** `bash compiler-stone/bootstrap.sh` (`8/8` stages), `python3 bench/hillclimb.py` (`100.00 / 100.00`), incremental check cache at `1.5 ms`, compact WebAssembly `wasm32` output (`201-282 B`), `65/65` `canon/` (5) and `pkg/` (60) modules passing `stone test` with `0` failures, and pure-Stone regression suites in `tests/stone/`.

"Removing the bootstrap host language completely forced every part of Stone to stand on its own compiler," said the ModularDevLabs team. "One self-hosted binary now compiles itself to an identical 16.4 MB LLVM 23 IR fixed point, emits direct x86-64 and ARM64 binaries under an empty environment, and compiles a 14-module PCB engineering suite faster than `-O3` C++20."

### Five Live-Verified Zero-LLVM Native Machine-Code Targets

For fast standalone builds without `clang`, `gcc`, `ld`, `link.exe`, or Xcode, Stone 0.2.0 ships direct x86-64 and ARM64 emitters that run under an empty environment (`env -i`). Both direct backends support IEEE-754 `f64`, structs, dynamic `Vec<i64>`, and deterministic out-of-bounds traps (`EXIT=101`):

- **Linux `x86_64` ELF64:** `1,598 B` (`native_hello.stone`) / `2,081 B` (full `f64` + struct + `Vec`), verified live (`EXIT=0`, OOB `EXIT=101`).
- **Linux `ARM64` (`aarch64`) ELF64:** `2,920 B` full `f64` + struct + `Vec` (`625` instructions, `0` invalid opcodes), verified live via `qemu-aarch64-static`.
- **Windows 11 `x86_64` PE32+ `.exe`:** `2,560 B` / `3,072 B` with `VirtualAlloc`, verified live on Windows 11 Home Build 26300.
- **macOS `x86_64` Mach-O:** `4,244 B`, verified live on macOS 26.7.4 (`25G429`) and validated by Apple `codesign --verify --verbose=4` (`valid on disk`).
- **Apple Silicon `ARM64` Mach-O:** `16,628 B`, validated by Apple `codesign --verify --verbose=4` on macOS 26.7.4 (`valid on disk`, `4/4` SHA-256 slots).

### 14-Module KiCad 10 Clean Sweep (`ports/stone-kicad/`)

To measure pure self-hosted Stone 0.2.0 on an industrial EDA workload rather than synthetic microbenchmarks, ModularDevLabs ported a 14-module headless KiCad 10 engine (`ports/stone-kicad/`) covering copper zones, the `.kicad_dru` custom rules DSL, 3D STEP AP214 (`17.84 ms`) and VRML 2.0 (`17.89 ms`) exporters, `.kicad_sym`/`.kicad_mod` library loaders, RS-274X Gerbers (`20.50 ms`), Excellon Drill (`16.77 ms`), and SVG export (`14.98 ms` 3-layer / `17.33 ms` full). `stone-kicad` is a headless CLI and C-FFI engine and does not replicate KiCad's wxWidgets/OpenGL desktop GUI.

On the deterministic KiCad 10 benchmark corpus (`docs/KICAD_BENCHMARK_RESULTS.md`), `stone-kicad` achieved `16/16` default Oracle Parity and `12/12` exact rule-for-rule `--all-rules` parity while finishing ahead of `-O3` C++20, Blood, and `kicad-cli`:

- **T3 100,000-track DRC (`--all-rules`, `451/451` exact parity):** `81.97 ms` (`76.94 ms` default) vs. C++20 `-O3` `160.59 ms`, Blood `503.63 ms`, and KiCad `6,194 ms`.
- **T4 20-sheet hierarchical ERC (`--all-rules`, `595/595` exact parity):** `11.10 ms` (`10.29 ms` default) vs. C++20 `20.01 ms`, Blood `58.76 ms`, and KiCad `1,089 ms`.
- **Memory and binary footprint:** `46.68 MB` peak RSS on T3 (vs. `141.99 MB` C++20, `286.26 MB` Blood, `784.64 MB` KiCad), `965 KB` stripped CLI binary, `378 KB` stripped shared library (`.so`), and zero errors under ASan+LSan+UBSan.

### Algebraic Effects, `extern "C"` FFI, Static Proofs, and Deterministic Memory

Stone 0.2.0 ships both scoped capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, including virtual-root `MemFs` and nested `FixedClock`) and resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`, `perform`, `handle ... with`, `resume(...)`). Native C interoperability is built into the language through first-class `extern "C" { fn ... }` declarations with `@sanctuary` purity enforcement.

Compile-time safety combines ownership and linear types (without lifetime annotations), the `Demonstratio` static contract prover, and an exhaustive BFS `verify` model checker. At runtime, Stone manages memory through deterministic RC-1 reference counting and scope drops, holding `2.42 MB` peak RSS and `0` GC sweeps across 200,000 allocation churn iterations.

### Self-Contained Post-Quantum Cryptography, Live PQ-TLS 1.3, and Zstandard

Without linking OpenSSL or `libzstd`, Stone's runtime (`runtime/stone_rt.c`) and pure-Stone `pkg/pqc/` provide inline x86-64 AES-NI AES-256-GCM at `998.43 MiB/s`, NIST FIPS 203 ML-KEM-768, WOTS+/XMSS, NIST FIPS 202 SHA3-256, live HTTPS hybrid Post-Quantum TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), and `55/55` bidirectional `zstd` CLI interoperability (`-1` through `-19`), passing ASan+LSan+UBSan cleanly.

**Security disclosure:** Stone's cryptographic and TLS 1.3 implementations pass NIST FIPS 202/203 and SP 800-38D Known Answer Tests, live public internet interoperability checks, and ASan+LSan+UBSan suites. An independent third-party human cryptographic audit is pending (see `SECURITY.md`).

---

## Technical Fact Sheet

- **Release:** Stone 0.2.0 (*Systems software built to last. Carved in Stone.*)
- **Organization:** ModularDevLabs
- **License:** MIT (`LICENSE`)
- **Repository:** `https://github.com/ModularDevLabs/stone`
- **Compiler:** 100% pure Stone (`compiler-stone/`, `0` `.rs` files, `0` Rust dependency, `2.86 MB` stripped)
- **LLVM 23 Fixed-Point SHA-256 (`seed.ll == stage2.ll == stage3.ll`):** `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20` (`16,395,634 B`, `814` functions, `0 B` diff)
- **Zero-LLVM Native Targets (`env -i`):** Linux `x86_64` ELF64 (`1,598 B` / `2,081 B`), Linux `ARM64` ELF64 (`2,920 B`), Windows 11 `x86_64` PE32+ (`2,560 B` / `3,072 B`), macOS `x86_64` Mach-O (`4,244 B`), Apple Silicon `ARM64` Mach-O (`16,628 B`)
- **Verification Gates:** `8/8` `compiler-stone/bootstrap.sh`, `100.00 / 100.00` `bench/hillclimb.py`, `65/65` `canon/`+`pkg/` modules, `1.5 ms` incremental check cache, `201-282 B` `wasm32`
- **KiCad 10 Benchmark (`ports/stone-kicad/`):** `81.97 ms` T3 `--all-rules` DRC (`451/451`), `11.10 ms` T4 `--all-rules` ERC (`595/595`), `17.84 ms` STEP AP214, `17.89 ms` VRML 2.0, `46.68 MB` peak RSS, `965 KB` CLI / `378 KB` `.so`
- **Media Assets:** `site/index.html`, `promo/stone_commercial.mp4` (45s 1080p HD), `promo/media-kit/`, `promo/astra-gtm/index.html`

## Verification Commands

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone

# 1. Pure LLVM 23 3-way fixed-point bootstrap (~90s, zero Rust)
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
