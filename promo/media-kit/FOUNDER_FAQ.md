# Stone 0.2.0 — Founder & Engineering FAQ

Direct answers to the engineering questions developers ask most often about **Stone 0.2.0** (`github.com/ModularDevLabs/stone`).

---

### 1. Is Rust really gone from the repository?

Yes. The compiler, runtime, and bootstrap contain `0` `.rs`, `0` `.c`, and `0` `.h` files, with zero Rust package manifests or lockfiles. All bootstrap, test, benchmark, and verification gates run with zero Rust toolchain on `PATH`.

Stone's sole compiler lives in `compiler-stone/` and is written 100% in Stone across six modules:

- `main.stone` — parser, type/ownership/effect checker, `Demonstratio` prover, LLVM 23 IR backend, and x86-64 direct backend
- `arm64.stone` — direct zero-LLVM AArch64 (`aarch64` Linux ELF64 and Apple Silicon Mach-O) machine-code backend
- `driver.stone` — CLI driver, incremental check cache (`1.9 ms`), build/test/verify commands
- `fmt.stone` — canonical source formatter
- `lint.stone` — static linter
- `lsp.stone` — language server protocol implementation

The stripped compiler binary is `5.7 MB` (`7.9×` smaller than `blood 0.0.20` at `45.0 MB`).

---

### 2. How does bootstrap work without a C seed?

Stone 0.2.0 bootstraps from pure LLVM 23 IR seeds for **both** the compiler and the freestanding runtime, verifying a **double 3-way bit-for-bit LLVM 23 IR fixed point** (`0 B` diff):

Running `sh bootstrap/build-standalone.sh` (zero Rust, zero C/H runtime source):

1. Compiles the compiler seed `bootstrap/stonec_seed.ll.gz` (`2.1 MB` gz, `20,332,893 B` raw LLVM 23 IR, `861` functions) together with the Linux runtime seed `bootstrap/stone_rt_seed.ll.gz` (`603 KB` gz, `4,255,298 B` raw LLVM 23 IR, `928` functions) via Clang/LLVM 23 into Stage 1 (`bootstrap/bin/stone`).
2. Uses Stage 1 to compile `compiler-stone/` to `stage2.ll` and `runtime/` to `stage2_rt.ll` (via `stone emit-llvm --no-runtime`), linking Stage 2.
3. Uses Stage 2 to compile `compiler-stone/` to `stage3.ll` and `runtime/` to `stage3_rt.ll`.
4. Verifies both 3-way bit-for-bit fixed points (`0 B` diff):
   - **Compiler:** `seed.ll == stage2.ll == stage3.ll` — SHA-256 `cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1`
   - **Runtime (Linux):** `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` — SHA-256 `3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e`
5. Ships three cross-OS runtime seeds — `bootstrap/stone_rt_seed_macos_arm64.ll.gz` (`598 KB`), `bootstrap/stone_rt_seed_macos_x64.ll.gz` (`603 KB`), and `bootstrap/stone_rt_seed_windows.ll.gz` (`608 KB`) — all cross-compiled and OS-import verified to native Mach-O / COFF `.obj` with zero POSIX leaks on Windows.

After bootstrap, `9/9` `tests/stone/*.stone` suites (`47/47` tests + `3/3` BFS `verify` models), `66/66` `canon/` (5) + `pkg/` (61) modules (`0` failures), `100.00 / 100.00` on `python3 bench/hillclimb.py` (`201 B` `wasm32`, `1.9 ms` cached check), 5 zero-LLVM `env -i` targets, and `8/8` stages of `bash compiler-stone/bootstrap.sh` all pass.

---

### 3. Wait — is there any C code in Stone? Does Stone transpile to C?

**No.** Stone has **zero `.c` and zero `.h` files** in its compiler, runtime, and bootstrap (`0` `.rs`, `0` `.c`, `0` `.h`), and emits zero C for Stone source code. Every `.stone` module compiles directly from Stone's AST to LLVM 23 IR (for `stone build`, `stone run`, `stone test`, and `wasm32`) or directly to x86-64 / ARM64 machine code (for `emit-elf`, `emit-arm64-elf`, `emit-pe`, `emit-macho`, and `emit-arm64-macho`).

