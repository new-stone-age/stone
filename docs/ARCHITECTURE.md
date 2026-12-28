# Stone Compiler Architecture

Stone `0.2.0` is 100% self-hosted in Stone (`0` `.rs` files, `0` `Cargo.toml`, `0` `Cargo.lock`). The compiler lives in `compiler-stone/` as six pure-Stone modules, lowers Stone ASTs directly to LLVM 23 IR (zero C11 is emitted for Stone source code), links against the standalone `runtime/stone_rt.c` OS/crypto runtime library, and also embeds five zero-LLVM direct machine-code backends for `x86_64` and `ARM64`.

---

## Modular Pure-Stone Compiler (`compiler-stone/`)

| Module | Responsibilities |
|---|---|
| `compiler-stone/main.stone` | Lexer (nested `/* */`, `${expr}` string interpolation, `"""..."""` multiline strings), flat-arena parser, multi-module loader, type/covenant checker, `extern "C"` FFI + `@sanctuary` transitive purity checker, capability office/steward verifier (`MemFs`, `FixedClock`), resumable 0/1/multi-shot algebraic effect handler lowering (`effect`/`perform`/`handle ... with`), CFG ownership/linear/NLL verifier, Demonstratio static prover, bounded BFS `verify` model checker, auto C11/C++20 `.h` header generator, optimizing direct LLVM 23 IR emitter (native & `wasm32`), zero-LLVM x86-64 ELF64 / PE32+ / Mach-O emitter, and `stone` CLI. |
| `compiler-stone/arm64.stone` | Direct zero-LLVM AArch64 (`ARM64`) instruction encoder (ARMv8 scalar `f64` FP, structs, dynamic `Vec<i64>` via `mmap` with OOB trap `EXIT=101`, Demonstratio div-check elision) emitting static Linux `aarch64` ELF64 and ad-hoc SHA-256 signed Apple Silicon Mach-O (`LC_CODE_SIGNATURE`). |
| `compiler-stone/driver.stone` | Native LLVM 23 build/run/test driver (`llvm-as`, `llvm-link`, `opt`, `llc`, `llvm-ar`, `wasm-ld`, `clang`), cached `runtime/stone_rt.c` bitcode/object builder, and content-addressed incremental check cache (`1.5 ms` cached hit). |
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
         |                          (use imports, canon/ + pkg/, 1.5 ms incremental check cache)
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
    - Emits pure LLVM 23 IR (0 C11 for Stone)          compiler-stone/arm64.stone (ARM64)
    - Links cached `runtime/stone_rt.c` bitcode        - `env -i`: 0 clang, 0 gcc, 0 ld,
    - `stone build` (exe, .so/.dylib/.dll, .a,           0 link.exe, 0 Xcode
      --emit-header .h, 201-282 B wasm32)              - Linux x86_64 & ARM64 ELF64
    - `stone run` & native `stone test`                - Windows 11 x86_64 PE32+ (.exe)
    - ASan / UBSan / TSan flags supported              - macOS x86_64 & ARM64 Mach-O
                                                         (ad-hoc SHA-256 LC_CODE_SIGNATURE)
