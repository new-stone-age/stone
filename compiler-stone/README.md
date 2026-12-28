# `compiler-stone` — 100% Pure Self-Hosted Stone Compiler (`stone` v0.2.0)

Stone's **one and only compiler**, written **100% in Stone** — **zero Rust, zero Cargo, and zero C11 emitted for Stone code**.

`compiler-stone/` lowers Stone directly to **LLVM 23 IR** (native executables, shared `.so`/`.dylib`/`.dll`, static `.a` archives, and `< 1 KB` WebAssembly `wasm32`) plus **direct zero-LLVM x86-64 ELF64 / PE32+ / Mach-O machine-code emission**, with built-in **static ownership/linear/NLL checking**, **effect & steward verification**, **Demonstratio static proofs**, **bounded BFS `verify` model checking**, **auto C11/C++20 header generation**, **native `stone test` & `stone run`**, **incremental check caching**, **source formatter (`stone fmt`)**, **static linter (`stone lint`)**, and **JSON-RPC 2.0 LSP server (`stone lsp`)**.

## Modular Pure-Stone Architecture

| Module | Role |
|---|---|
| [`main.stone`](main.stone) | Lexer (incl. `"""..."""`), flat-arena parser, multi-module loader, type/effect/steward checker (`MemFs` virtual root + `FixedClock` stack), first-class `extern "C"` FFI, resumable single/multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`), ownership/linear/NLL verifier, Demonstratio prover, BFS `verify` model checker, auto C header emitter, optimizing Direct LLVM 23 IR backend, zero-LLVM x86-64 ELF64/PE32+/Mach-O backends (SSE2 `f64`, structs, `Vec<i64>`), and `stone` CLI |
| [`arm64.stone`](arm64.stone) | Direct zero-LLVM AArch64 (ARM64) instruction encoder (ARMv8 scalar `f64` FP, structs, dynamic `Vec<i64>` via `mmap`) + static Linux ARM64 ELF64 (live-verified under `qemu-aarch64-static`) + Apple Silicon ARM64 Mach-O (`LC_CODE_SIGNATURE` SHA-256 signed) |
| [`driver.stone`](driver.stone) | Pure-Stone LLVM 23 build/run/test driver (`llvm-as`, `llvm-link`, `opt`, `llc`, `llvm-ar`, `wasm-ld`, `clang`), cached `runtime/stone_rt.c` bitcode/object builder, and content-hashed incremental check cache |
| [`fmt.stone`](fmt.stone) | Deterministic, idempotent, comment-preserving Stone formatter (`stone fmt [--check]`) |
| [`lint.stone`](lint.stone) | Comment/string-aware static linter (`stone lint [--json]` — unused vars, unnecessary `mut`, empty blocks, silent `catch`, `.clone()` in loops) |
| [`lsp.stone`](lsp.stone) | JSON-RPC 2.0 Language Server over stdio (`stone lsp` — diagnostics, hover, document symbols, lifecycle) |

## CLI Reference

```bash
stone version                                      # Print compiler version
stone check [--prove] [--no-cache] [--json] <file> # Type/ownership/linear/effect/Demonstratio check (+ <4 ms incremental cache)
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

## Reproducible 8-Stage Zero-Rust Bootstrap

Run the entire 8-stage bootstrap from `bootstrap/stonec_seed.ll.gz` (zero Rust on `PATH`!):

```bash
PATH="/usr/bin:/bin:/home/linuxbrew/.linuxbrew/bin" bash compiler-stone/bootstrap.sh
```

### Pure LLVM 23 IR 3-Way Fixed-Point Proof (`seed.ll == stage2.ll == stage3.ll`)

```text
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  seed.ll    (16,395,634 bytes, 814 fns)
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  stage2.ll  (16,395,634 bytes, 814 fns)
a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20  stage3.ll  (16,395,634 bytes, 814 fns)
```