Stone's runtime (`runtime/*.stone`, 14 pure-Stone freestanding modules: `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`) compiles directly to freestanding LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning: `libc`/`libm`/`libpthread` on Linux, `libSystem` on macOS (ARM64 and x86-64), and UCRT/Kernel32/Advapi32/Winsock2 on Windows 11. That is the exact same OS-linking architecture used by Rust, Zig, Go, and Blood. Zero-LLVM binaries emitted via `emit-*` do not link the Stone runtime or `libc` at all.

---

### 4. How does Stone 0.2.0 compare to Blood, Rust, C/C++, Go, and Zig?

Each language makes distinct engineering tradeoffs. The table below compares concrete measured dimensions:

| Dimension | C / C++ | Rust | Blood (`0.0.20`) | Go / Zig | Stone `0.2.0` |
|---|---|---|---|---|---|
| Compiler & runtime implementation | Clang/LLVM or GCC (C++) | `rustc` (self-hosted Rust) | 100% Blood (`45.0 MB` stripped) | Go (self-hosted) / Zig (self-hosted + LLVM) | 100% Stone compiler (6 mods) + 100% Stone freestanding runtime (14 mods); `0` `.rs`, `0` `.c`, `0` `.h`; `5.7 MB` stripped (`7.9×` smaller than Blood) |
| Primary backend | Direct to LLVM/GCC IR | Rust -> LLVM IR | Blood -> LLVM IR | Go SSA / Zig -> LLVM + native | Direct Stone AST -> LLVM 23 IR (`0` C emitted) + `201 B` `wasm32` |
| Zero-LLVM direct machine code | External toolchain | External linker/SDK | Native x64 & ARM64 dev backends | Go built-in linker / Zig self-hosted backends | 5 live-verified `env -i` targets: Linux x64 & ARM64 ELF64, Win11 PE32+, Intel & Apple Silicon `codesign`-valid Mach-O |
| Memory & safety model | Manual / RAII | Borrow checker with lifetime annotations | Generational references | Go tracing GC / Zig manual allocators | Ownership & linear types without lifetime annotations + deterministic RC-1 scope drops (`2.42 MB` RSS, `0` GC sweeps) |
| Effects & C interop | External idioms / native C ABI | Traits + `extern "C"` | Algebraic effect handlers + C FFI | Interfaces / Zig `@cImport` | Capability offices/stewards (`office`/`steward`/`entrust`/`@sanctuary`) + resumable 0/1/multi-shot algebraic effects + `extern "C"` FFI |
| Built-in proofs & model checking | External (CBMC, Frama-C) | External (Kani, Verus) | External tools | External tools | Built-in `Demonstratio` prover + built-in exhaustive BFS `verify` model checker |
| 1BRC (`1B` rows, `13.80 GB`) | `1.787 s` orig / `1.166 s` strict parity (AVX2 C++20) | `1.799 s` orig / `1.526 s` strict parity (AVX2 Rust) | — | — | **`1.01 s` median (`1.00 s` min, `13.66 GB/s`, `361 KiB` stripped, #1 overall)** |
| KiCad 10 T3 100k-seg DRC (`--all-rules`) & GUI | `160.59 ms` CLI (`141.99 MB` RSS, `-O3` C++20) | — | `503.63 ms` CLI (`286.26 MB` RSS, `30.05 MB` binary) | — | `81.97 ms` CLI (`46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`) + `325.5 ms` Native OpenGL 3.3 GUI (`973 KB` stripped vs `pcbnew` `4.20 s`, `12.9×` faster) |
| Ecosystem maturity | Decades of libraries | Large mature crate ecosystem | Early self-hosted ecosystem | Mature (Go) / active pre-1.0 (Zig) | 0.2.0 release; `66/66` first-party `canon/`+`pkg/` modules, young external ecosystem |

Pick Rust, C++, Go, or Zig when you need mature third-party package ecosystems or externally audited production cryptography today. Evaluate Stone 0.2.0 when you want a tiny 100% pure-Stone compiler and freestanding runtime, ownership without lifetime syntax, resumable multi-shot algebraic effects, built-in static proofs and BFS model checking, and direct 5-target native codegen in one MIT repository.

---

### 5. How did `stone-kicad` beat `-O3` C++20, Blood, and KiCad `pcbnew`? What is its scope?

`ports/stone-kicad/` ships two complementary pure-Stone components:

1. **14-module headless CLI and C-FFI engine:** PCB/schematic parsing, DRC, ERC, copper zones, `.kicad_dru` custom rules DSL, `.kicad_sym`/`.kicad_mod` library loading, RS-274X Gerbers (`20.50 ms`), Excellon Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full), and 3D STEP AP214 (`17.84 ms`) / VRML 2.0 (`17.89 ms`) export. On the deterministic corpus (`docs/KICAD_BENCHMARK_RESULTS.md`), it achieves `16/16` default Oracle Parity and `12/12` exact rule-for-rule `--all-rules` parity (`451/451` T3 DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms` vs C++20 `20.01 ms`, Blood `58.76 ms`), holding `46.68 MB` peak RSS (`965 KB` CLI / `378 KB` `.so`, ASan+LSan+UBSan clean).
2. **Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`):** A `973 KB` stripped pure-Stone desktop GUI with zero C wrappers and zero wxWidgets. It opens the 100k-track T3 PCB, executes all 451 DRC rules, and renders the first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) versus KiCad 10.0.9 `pcbnew` at `4.20 s` (`451.0 MB` RSS) — **`12.9×` faster**. It focuses on fast PCB viewing, DRC inspection, and export rather than replacing KiCad's full interactive CAD authoring suite.