```

---

## Pure LLVM 23 IR Bootstrap & 3-Way Fixed Point

Stone bootstraps without Rust or Cargo from a checked-in pure LLVM 23 IR seed:

1. **Seed (`bootstrap/stonec_seed.ll.gz`)**: `1.7 MB` gzipped (`16,395,634 B` uncompressed, `814` functions), produced directly by `compiler-stone/main.stone`.
2. **Stage 1**: `bootstrap/build-standalone.sh` (or `bootstrap\build-standalone.ps1` on Windows 11) decompresses `seed.ll`, compiles `runtime/stone_rt.c` once to LLVM bitcode (`stone_rt.bc`), links `seed.ll + stone_rt.bc` with `llvm-as` / `llvm-link` / `opt -O3` / `llc`, and produces `stone-stage1`.
3. **Stage 2**: `stone-stage1 emit-llvm compiler-stone/main.stone stage2.ll` compiles the compiler sources from scratch into `stage2.ll` and links `stone-stage2`.
4. **Stage 3 & Identity Check**: `stone-stage2 emit-llvm compiler-stone/main.stone stage3.ll` compiles the compiler again and checks `diff` and `sha256sum` across all three IR artifacts:

```text
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  seed.ll    (16,395,634 B, 814 fns)
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  stage2.ll  (16,395,634 B, 814 fns)
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  stage3.ll  (16,395,634 B, 814 fns)
```

The final stripped `stone` binary is **`2.86 MB`** (`2,999,800 B`, `15.7×` smaller than `blood 0.0.20`). Full zero-Rust verification runs in ~90 seconds via `sh bootstrap/build-standalone.sh`, and `bash compiler-stone/bootstrap.sh` executes all `8/8` stages (fixed point, compiler + core tests, multi-file LLVM app, `< 1 KB` `wasm32`, 5 zero-LLVM native targets, and `ports/stone-kicad/`).

---

## Standalone Runtime Library (`runtime/stone_rt.c`)

Stone emits zero C11 for Stone user or compiler code; all Stone source lowers directly to LLVM 23 IR (or direct x86-64/ARM64 machine code). `runtime/stone_rt.c` (`654 KB`) is a standalone C11 OS, memory, concurrency, cryptography, and compression runtime library compiled once to cached LLVM bitcode by `driver.stone` and linked into LLVM builds:

- **Memory Management**: Deterministic RC-1 reference counting and compiler-inserted scope drops, paired with an optional 64 MiB tracing mark-and-sweep cycle fallback (`2.42 MB` peak RSS and measured `0` GC sweeps across 200k churn; acyclic binaries can pass `--no-cycle-gc`).
- **Hash Maps & Sets**: Default `Map` and `Set` use 128-bit keyed SipHash-1-3 seeded from the OS CSPRNG at process initialization.
- **Steward Sandboxes**: Thread-local virtual-root `MemFs` path resolver (32 nested scopes, clamping `..` traversal at the sandbox root) and thread-local `FixedClock` stack (32 nested scopes).
- **Zero-Dependency Crypto, PQ-TLS 1.3 & Zstd**: Links only `libc` and `libm` (zero OpenSSL, zero `libzstd`), providing inline x86-64 AES-NI + PCLMULQDQ (`998.43 MiB/s`), NIST FIPS 203 ML-KEM-768, WOTS+/XMSS, NIST FIPS 202 SHA3-256, RFC 8446 hybrid PQ-TLS 1.3 (`X25519MLKEM768`), and RFC 8878 Zstandard (`55/55` bidirectional `zstd` CLI interop). Audited under ASan + LSan + UBSan (`0` errors, `0` leaks); independent third-party human cryptographic audit pending (`SECURITY.md`).
- **Parallelism**: Work-stealing `Parallel.reduce_i64`, `Parallel.reduce_f64`, and `Parallel.chunk_collect` over `pthread` / Win32 threads.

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

Every release passes all zero-Rust verification gates:
- `sh bootstrap/build-standalone.sh` (90s, 3-way LLVM 23 fixed point)
- `bash compiler-stone/bootstrap.sh` (`8/8` stages)
- `65/65` `canon/` (5) + `pkg/` (60) modules passing `stone test` (`0` failures)
- Pure-Stone regression suites in `tests/stone/` (`core_language`, `algebraic_effects`, `crypto_tls_zstd`, `memory_and_perf`, `verify_models`, `extern_c_ffi`)
- 14-module `ports/stone-kicad/` headless CLI/FFI benchmark and parity suite (`16/16` default + `12/12` `--all-rules` parity, ASan+LSan+UBSan clean; see `docs/KICAD_BENCHMARK_RESULTS.md`)
- `python3 bench/hillclimb.py` (**`100.00 / 100.00`**, logged in `docs/HILL_CLIMB_LOG.md`):
  1. **Correctness & Front-End (20 pts)**: Lexer, parser, typeck, generics, closures, covenants, derives, imports.
  2. **Ownership & Linearity Soundness (25 pts)**: Adversarial must-reject suite (use-after-move, double-move, partial-move, live-view conflict, dangling view return, aliased `mut`, linear leak, linear double-consume, sanctuary escape) plus ergonomic must-accept cases.
  3. **Effects & Demonstratio Static Proofs (15 pts)**: Office/steward wiring, algebraic effect handlers, failure exhaustiveness, and static proof rate (`0%` false proofs).
  4. **Native & WASM Performance (20 pts)**: Native LLVM 23 benchmark timings, proof-elision checks, `< 1 KB` `wasm32` output (`201–282 B`), and `1.5 ms` incremental check latency.
  5. **Suites & Petra Engine Integration (20 pts)**: End-to-end `stone build --release` and execution across `cathedral-cli`, `scriptorium`, `basilica-net`, and `engine/petra`.
