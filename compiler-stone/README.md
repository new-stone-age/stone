# `compiler-stone` — 100% Pure Self-Hosted Stone Compiler (`stone` v0.2.0)

Stone's **one and only compiler** (`16` pure-Stone modules in `compiler-stone/`, **`75/75` compiler unit tests**) paired with a **`14`-module freestanding runtime** (`runtime/`, `1,072` Stone fns), written **100% in Stone** — **zero `.rs`, zero `.c`, zero `.h`, and zero Cargo files** in compiler, runtime, or bootstrap (**`6.58 MiB`** / `6,904,744 B` stripped `bootstrap/bin/stone`, **`6.5×` smaller** than `blood 0.0.20` at `42.9 MiB` / `45.0 MB`).

`compiler-stone/` lowers Stone directly to **LLVM 23 IR** (native executables, shared `.so`/`.dylib`/`.dll`, static `.a` archives, bare-metal zero-relocation flat PIE ELFs for AArch64/x86-64/RISC-V 64, and `466 B` `wasm_math.wasm` / `83 B` minimal `wasm32`) plus **5 zero-LLVM direct machine-code backends** (Linux x86-64/ARM64 ELF64, Windows 11 x86-64 PE32+, macOS x86-64/ARM64 Mach-O), with built-in **static ownership/linear/NLL checking**, **first-class `Unsafe` capability office**, **`must_use` checking on `Result`/`Option`**, **effect & steward verification**, **Demonstratio static proofs + runtime-enforced `ensures`**, **debug checked signed integer overflow (`-O0` ON, `--release` OFF)**, **Perceus-style RC elision & in-place reuse**, **bounded BFS `verify` model checking**, **compile-time `Ptr.target_os()` / `Ptr.target_arch()` branch pruning**, **inline LLVM 23 x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ intrinsics**, **auto C11/C++20 header generation**, **native `stone test` & `stone run`**, **incremental check caching (`~2.2 ms`)**, **source formatter (`stone fmt`)**, **static linter (`stone lint`)**, and **JSON-RPC 2.0 LSP server (`stone lsp`)**.

## Modular Pure-Stone Architecture (`16` Modules, `75/75` Unit Tests)

| Module | Role |
|---|---|
| [`ast.stone`](ast.stone) | Zero-import AST token/expr/pattern/stmt kind constants, flat-arena AST structures, and pure `@sanctuary` helpers |
| [`lexer.stone`](lexer.stone) | Comment-aware (`//`, `///`, nested `/* /* */ */`) lexer with attributes (`@sanctuary`, `@export`, `@repr`, `@packed`, `@naked`), `"""..."""` raw/multiline strings, and `${expr}` interpolation |
| [`parser.stone`](parser.stone) | Flat-arena recursive-descent + precedence-climbing AST parser, `use` module loader with fail-closed `--sandbox-root` canonical path checking, and private symbol isolation |
| [`typeck.stone`](typeck.stone) | Static type checker, capability office & steward verification (including first-class `Unsafe` office gating `Ptr.*` and `extern "C"`), `must_use` on `Result`/`Option`, `@sanctuary` transitive purity, algebraic effects, and Demonstratio static contract prover |
| [`ownership.stone`](ownership.stone) | Static CFG ownership, NLL `view`/borrow tracking, move/partial-move/double-move detection, `linear struct` consumption, `@sanctuary` closure capture checking, and `check_program` |
| [`verifier.stone`](verifier.stone) | Exhaustive bounded BFS formal model verifier (`verify "..." { ... }`) failing closed as `INCONCLUSIVE` on truncation with shortest counterexample traces |
| [`codegen_c.stone`](codegen_c.stone) | Deterministic C11/C++20 ABI header emitter (`--emit-header`) and C11 code generator (`--emit c`) |
| [`codegen_wasm.stone`](codegen_wasm.stone) | Direct LLVM 23 IR WebAssembly (`wasm32-unknown-unknown`) backend with opaque `ptr`, zero-import exports, and Demonstratio check elision |
| [`codegen_llvm.stone`](codegen_llvm.stone) | Full-language Direct LLVM 23 IR native backend: Perceus-style RC elision/reuse (`tmp`-steal bind, `rc == 1` concat reuse, immutable-local non-materialization), delimited multi-shot CPS algebraic effects, runtime-enforced `ensures`, debug checked signed integer overflow, `extern "C"` FFI, bare-metal MMIO/asm/atomics, inline AES-NI/PCLMULQDQ intrinsics, sanitizers, and `--no-cycle-gc` |
| [`codegen_x64.stone`](codegen_x64.stone) | Direct zero-LLVM x86-64 static ELF64 (Linux), PE32+ (Windows 11), and Mach-O (macOS, pure-Stone SHA-256 ad-hoc signed) backends plus ARM64 emitter bridge |
| [`arm64.stone`](arm64.stone) | Direct zero-LLVM AArch64 (ARM64) instruction encoder (ARMv8 scalar `f64`, structs, dynamic `Vec<i64>` via `mmap`) + Linux ARM64 ELF64 + Apple Silicon ARM64 Mach-O (`LC_CODE_SIGNATURE` SHA-256 signed) |
| [`main.stone`](main.stone) | Top-level `stone` CLI entry point, command dispatch, self-hosting orchestration, and integration tests |
| [`driver.stone`](driver.stone) | Pure-Stone LLVM 23 build/run/test driver (`llvm-as`, `llvm-link`, `opt`, `llc`, `ld.lld`, `llvm-ar`, `wasm-ld`), bare-metal flat-PIE zero-relocation verifier, cached 14-module pure-Stone `runtime/rt.stone` (`--no-runtime`) bitcode builder, and content-hashed incremental check cache (`~2.2 ms`) |
| [`fmt.stone`](fmt.stone) | Deterministic, idempotent, comment-preserving Stone formatter (`stone fmt [--check]`) |
| [`lint.stone`](lint.stone) | Comment/string-aware static linter (`stone lint [--json]` — unused vars, unnecessary `mut`, empty blocks, silent `catch`, `.clone()` in loops) |
| [`lsp.stone`](lsp.stone) | JSON-RPC 2.0 Language Server over stdio (`stone lsp` — diagnostics, hover, document symbols, lifecycle) |