Three concrete architectural decisions explain the performance gap:

1. **Flat Structure-of-Arrays (SoA) parse & compact arena layout:** `stone-kicad` parses the 13.36 MB T3 `.kicad_pcb` file directly into contiguous flat arrays at `322.2 MB/s` (`41.46 ms` warm) instead of allocating pointer-heavy AST nodes and `std::vector`/`std::string` objects (`122.0 MB/s` in the C++20 reference), cutting peak RSS by `3.04×` vs C++20 and `6.13×` vs Blood.
2. **Cache-local spatial grid & branchless inner checks:** Parallel 16-thread DRC walks flat grid buckets over unboxed `i64`/`f64` arrays with zero RC/GC overhead in inner loops and `Demonstratio`-elided bounds/division checks.
3. **Direct LLVM 23 `-O3` IR lowering without generational runtime indirection:** Pure-Stone compiles straight to unboxed LLVM 23 IR (`--no-cycle-gc` for acyclic SoA arenas) and calls OpenGL/X11 directly via `extern "C"`, avoiding wxWidgets startup overhead and the `30.05 MB` runtime footprint carried by `blood-kicad-cli`.

Every generator script, corpus file, and comparison harness lives in `ports/stone-kicad/` so anyone can inspect or rerun all implementations.

---

### 6. How did pure-Stone take #1 overall on the One Billion Row Challenge (1BRC)?

On the full `1,000,000,000`-row (`13.80 GB`, 413 UTF-8 weather stations) dataset, `bench/1brc/stone_1brc.stone` runs in **`1.01 s` median** (**`1.00 s` min**), sustaining **`13.66 GB/s`** and `990M rows/s` (`12.95 s` User CPU, `2.99 GB` peak RSS) in a `361 KiB` stripped binary with `5/5` exact output SHA-256 (`4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`).

Head-to-head on the same machine:

- Beats original AVX2 C++20 (`1.787 s`, `1.77×` faster)
- Beats original AVX2 Rust (`1.799 s`, `1.78×` faster)
- Beats strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×` faster)
- Beats strict-parity AVX2 Rust (`1.526 s`, `1.51×` faster)
- Beats DuckDB 2.0.1 (`12.789 s`, `12.7×` faster)

Everything in `bench/1brc/stone_1brc.stone` is written in pure Stone with zero external C/Rust helpers, proving that Stone's freestanding pointer operations, SIMD/SWAR primitives, direct LLVM 23 codegen, and thread partitioning match or surpass hand-tuned C++20 and Rust on memory-bandwidth-bound workloads.

---

### 7. Has Stone's Post-Quantum cryptography and TLS 1.3 stack had a third-party human audit?

**No.** No independent third-party human cryptographic audit has been performed (`SECURITY.md`).

Here is what is verified today (`100%` pure Stone, `0` OpenSSL, `0` `libzstd`, `0` `.c`/`.h` files):

- **Pure-Stone Hardware AES-256-GCM:** LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ in `runtime/crypto.stone` (with runtime `cpuid` dispatch and portable software fallback) achieves **`2,695.44 MiB/s` raw encrypt** (`2.7×` faster than the retired C runtime) and **`3,246.39 MiB/s` raw decrypt**, passing `12/12` NIST SP 800-38D Known Answer Tests with bit-identical parity against the portable path.
- **Post-Quantum primitives:** NIST FIPS 203 ML-KEM-768, WOTS+/XMSS, and NIST FIPS 202 SHA3-256 in pure-Stone `runtime/crypto.stone` and `pkg/pqc/`.
- **Live public PQ-TLS 1.3:** Live HTTPS connections verified against `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301) using OS Root CA trust verification and fail-closed hostname/CA rejection.
- **RFC 8878 Zstandard:** Pure-Stone `runtime/zstd.stone` passes `55/55` bidirectional interop vectors with the `zstd` CLI (`-1` through `-19`).
- **Sanitizers:** Pure-Stone `tests/stone/crypto_tls_zstd.stone` and native sanitizer runs pass ASan+LSan+UBSan with `0` errors and `0` leaks.

Known-answer tests, live interop, and sanitizers are necessary engineering checks, not a substitute for an independent human cryptographic review. Keep that boundary in mind before using Stone's built-in crypto for high-stakes production secrets.

---

### 8. What does zero-LLVM direct machine-code emission actually support today?

Under `env -i` (completely empty environment, zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode), `./bootstrap/bin/stone` emits five live-verified executable targets:

- **Linux `x86_64` ELF64 (`emit-elf`):** `1,598 B` (`native_hello.stone`) / `2,081 B` (full `f64` + struct + `Vec<i64>`), live `EXIT=0` / OOB trap `EXIT=101`.
- **Linux `ARM64` (`aarch64`) ELF64 (`emit-arm64-elf`):** `2,920 B` full `f64` + struct + `Vec<i64>` (`625` insns, `0` invalid opcodes), live via `qemu-aarch64-static`.
- **Windows 11 `x86_64` PE32+ `.exe` (`emit-pe`):** `2,560 B` / `3,072 B` with `VirtualAlloc`, live on Windows 11 Home Build 26300 (`KERNEL32.dll` imports only).
- **macOS `x86_64` Mach-O (`emit-macho`):** `4,244 B`, live on macOS 26.7.4 (`25G429`) with pure-Stone ad-hoc SHA-256 `LC_CODE_SIGNATURE` passing Apple `codesign --verify --verbose=4` (`valid on disk`).
- **Apple Silicon `ARM64` Mach-O (`emit-arm64-macho`):** `16,628 B`, 16 KB page alignment, pure-Stone ad-hoc SHA-256 `LC_CODE_SIGNATURE` with `4/4` page slots passing Apple `codesign --verify --verbose=4` (`valid on disk`) on macOS 26.7.4.

