# Stone Compiler Architecture

Stone `0.2.0` is 100% self-hosted in Stone (`0` `.rs`, `0` `.c`, `0` `.h`, `0` `Cargo.toml`, `0` `Cargo.lock` in compiler, runtime, or bootstrap). The compiler lives in `compiler-stone/` as 6 pure-Stone modules, the freestanding runtime lives in `runtime/` as 14 pure-Stone modules, and the compiler lowers Stone ASTs directly to LLVM 23 IR (calling OS system libraries directly via `extern "C"` with compile-time `Ptr.target_os()` / `Ptr.target_arch()` branch pruning) while also embedding 5 zero-LLVM direct machine-code backends for `x86_64` and `ARM64`.

---

## Modular Pure-Stone Compiler (`compiler-stone/`)

| Module | Responsibilities |
|---|---|
| `compiler-stone/main.stone` | Lexer (nested `/* */`, `${expr}` string interpolation, `"""..."""` multiline strings), flat-arena parser, multi-module loader, type/covenant checker, `extern "C"` FFI + `@sanctuary` transitive purity checker, capability office/steward verifier (`MemFs`, `FixedClock`), resumable 0/1/multi-shot algebraic effect handler lowering (`effect`/`perform`/`handle ... with`), CFG ownership/linear/NLL verifier, Demonstratio static prover, bounded BFS `verify` model checker, auto C11/C++20 `.h` header generator, optimizing direct LLVM 23 IR emitter (native & `wasm32`, compile-time `Ptr.target_os()`/`Ptr.target_arch()` pruning, inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ intrinsics, and `--no-cycle-gc` wired natively into `@main` via `stone_ll_set_no_cycle_gc(true)`), zero-LLVM x86-64 ELF64 / PE32+ / Mach-O emitter, and `stone` CLI. |
| `compiler-stone/arm64.stone` | Direct zero-LLVM AArch64 (`ARM64`) instruction encoder (ARMv8 scalar `f64` FP, structs, dynamic `Vec<i64>` via `mmap` with OOB trap `EXIT=101`, Demonstratio div-check elision) emitting static Linux `aarch64` ELF64 and ad-hoc SHA-256 signed Apple Silicon Mach-O (`LC_CODE_SIGNATURE`). |
| `compiler-stone/driver.stone` | Native LLVM 23 build/run/test driver (`llvm-as`, `llvm-link`, `opt`, `llc`, `llvm-ar`, `wasm-ld`, `clang`), cached 14-module pure-Stone `runtime/rt.stone` (`--no-runtime`) bitcode/object builder (zero `.c`/`.h` files), and content-addressed incremental check cache (`1.9 ms` cached hit). |
| `compiler-stone/fmt.stone` | Deterministic, idempotent, comment-preserving source formatter (`stone fmt [--check]`). |
| `compiler-stone/lint.stone` | Comment- and string-aware static linter (`stone lint [--json]`). |
| `compiler-stone/lsp.stone` | JSON-RPC 2.0 Language Server over stdio (`stone lsp` — diagnostics, hover, document symbols). |

---

## Compilation Pipeline

