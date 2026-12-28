# Stone 100% Pure Self-Hosted Zero-Rust, Zero-C Bootstrap (`bootstrap/`)

Build, verify, and run Stone's **100% pure self-hosted compiler (`stone` v0.2.0, `4.9 MB` stripped — `9.2×` smaller than `blood 0.0.20`) AND 14-module 100% pure-Stone freestanding runtime (`runtime/*.stone`)** across **Linux, macOS, and Windows 11** with **zero `.rs`, zero `.c`, zero `.h`, and zero Cargo files** in compiler, runtime, or bootstrap — bootstrapping directly from the auditable pure LLVM 23 IR seeds (`bootstrap/stonec_seed.ll.gz` + OS-specific runtime seeds).

## Contents

- [`stonec_seed.ll.gz`](stonec_seed.ll.gz) — Deterministic pure LLVM 23 IR compiler seed (`2.0 MB` gzipped, `18,719,606 B` raw, `843` functions), emitted directly by `compiler-stone/main.stone` and bit-for-bit identical to Stage 2 & Stage 3 (`seed.ll == stage2.ll == stage3.ll`).
- [`stone_rt_seed.ll.gz`](stone_rt_seed.ll.gz) — Deterministic pure LLVM 23 IR Linux x86-64 runtime seed (`584 KB` gzipped, `4,130,927 B` raw, `910` functions), emitted directly from the 14 pure-Stone freestanding modules (`runtime/rt.stone`, `--no-runtime`) and bit-for-bit identical to Stage 2 & Stage 3 (`rt_seed.ll == stage2_rt.ll == stage3_rt.ll`).
- [`stone_rt_seed_linux_arm64.ll.gz`](stone_rt_seed_linux_arm64.ll.gz) — Cross-compiled & OS-import verified Linux ARM64 runtime seed (`580 KB` gzipped, `4,099,652 B` raw, `aarch64-unknown-linux-gnu`, native ELF `.o` verified via `llvm-as`/`opt`/`llc`).
- [`stone_rt_seed_macos_arm64.ll.gz`](stone_rt_seed_macos_arm64.ll.gz) — Cross-compiled & OS-import verified macOS Apple Silicon runtime seed (`580 KB` gzipped, `4,097,935 B` raw, `aarch64-apple-darwin`, variadic `@open` + clean `libSystem` imports, native Mach-O `.o` verified via `llvm-as`/`opt`/`llc`).
- [`stone_rt_seed_macos_x64.ll.gz`](stone_rt_seed_macos_x64.ll.gz) — Cross-compiled & OS-import verified macOS x86-64 runtime seed (`584 KB` gzipped, `4,129,270 B` raw, `x86_64-apple-darwin`, clean `libSystem` + `$INODE64` imports, native Mach-O `.o` verified via `llvm-as`/`opt`/`llc`).
- [`stone_rt_seed_windows.ll.gz`](stone_rt_seed_windows.ll.gz) — Cross-compiled & OS-import verified Windows 11 runtime seed (`589 KB` gzipped, `4,154,794 B` raw, `x86_64-pc-windows-msvc`, clean UCRT/Kernel32/Advapi32/Crypt32/Winsock2 imports, `0` POSIX leaks, native COFF `.obj` verified via `llvm-as`/`opt`/`llc`).
- [`build-standalone.sh`](build-standalone.sh) — Zero-Rust, Zero-C 5-step POSIX `sh` LLVM 23 bootstrap for **Linux and macOS** (DOUBLE 3-way LLVM 23 fixed-point proof + direct LLVM/Wasm32 + zero-LLVM x86-64 ELF64, PE32+, and Mach-O verification).
- [`build-standalone.ps1`](build-standalone.ps1) — Zero-Rust, Zero-C PowerShell LLVM bootstrap for **Windows 11**.
- [`stone-standalone`](stone-standalone) — Direct wrapper forwarding to `bootstrap/bin/stone`.
- `.gitignore` — Excludes `bin/` so locally built compiler binaries are never checked into git.

## Quick Start (Zero Rust — Zero C Runtime)

### Linux & macOS

```sh
# Prove 100% Zero-Rust & Zero-C independence (no rustc/cargo on PATH; 0 .rs, 0 .c, 0 .h in compiler, runtime, or bootstrap):
PATH="/usr/bin:/bin:/home/linuxbrew/.linuxbrew/bin" sh bootstrap/build-standalone.sh

# Now use the pure-Stone compiler directly (4.9 MB stripped; --no-cycle-gc wires stone_ll_set_no_cycle_gc(true) into @main):
./bootstrap/bin/stone version
./bootstrap/bin/stone check --prove compiler-stone/main.stone
./bootstrap/bin/stone test tests/stone/core_language.stone
./bootstrap/bin/stone build --release --no-cycle-gc ports/stone-kicad/src/main.stone -o stone-kicad
./bootstrap/bin/stone build --emit wasm compiler-stone/examples/wasm_math.stone -o wasm_math.wasm
./bootstrap/bin/stone build --emit elf compiler-stone/examples/native_hello.stone -o native_hello
./bootstrap/bin/stone fmt --check compiler-stone/fmt.stone
./bootstrap/bin/stone lint compiler-stone/lint.stone
./bootstrap/bin/stone lsp
```

### Windows 11 (PowerShell)

```powershell
powershell -ExecutionPolicy Bypass -File bootstrap\build-standalone.ps1
.\bootstrap\bin\stone.exe version
.\bootstrap\bin\stone.exe build --emit pe compiler-stone\examples\native_hello.stone -o native_hello.exe
```

## DOUBLE 3-Way Fixed-Point & Seed Provenance

Every bootstrap run verifies bit-for-bit LLVM 23 IR identity (`0 B` diff) for **BOTH** the compiler AND the runtime, with OS system libraries (`libc`/`libm`/`libpthread` on Linux, `libSystem` on macOS, UCRT/Kernel32/Advapi32/Winsock2 on Windows 11) called directly via `extern "C"` and compile-time `Ptr.target_os()` / `Ptr.target_arch()` branch pruning:

```text
4267a66f96e5d2111238d5fd2fe6e7bd536f9441c6de36e071c0f83512ad3bd8  seed.ll      (18,719,606 B, 843 fns)
4267a66f96e5d2111238d5fd2fe6e7bd536f9441c6de36e071c0f83512ad3bd8  stage2.ll    (18,719,606 B, 843 fns)
4267a66f96e5d2111238d5fd2fe6e7bd536f9441c6de36e071c0f83512ad3bd8  stage3.ll    (18,719,606 B, 843 fns)
83a6ef9179bff64d625d81b7299d23029cdb82cbda17b33b60086a7bccf91f27  rt_seed.ll   (4,130,927 B, 910 fns)
83a6ef9179bff64d625d81b7299d23029cdb82cbda17b33b60086a7bccf91f27  stage2_rt.ll (4,130,927 B, 910 fns)
83a6ef9179bff64d625d81b7299d23029cdb82cbda17b33b60086a7bccf91f27  stage3_rt.ll (4,130,927 B, 910 fns)
```