**Supported language surface in zero-LLVM mode:** 64-bit integer and IEEE-754 `f64` math (SSE2 on x86-64, ARMv8 FP on ARM64), structs, dynamic `Vec<i64>` (`mmap` on Unix, `VirtualAlloc` on Windows, deterministic out-of-bounds trap `EXIT=101`), `const`, `if` expressions, `match`, `mut`, functions with >6/>8 arguments, and `Demonstratio`-elided division checks.

**Honest boundary:** Zero-LLVM binaries do not link the pure-Stone freestanding runtime (`runtime/*.stone`) or `libc`, so full TLS 1.3, Zstd, multithreaded `stone-kicad` / 1BRC, `extern "C"` shared library linking, and the full 60-package ecosystem use the primary pure-Stone LLVM 23 backend (`stone build --release`). Also note that macOS ad-hoc signatures satisfy Apple's local `codesign --verify` requirement without asserting a Developer ID publisher identity.

---

### 9. How do algebraic effect handlers, capability offices, and `extern "C"` FFI interact?

Stone separates two complementary mechanisms cleanly:

- **Capability offices & stewards (`office`, `steward`, `entrust`, `@sanctuary`):** Scoped dependency injection verified at compile time. Tests can bind a virtual-root `MemFs` or nested `FixedClock` via `entrust { ... }` without touching host files or wall clocks, and `@sanctuary` enforces transitive purity (rejecting ambient I/O and foreign calls).
- **Resumable algebraic effect handlers (`effect`, `perform`, `handle ... with`, `resume(...)`):** Delimited control supporting 0-shot abort, single-shot state/generator resumption, and true multi-shot continuation cloning (for backtracking search or nondeterminism), verified in `tests/stone/algebraic_effects.stone`.
- **First-class `extern "C" { fn ... }` FFI:** Direct C-ABI imports and exports (`--emit shared` / `--emit-header`), checked against `@sanctuary` so foreign calls cannot sneak into pure functions (verified in `tests/stone/extern_c_ffi.stone`).

---

### 10. How does deterministic RC-1 + scope drops manage memory without GC pauses?

Stone combines compile-time ownership and linear-type checking (no lifetime annotations) with deterministic RC-1 reference counting and compiler-inserted drops at statement and scope exits. Unboxed numeric loops emit zero RC/GC instructions. A `64 MiB` tracing mark-and-sweep fallback exists for rare cyclic graphs (and can be disabled completely with `--no-cycle-gc` for acyclic SoA/arena code like `stone-kicad` and `stone_1brc`).

Across a 200,000-object allocation churn test (`tests/stone/memory_and_perf.stone`), native Stone held `2.42 MB` peak RSS and `0` GC sweeps with zero leaks or use-after-free findings under ASan+LSan+UBSan.

---

### 11. Why do Stone's keywords use classical architectural and Scholastic terms?

Each keyword maps to a single concrete compiler construct defined in `docs/LANGUAGE_SPEC.md`:

- `covenant` — trait or interface contract
- `office` — typed capability interface
- `steward` — concrete capability handler (e.g., `MemFs`, `FixedClock`)
- `entrust` — lexical scope binding capability stewards
- `@sanctuary` — compile-time checked pure function (no I/O, no `extern "C"` calls)
- `canon` — standard library foundation modules (`canon/` — 5 modules)
- `Demonstratio` — compile-time static contract prover for bounds, division, and preconditions

You do not need any background in classical terminology to use Stone; every construct behaves as a standard statically typed systems primitive.

---

### 12. What is the license and how do I verify Stone 0.2.0 myself?

Stone 0.2.0 is MIT-licensed (`LICENSE`) with no CLA and no telemetry. Every commit passes the zero-Rust, zero-C/H verification gates:

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone
sh bootstrap/build-standalone.sh        # double 3-way LLVM 23 IR fixed point (compiler + runtime)
bash compiler-stone/bootstrap.sh        # 8/8 verification stages
python3 bench/hillclimb.py              # 100.00 / 100.00 scorecard (201 B wasm32, 1.9 ms check)
```