```text
  .stone source files (+ package.stone / workspace.stone)
         |
         v
  [1. Lexer & Flat-Arena Parser]    compiler-stone/main.stone
         |                          (nested /* */, ${expr}, """...""", full AST arenas)
         v
  [2. Module Loader & Check Cache]  compiler-stone/main.stone + driver.stone
         |                          (use imports, canon/ + pkg/, 1.9 ms incremental check cache)
         v
  [3. Type, Covenant & FFI Check]   compiler-stone/main.stone
         |                          (local inference, generics, @derive, operators, extern "C")
         v
  [4. Effects, Stewards & Purity]   compiler-stone/main.stone
         |                          (office/steward/entrust, MemFs, FixedClock,
         |                           effect/perform/handle ... with, transitive @sanctuary)
         v
  [5. Ownership, Linearity & NLL]   compiler-stone/main.stone
         |                          (CFG dataflow: move, partial move, live view, alias, linear)
         v
  [6. Demonstratio & BFS verify]    compiler-stone/main.stone
         |                          (static div-zero/contract proofs + check elision;
         |                           exhaustive BFS model checker, fails closed INCONCLUSIVE)
         |
         +----------------------------------------------------+
         |                                                    |
         v                                                    v
  [7a. Direct LLVM 23 IR Backend]                    [7b. Zero-LLVM Direct Machine Code]
    compiler-stone/main.stone + driver.stone           compiler-stone/main.stone (x86_64)
    - Emits pure LLVM 23 IR (0 .c/.h files)            compiler-stone/arm64.stone (ARM64)
    - Links cached pure-Stone runtime/*.stone          - `env -i`: 0 clang, 0 gcc, 0 ld,
      bitcode (`--no-runtime`)                           0 link.exe, 0 Xcode
    - `stone build` (exe, .so/.dylib/.dll, .a,         - Linux x86_64 & ARM64 ELF64
      --emit-header .h, 201 B wasm32)                  - Windows 11 x86_64 PE32+ (.exe)
    - `stone run` & native `stone test`                - macOS x86_64 & ARM64 Mach-O
    - ASan / UBSan / TSan flags supported                (ad-hoc SHA-256 LC_CODE_SIGNATURE)
```

---

## Pure LLVM 23 IR Bootstrap & DOUBLE 3-Way Fixed Point

Stone bootstraps without Rust, Cargo, or C files from checked-in pure LLVM 23 IR seeds for **BOTH** the compiler and the pure-Stone runtime:

1. **Compiler Seed (`bootstrap/stonec_seed.ll.gz`)**: `2.1 MB` gzipped (`20,332,893 B` raw, `861` functions), produced directly by `compiler-stone/main.stone`.
2. **Linux Runtime Seed (`bootstrap/stone_rt_seed.ll.gz`)**: `603 KB` gzipped (`4,255,298 B` raw, `928` functions), produced directly from `runtime/rt.stone` (`--no-runtime`).
3. **Cross-OS Runtime Seeds** (all cross-compiled & OS-import verified via `llvm-as`/`llvm-link`/`opt`/`llc` to native Mach-O / COFF `.obj`):
   - `bootstrap/stone_rt_seed_macos_arm64.ll.gz` (`598 KB` gz, `aarch64-apple-darwin`, `63` clean `libSystem` imports)
   - `bootstrap/stone_rt_seed_macos_x64.ll.gz` (`603 KB` gz, `x86_64-apple-darwin`, `62` clean `libSystem` + `$INODE64` imports)
   - `bootstrap/stone_rt_seed_windows.ll.gz` (`608 KB` gz, `x86_64-pc-windows-msvc`, `71` clean UCRT/Kernel32/Advapi32/Winsock2 imports, `0` POSIX leaks)
4. **Stage 1 → Stage 2 → Stage 3 Identity Check**: `bootstrap/build-standalone.sh` (or `bootstrap\build-standalone.ps1` on Windows 11) links `seed.ll` + the OS runtime seed with `llvm-as` / `llvm-link` / `opt -O3` / `llc` into `stone-stage1`, then compiles both `compiler-stone/main.stone` and `runtime/rt.stone` (`--no-runtime`) through Stage 2 and Stage 3 and verifies `0 B` diff across all six IR artifacts:

```text
cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1  seed.ll      (20,332,893 B, 861 fns)
cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1  stage2.ll    (20,332,893 B, 861 fns)
cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1  stage3.ll    (20,332,893 B, 861 fns)
3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e  rt_seed.ll   (4,255,298 B, 928 fns)
3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e  stage2_rt.ll (4,255,298 B, 928 fns)
3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e  stage3_rt.ll (4,255,298 B, 928 fns)
```

