# Stone 100% Pure Self-Hosted Zero-Rust Bootstrap (`bootstrap/`)

Build, verify, and run Stone's **100% pure self-hosted compiler (`stone` v0.2.0)** across **Linux, macOS, and Windows 11** with **zero Rust, zero Cargo, and zero C11 emitted for Stone code** — bootstrapping directly from the auditable pure LLVM 23 IR seed (`bootstrap/stonec_seed.ll.gz`) and the standalone runtime library (`runtime/stone_rt.c`).

## Contents

- [`stonec_seed.ll.gz`](stonec_seed.ll.gz) — Deterministic, auditable pure LLVM 23 IR bootstrap seed (`1.7 MB` gzipped, `16,395,634 B` uncompressed, 814 functions), emitted directly by `compiler-stone/main.stone` and bit-for-bit identical to Stage 2 & Stage 3 (`seed.ll == stage2.ll == stage3.ll`).
- [`build-standalone.sh`](build-standalone.sh) — Zero-Rust 5-step POSIX `sh` LLVM 23 bootstrap for **Linux and macOS** (3-way LLVM 23 fixed-point proof + direct LLVM/Wasm32 + zero-LLVM x86-64 ELF64, PE32+, and Mach-O verification).
- [`build-standalone.ps1`](build-standalone.ps1) — Zero-Rust PowerShell LLVM bootstrap for **Windows 11** (expands `stonec_seed.ll.gz`, links `runtime\stone_rt.c`, proves SHA-256 fixed point, and executes direct x64 PE32+ `.exe`).
- [`stone-standalone`](stone-standalone) — Direct wrapper forwarding to `bootstrap/bin/stone`.
- `.gitignore` — Excludes `bin/` so locally built compiler binaries are never checked into git.

## Quick Start (Zero Rust — Zero Cargo)

### Linux & macOS

```sh
# Prove 100% Zero-Rust independence (no rustc/cargo on PATH):
PATH="/usr/bin:/bin:/home/linuxbrew/.linuxbrew/bin" sh bootstrap/build-standalone.sh

# Now use the pure-Stone compiler directly:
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

## 3-Way Fixed-Point & Seed Provenance

Every bootstrap run verifies bit-for-bit LLVM 23 IR identity:

```text
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  seed.ll
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  stage2.ll
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  stage3.ll
```