## CLI Reference

```bash
stone version                                      # Print compiler version
stone check [--prove] [--no-cache] [--json] <file> # Type/ownership/Unsafe/must_use/effect/Demonstratio check (~2.2 ms cached)
stone verify [--json] <file>                       # Exhaustive bounded BFS model checker for all `verify` blocks
stone build <file> [-o OUT] [--release]            # Direct LLVM 23 native build (exe, shared, staticlib, obj, llvm, wasm, elf, pe, macho)
  [--emit exe|shared|staticlib|obj|llvm|wasm|elf|pe|macho|c]
  [--emit-header PATH] [--opt 0|1|2|3|s|z] [--lto off|thin|full] [--no-cycle-gc]
  [--overflow-checks|--no-overflow-checks]         # Signed overflow checks: ON at -O0, OFF in --release
  [--no-runtime] [--freestanding-elf] [--kernel-mode] [--cpu NAME] [--linker-script PATH]
  [--asan|--ubsan|--tsan] [--link LIB] [--target TRIPLE] [--sandbox-root DIR] [--json]
stone run <file> [-- args...]                      # Fast native LLVM compile & execute
stone test <file> [--asan|--ubsan|--tsan] [--json] # Native LLVM unit & property-test runner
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
bec658763420ce4b9805446524fda5b333b44d614949045b84d10f6c9dbf684e  seed.ll      (27,051,839 B, 1,173 fns, 2.83 MiB gz)
bec658763420ce4b9805446524fda5b333b44d614949045b84d10f6c9dbf684e  stage2.ll    (27,051,839 B, 1,173 fns)
bec658763420ce4b9805446524fda5b333b44d614949045b84d10f6c9dbf684e  stage3.ll    (27,051,839 B, 1,173 fns)
7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c  rt_seed.ll   (4,822,242 B, 964 fns, 686.3 KiB gz)
7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c  stage2_rt.ll (4,822,242 B, 964 fns)
7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c  stage3_rt.ll (4,822,242 B, 964 fns)
```

Verified cross-OS pure-Stone runtime seeds in `bootstrap/`:
- `stone_rt_seed_linux_arm64.ll.gz` (`682.2 KiB` / `698,571 B` gz, `aarch64-unknown-linux-gnu`, `950` fns, `62` OS externs)
- `stone_rt_seed_macos_arm64.ll.gz` (`681.8 KiB` / `698,132 B` gz, `aarch64-apple-darwin`, `950` fns, `61` clean `libSystem` imports)
- `stone_rt_seed_macos_x64.ll.gz` (`686.0 KiB` / `702,453 B` gz, `x86_64-apple-darwin`, `964` fns, `61` clean `libSystem` + `$INODE64` imports)
- `stone_rt_seed_windows.ll.gz` (`692.0 KiB` / `708,619 B` gz, `x86_64-pc-windows-msvc`, `964` fns, `67` clean UCRT/Kernel32/Advapi32/Crypt32/Winsock2 imports, `0` POSIX leaks)