The final stripped `bootstrap/bin/stone` binary is **`5.7 MB`** (`7.9×` smaller than `blood 0.0.20` at `45.0 MB`). Full zero-Rust, zero-C verification runs via `sh bootstrap/build-standalone.sh`, and `bash compiler-stone/bootstrap.sh` executes all `8/8` stages (DOUBLE fixed point, compiler + core tests, multi-file LLVM app, `201 B` `wasm32`, 5 zero-LLVM native targets, and `ports/stone-kicad/`).

---

## Pure-Stone Freestanding Runtime (`runtime/`)

Stone's entire runtime is written in **100% freestanding Stone** (`0` `.c`, `0` `.h`, `0` `.rs` files) across 14 modules in `runtime/`: `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, and `zstd.stone`. Following the Rust/Zig/Go/Blood OS-ABI model, `runtime/ffi.stone` calls OS `libc`/`libm`/`libpthread` (Linux), `libSystem` (macOS ARM64/x86-64), and UCRT/Kernel32/Advapi32/Winsock2 (Windows 11) directly via `extern "C"` with compile-time `Ptr.target_os()` / `Ptr.target_arch()` branch pruning. `driver.stone` compiles `runtime/rt.stone` (`--no-runtime`) once to cached LLVM bitcode and links it into LLVM builds:

- **Memory Management (`mem.stone`, `val.stone`, `obj.stone`)**: Deterministic RC-1 reference counting and compiler-inserted scope drops, paired with an optional 64 MiB tracing mark-and-sweep cycle fallback (`2.42 MB` peak RSS and measured `0` GC sweeps across 200k churn; acyclic binaries can pass `--no-cycle-gc`, wired natively into `@main` via `stone_ll_set_no_cycle_gc(true)`).
- **Hash Maps & Sets (`map.stone`)**: Default `Map` and `Set` use 128-bit keyed SipHash-1-3 seeded from the OS CSPRNG at process initialization.
- **Steward Sandboxes (`offices.stone`)**: Thread-local virtual-root `MemFs` path resolver (`stone_ll_memfs_resolve`, 32 nested scopes, clamping `..` traversal at the sandbox root) and thread-local `FixedClock` stack (32 nested scopes).
- **Zero-Dependency Pure-Stone Crypto, PQ-TLS 1.3 & Zstd (`crypto.stone`, `net_media.stone`, `zstd.stone`)**: Zero OpenSSL, zero `libzstd`. Uses inline LLVM 23 x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ intrinsics (`Ptr.cpu_has_aesni()` runtime `cpuid` dispatch + portable software fallback) achieving **`2,695.44 MiB/s` raw AES-256-GCM encrypt** and **`3,246.39 MiB/s` raw decrypt** (256 MiB, `2.7×` faster than the retired C runtime; `307.58 MiB/s` high-level hex-string API), alongside NIST FIPS 202/203/SP 800-38D KATs (SHA3-256, ML-KEM-768, AES-256-GCM), WOTS+/XMSS, RFC 8446 hybrid PQ-TLS 1.3 (`X25519MLKEM768`, tested live against `example.com` HTTP 200 and `cloudflare.com` HTTP 301), and RFC 8878 Zstandard (`55/55` bidirectional `zstd` CLI interop across `-1`..`-19`). Independent third-party human cryptographic audit pending (`SECURITY.md`).
- **Parallelism (`parallel.stone`)**: Work-stealing `Parallel.reduce_i64`, `Parallel.reduce_f64`, and `Parallel.chunk_collect` over `pthread` / Win32 threads.

---

## Direct Zero-LLVM Native Machine-Code Backends

