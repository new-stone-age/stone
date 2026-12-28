# `compiler-stone` — 100% Pure Self-Hosted Stone Compiler (`stone` v0.2.0)

Stone's **one and only compiler** (6 modules in `compiler-stone/`) paired with a **14-module freestanding runtime** (`runtime/`), written **100% in Stone** — **zero `.rs`, zero `.c`, zero `.h`, and zero Cargo files** in compiler, runtime, or bootstrap (`4.9 MB` stripped `bootstrap/bin/stone`, `9.2×` smaller than `blood 0.0.20` at `45.0 MB`).

`compiler-stone/` lowers Stone directly to **LLVM 23 IR** (native executables, shared `.so`/`.dylib`/`.dll`, static `.a` archives, and `201 B` WebAssembly `wasm32`) plus **5 zero-LLVM direct machine-code backends** (Linux x86-64/ARM64 ELF64, Windows 11 x86-64 PE32+, macOS x86-64/ARM64 Mach-O), with built-in **static ownership/linear/NLL checking**, **effect & steward verification**, **Demonstratio static proofs**, **bounded BFS `verify` model checking**, **compile-time `Ptr.target_os()` / `Ptr.target_arch()` branch pruning**, **inline LLVM 23 x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ intrinsics**, **auto C11/C++20 header generation**, **native `stone test` & `stone run`**, **incremental check caching (`1.9 ms`)**, **source formatter (`stone fmt`)**, **static linter (`stone lint`)**, and **JSON-RPC 2.0 LSP server (`stone lsp`)**.

## Modular Pure-Stone Architecture

| Module | Role |
|---|---|
| [`main.stone`](main.stone) | Lexer (incl. `"""..."""`), flat-arena parser, multi-module loader, type/effect/steward checker (`MemFs` virtual root + `FixedClock` stack), first-class `extern "C"` FFI, resumable single/multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`), ownership/linear/NLL verifier, Demonstratio prover, BFS `verify` model checker, auto C header emitter, optimizing Direct LLVM 23 IR backend (with compile-time `Ptr.target_os()`/`Ptr.target_arch()` pruning, inline AES-NI/PCLMULQDQ intrinsics, and native `--no-cycle-gc` wiring into `@main` via `stone_ll_set_no_cycle_gc(true)`), zero-LLVM x86-64 ELF64/PE32+/Mach-O backends (SSE2 `f64`, structs, `Vec<i64>`), and `stone` CLI |
| [`arm64.stone`](arm64.stone) | Direct zero-LLVM AArch64 (ARM64) instruction encoder (ARMv8 scalar `f64` FP, structs, dynamic `Vec<i64>` via `mmap`) + static Linux ARM64 ELF64 (live-verified under `qemu-aarch64-static`) + Apple Silicon ARM64 Mach-O (`LC_CODE_SIGNATURE` SHA-256 signed) |
| [`driver.stone`](driver.stone) | Pure-Stone LLVM 23 build/run/test driver (`llvm-as`, `llvm-link`, `opt`, `llc`, `llvm-ar`, `wasm-ld`), cached 14-module pure-Stone `runtime/rt.stone` (`--no-runtime`) bitcode/object builder (zero `.c`/`.h` files; calls OS `libc`/`libm`/`libpthread`, `libSystem`, and UCRT/Kernel32/Advapi32/Winsock2 directly via `extern "C"`), and content-hashed incremental check cache (`1.9 ms`) |
| [`fmt.stone`](fmt.stone) | Deterministic, idempotent, comment-preserving Stone formatter (`stone fmt [--check]`) |
| [`lint.stone`](lint.stone) | Comment/string-aware static linter (`stone lint [--json]` — unused vars, unnecessary `mut`, empty blocks, silent `catch`, `.clone()` in loops) |
| [`lsp.stone`](lsp.stone) | JSON-RPC 2.0 Language Server over stdio (`stone lsp` — diagnostics, hover, document symbols, lifecycle) |

## CLI Reference

```bash
stone version                                      # Print compiler version
stone check [--prove] [--no-cache] [--json] <file> # Type/ownership/linear/effect/Demonstratio check (+ 1.9 ms incremental cache)
stone verify [--json] <file>                       # Exhaustive bounded BFS model checker for all `verify` blocks
stone build <file> [-o OUT] [--release]            # Direct LLVM 23 native build (exe, shared, staticlib, llvm, wasm, elf, pe, macho)
  [--emit exe|shared|staticlib|llvm|wasm|elf|pe|macho|c]
  [--emit-header PATH] [--opt 0|1|2|3|s|z] [--lto off|thin|full] [--no-cycle-gc]
  [--asan|--ubsan|--tsan] [--target TRIPLE] [--json]
stone run <file> [-- args...]                      # Fast native LLVM compile & execute
stone test <file> [--json]                         # Native LLVM unit & property-test runner
stone fmt [--check] <file>                         # Deterministic source formatter
stone lint [--json] <file>                         # Static linter
stone lsp                                          # JSON-RPC 2.0 Language Server over stdio
```

`--no-cycle-gc` wires `stone_ll_set_no_cycle_gc(true)` natively into `@main`.

## Reproducible 8-Stage Zero-Rust, Zero-C Bootstrap

Run the entire 8-stage bootstrap from `bootstrap/stonec_seed.ll.gz` and `bootstrap/stone_rt_seed.ll.gz` (zero Rust and zero C files!):

```bash
PATH="/usr/bin:/bin:/home/linuxbrew/.linuxbrew/bin" bash compiler-stone/bootstrap.sh
```

### DOUBLE Pure LLVM 23 IR 3-Way Fixed-Point Proof (Compiler + Runtime)

```text
2cf13bd2ca88e6da9fe6b79f0eb20e02168c5ff2eaee878d91a03c1132e58cb9  seed.ll      (20,175,714 B, 859 fns, 2.1 MB gz)
2cf13bd2ca88e6da9fe6b79f0eb20e02168c5ff2eaee878d91a03c1132e58cb9  stage2.ll    (20,175,714 B, 859 fns)
2cf13bd2ca88e6da9fe6b79f0eb20e02168c5ff2eaee878d91a03c1132e58cb9  stage3.ll    (20,175,714 B, 859 fns)
3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e  rt_seed.ll   (4,255,298 B, 928 fns, 603 KB gz)
3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e  stage2_rt.ll (4,255,298 B, 928 fns)
3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e  stage3_rt.ll (4,255,298 B, 928 fns)
```

Verified cross-OS pure-Stone runtime seeds in `bootstrap/`:
- `stone_rt_seed_macos_arm64.ll.gz` (`598 KB` gz, `aarch64-apple-darwin`, `63` clean `libSystem` imports)
- `stone_rt_seed_macos_x64.ll.gz` (`603 KB` gz, `x86_64-apple-darwin`, `62` clean `libSystem` + `$INODE64` imports)
- `stone_rt_seed_windows.ll.gz` (`608 KB` gz, `x86_64-pc-windows-msvc`, `71` clean UCRT/Kernel32/Advapi32/Winsock2 imports, `0` POSIX leaks)
