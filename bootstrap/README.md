# Stone 100% Pure Self-Hosted Zero-Rust, Zero-C Bootstrap (`bootstrap/`)

Build, verify, and run Stone's **100% pure self-hosted compiler (`stone` v0.2.0, `16` modules in `compiler-stone/`, `6.55 MiB` / `6,863,632 B` stripped — `6.6×` smaller than `blood 0.0.20` at `42.9 MiB` / `45.0 MB`) AND 14-module 100% pure-Stone freestanding runtime (`runtime/*.stone`, `1,072` Stone fns)** across **Linux, macOS, and Windows 11** with **zero `.rs`, zero `.c`, zero `.h`, and zero Cargo files** in compiler, runtime, or bootstrap — bootstrapping directly from the auditable pure LLVM 23 IR seeds (`bootstrap/stonec_seed.ll.gz` + OS-specific runtime seeds).

## Contents

- [`stonec_seed.ll.gz`](stonec_seed.ll.gz) — Deterministic pure LLVM 23 IR compiler seed (`2.86 MiB` / `2,996,142 B` gzipped, `27,306,801 B` / `26.04 MiB` raw, `1,185` `define` functions, `283` `declare`s), emitted directly by `compiler-stone/main.stone` and bit-for-bit identical to Stage 2 & Stage 3 (`seed.ll == stage2.ll == stage3.ll`).
- [`stone_rt_seed.ll.gz`](stone_rt_seed.ll.gz) — Deterministic pure LLVM 23 IR Linux x86-64 runtime seed (`686.3 KiB` / `702,811 B` gzipped, `4,822,242 B` / `4.60 MiB` raw, `964` `define` functions, `68` `declare`s = `62` OS externs + `6` LLVM intrinsics), emitted directly from the 14 pure-Stone freestanding modules (`runtime/rt.stone`, `--no-runtime`) and bit-for-bit identical to Stage 2 & Stage 3 (`rt_seed.ll == stage2_rt.ll == stage3_rt.ll`).
- [`stone_rt_seed_linux_arm64.ll.gz`](stone_rt_seed_linux_arm64.ll.gz) — Cross-compiled & OS-import verified Linux ARM64 runtime seed (`682.2 KiB` / `698,571 B` gzipped, `4,790,462 B` / `4.57 MiB` raw, `950` `define` functions, `65` `declare`s = `62` OS externs + `3` LLVM intrinsics, `aarch64-unknown-linux-gnu`, native ELF `.o` verified via `llvm-as`/`opt`/`llc`).
- [`stone_rt_seed_macos_arm64.ll.gz`](stone_rt_seed_macos_arm64.ll.gz) — Cross-compiled & OS-import verified macOS Apple Silicon runtime seed (`681.8 KiB` / `698,132 B` gzipped, `4,788,316 B` / `4.57 MiB` raw, `950` `define` functions, `64` `declare`s = `61` clean `libSystem` imports + `3` LLVM intrinsics, `aarch64-apple-darwin`, variadic `@open`/`@fcntl`, native Mach-O `.o` verified via `llvm-as`/`opt`/`llc`).
- [`stone_rt_seed_macos_x64.ll.gz`](stone_rt_seed_macos_x64.ll.gz) — Cross-compiled & OS-import verified macOS x86-64 runtime seed (`686.0 KiB` / `702,453 B` gzipped, `4,820,165 B` / `4.60 MiB` raw, `964` `define` functions, `67` `declare`s = `61` clean `libSystem` + `$INODE64` imports + `6` LLVM intrinsics, `x86_64-apple-darwin`, native Mach-O `.o` verified via `llvm-as`/`opt`/`llc`).
- [`stone_rt_seed_windows.ll.gz`](stone_rt_seed_windows.ll.gz) — Cross-compiled & OS-import verified Windows 11 runtime seed (`692.0 KiB` / `708,619 B` gzipped, `4,851,028 B` / `4.63 MiB` raw, `964` `define` functions, `73` `declare`s = `67` clean UCRT/Kernel32/Advapi32/Crypt32/Winsock2 imports + `6` LLVM intrinsics, `0` POSIX leaks, `x86_64-pc-windows-msvc`, native COFF `.obj` verified via `llvm-as`/`opt`/`llc`).
- [`build-standalone.sh`](build-standalone.sh) — Zero-Rust, Zero-C 5-step POSIX `sh` LLVM 23 bootstrap for **Linux and macOS** (DOUBLE 3-way LLVM 23 fixed-point proof + direct LLVM/Wasm32 + zero-LLVM x86-64 ELF64, PE32+, and Mach-O verification).
- [`build-standalone.ps1`](build-standalone.ps1) — Zero-Rust, Zero-C PowerShell LLVM bootstrap for **Windows 11**.
- [`stone-standalone`](stone-standalone) — Direct wrapper forwarding to `bootstrap/bin/stone`.
- `.gitignore` — Excludes `bin/` so locally built compiler binaries are never checked into git.