Both `main.stone` (`x86_64`) and `arm64.stone` (`ARM64`) emit standalone, executable binary formats directly from Stone ASTs under `env -i` (no `clang`, `gcc`, `ld`, `link.exe`, or Xcode). All five targets support `const`, `if`-expressions, `match`, `mut`, `>6`/`>8` stack arguments, IEEE-754 `f64` (SSE2 on x86-64, ARMv8 scalar FP on ARM64), structs, dynamic `Vec<i64>` (`mmap` on POSIX / `VirtualAlloc` IAT on Windows) with out-of-bounds trap (`EXIT=101`), zero-libc `Stdio.println(f64)`, and Demonstratio division-check elision:

| CLI Subcommand | Target & Format | Verified Size | Live Verification |
|---|---|---|---|
| `stone emit-elf` | Linux `x86_64` ELF64 | `1,598 B` (`native_hello`) / `2,081 B` (full) | Live Linux x86-64 (`EXIT=0` / OOB `101`) |
| `stone emit-arm64-elf` | Linux `ARM64` (`aarch64`) ELF64 | `2,920 B` (`625` insns, `0` invalid opcodes) | Live via `qemu-aarch64-static` (`EXIT=0` / OOB `101`) |
| `stone emit-pe` | Windows 11 `x86_64` PE32+ `.exe` | `2,560 B` (`native_hello`) / `3,072 B` (full w/ `VirtualAlloc`) | Live on Windows 11 Home Build 26300 (`EXIT=0` / OOB `101`) |
| `stone emit-macho` | macOS `x86_64` Mach-O | `4,244 B` | Live on macOS 26.7.4 (`25G429`) + `codesign --verify --verbose=4` (`valid on disk`) |
| `stone emit-arm64-macho` | Apple Silicon `ARM64` Mach-O | `16,628 B` (`0` invalid opcodes) | `codesign --verify --verbose=4` on macOS 26.7.4 (`valid on disk`, `4/4` SHA-256 slots) |

---

## Verification Gates & Hill-Climbing Fitness Rubric

Every release passes all zero-Rust, zero-C verification gates:
- `sh bootstrap/build-standalone.sh` (DOUBLE 3-way LLVM 23 fixed point, `0 B` diff)
- `bash compiler-stone/bootstrap.sh` (`8/8` stages)
- `65/65` `canon/` (5) + `pkg/` (60) modules passing `stone test` (`0` failures)
- `9/9` pure-Stone suites in `tests/stone/*.stone` (`47/47` tests + `3/3` BFS `verify` models: `core_language`, `algebraic_effects`, `crypto_tls_zstd`, `memory_and_perf`, `verify_models`, `extern_c_ffi`, `freestanding_ptr`, `simd_bitops_inline`, `audit_regressions`)
- 14-module `ports/stone-kicad/` headless CLI/FFI benchmark and parity suite (`16/16` default + `12/12` `--all-rules` parity, ASan+LSan+UBSan clean; see `docs/KICAD_BENCHMARK_RESULTS.md`)
- `python3 bench/hillclimb.py` (**`100.00 / 100.00`**, logged in `docs/HILL_CLIMB_LOG.md`):
  1. **Correctness & Front-End (20 pts)**: Lexer, parser, typeck, generics, closures, covenants, derives, imports.
  2. **Ownership & Linearity Soundness (25 pts)**: Adversarial must-reject suite (use-after-move, double-move, partial-move, live-view conflict, dangling view return, aliased `mut`, linear leak, linear double-consume, sanctuary escape) plus ergonomic must-accept cases.
  3. **Effects & Demonstratio Static Proofs (15 pts)**: Office/steward wiring, algebraic effect handlers, failure exhaustiveness, and static proof rate (`0%` false proofs).
  4. **Native & WASM Performance (20 pts)**: Native LLVM 23 benchmark timings, proof-elision checks, `< 1 KB` `wasm32` output (`201 B`), and `1.9 ms` incremental check latency.
  5. **Suites & Petra Engine Integration (20 pts)**: End-to-end `stone build --release` and execution across `cathedral-cli`, `scriptorium`, `basilica-net`, and `engine/petra`.