## Quick Start (Zero Rust — Zero C Runtime)

### Linux & macOS

```sh
# Prove 100% Zero-Rust & Zero-C independence (no rustc/cargo on PATH; 0 .rs, 0 .c, 0 .h in compiler, runtime, or bootstrap):
PATH="/usr/bin:/bin:/home/linuxbrew/.linuxbrew/bin" sh bootstrap/build-standalone.sh

# Now use the pure-Stone compiler directly (6.55 MiB / 6,863,632 B stripped; --no-cycle-gc wires stone_ll_set_no_cycle_gc(true) into @main):
./bootstrap/bin/stone version
./bootstrap/bin/stone check --prove compiler-stone/main.stone
./bootstrap/bin/stone check compiler-stone/package.stone   # also accepts Package { ... } manifests or package dirs
./bootstrap/bin/stone test tests/stone/core_language.stone
./bootstrap/bin/stone build --release --no-cycle-gc ports/stone-kicad/src/main.stone -o stone-kicad
./bootstrap/bin/stone build --release --emit wasm compiler-stone/examples/wasm_math.stone -o wasm_math.wasm
./bootstrap/bin/stone emit-elf compiler-stone/examples/native_hello.stone native_hello
./bootstrap/bin/stone fmt --check compiler-stone/fmt.stone
./bootstrap/bin/stone lint compiler-stone/lint.stone
./bootstrap/bin/stone lsp
```

### Windows 11 (PowerShell)

```powershell
powershell -ExecutionPolicy Bypass -File bootstrap\build-standalone.ps1
.\bootstrap\bin\stone.exe version
.\bootstrap\bin\stone.exe emit-pe compiler-stone\examples\native_hello.stone native_hello.exe
```

## DOUBLE 3-Way Fixed-Point & Seed Provenance

Every bootstrap run verifies bit-for-bit LLVM 23 IR identity (`0 B` diff) for **BOTH** the compiler AND the runtime, with OS system libraries (`libc`/`libm`/`libpthread` on Linux, `libSystem` on macOS, UCRT/Kernel32/Advapi32/Crypt32/Winsock2 on Windows 11) called directly via `extern "C"` and compile-time `Ptr.target_os()` / `Ptr.target_arch()` branch pruning:

```text
# Uncompressed LLVM 23 IR SHA-256 digests (0 B diff across all 3 stages)
c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb  seed.ll                      (27,306,801 B, 1,185 fns)
c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb  stage2.ll                    (27,306,801 B, 1,185 fns)
c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb  stage3.ll                    (27,306,801 B, 1,185 fns)
7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c  rt_seed.ll                   (4,822,242 B, 964 fns)
7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c  stage2_rt.ll                 (4,822,242 B, 964 fns)
7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c  stage3_rt.ll                 (4,822,242 B, 964 fns)
8318e9af675512afe3669732bd1c76ef4c28ab3a78454bb91a07cb6fd6af60b5  rt_seed_linux_arm64.ll       (4,790,462 B, 950 fns)
093410a98cd55e0c38c19a0f9610f73745f9437bbab5b1fce5bc6d06d8a2509  rt_seed_macos_arm64.ll       (4,788,316 B, 950 fns)
900383efe477020faf8d95d017d6b6d0c4c4daabe8a57fbc7005ce24cd7ca616  rt_seed_macos_x64.ll         (4,820,165 B, 964 fns)
6046b320bf7b91226f0b4d50ee1da782b5c7d71527d37afdb8660b4d1021ae9f  rt_seed_windows.ll           (4,851,028 B, 964 fns)

# Committed .ll.gz SHA-256 digests
40f87219ccda601c34f6366c9d41a00ef638f9ee8005d8ef90e4744795d921e4  stonec_seed.ll.gz               (2,996,142 B)
b809925ccd79e5f95b2f62989161156c87d23acfbfe120d375c58ee85a19fc17  stone_rt_seed.ll.gz             (702,811 B)
6e17d2b06f238f8b4873d5dee6740b575c963546caee66df6ed794d1f02ac7d6  stone_rt_seed_linux_arm64.ll.gz (698,571 B)
d0f4fab3332212ca16d78e67dde0cedcb668e0b2dd4a47167ed41f2574be1bc2  stone_rt_seed_macos_arm64.ll.gz (698,132 B)
bf00a0597bab053050c097832c9c56ea53129b195de272fceb3e9f7a42cce3b4  stone_rt_seed_macos_x64.ll.gz   (702,453 B)
ddaa76c57c45b39c114a7b65ed0962ec25b6cb943bb5db0856bff52ea42b37b8  stone_rt_seed_windows.ll.gz     (708,619 B)
```
