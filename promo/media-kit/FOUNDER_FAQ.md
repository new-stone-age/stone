# Stone 0.2.0 — Founder & Engineering FAQ

Direct answers to the engineering questions developers ask most often about **Stone 0.2.0** (`github.com/ModularDevLabs/stone`).

---

### 1. Is Rust really gone from the repository?

Yes. The repository contains `0` `.rs` files and zero Rust package manifests or lockfiles. All bootstrap, test, benchmark, and verification gates run with zero Rust toolchain on `PATH`.

Stone's sole compiler lives in `compiler-stone/` and is written 100% in Stone across six modules:

- `main.stone` — parser, type/ownership/effect checker, `Demonstratio` prover, LLVM 23 IR backend, and x86-64 direct backend
- `arm64.stone` — direct zero-LLVM AArch64 (`aarch64` Linux ELF64 and Apple Silicon Mach-O) machine-code backend
- `driver.stone` — CLI driver, incremental check cache (`1.5 ms`), build/test/verify commands
- `fmt.stone` — canonical source formatter
- `lint.stone` — static linter
- `lsp.stone` — language server protocol implementation

The stripped compiler binary is `2.86 MB` (`15.7x` smaller than `blood 0.0.20`).

---

### 2. How does bootstrap work without a C11 seed?

Stone 0.2.0 retired its older C11 bootstrap seed in favor of pure LLVM 23 IR: `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gzipped, expanding to `16,395,634 B` of LLVM 23 IR containing `814` functions).

Running `sh bootstrap/build-standalone.sh` (~90 seconds with zero Rust installed):

1. Decompresses `bootstrap/stonec_seed.ll.gz` and compiles it together with `runtime/stone_rt.c` via Clang/LLVM 23 into Stage 1 (`bootstrap/bin/stone`).
2. Uses Stage 1 to compile `compiler-stone/` directly to `stage2.ll` and links Stage 2.
3. Uses Stage 2 to compile `compiler-stone/` directly to `stage3.ll`.
4. Verifies a 3-way bit-for-bit LLVM 23 IR fixed point: `seed.ll == stage2.ll == stage3.ll` with `0 B` diff and SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`.

After that script finishes, `bash compiler-stone/bootstrap.sh` runs all `8/8` verification stages, `python3 bench/hillclimb.py` verifies `100.00 / 100.00`, and `65/65` `canon/` (5) + `pkg/` (60) modules pass `stone test` with `0` failures.

---

### 3. What is `runtime/stone_rt.c`? Does Stone transpile to C?

No. Stone 0.2.0 emits zero C11 for Stone source code. Every `.stone` module compiles directly from Stone's AST to LLVM 23 IR (for `stone build`, `stone run`, `stone test`, and `wasm32`) or directly to x86-64 / ARM64 machine code (for `emit-elf`, `emit-arm64-elf`, `emit-pe`, `emit-macho`, and `emit-arm64-macho`).

`runtime/stone_rt.c` (`654 KB`) is Stone's C11 OS and cryptography runtime library, analogous to `libgcc` or a language's runtime support crate. It provides OS syscall wrappers, thread primitives, deterministic RC-1 allocation helpers, inline x86-64 AES-NI+PCLMULQDQ, ML-KEM-768, WOTS+/XMSS, SHA3-256, RFC 8446 PQ-TLS 1.3, and RFC 8878 Zstandard. Zero-LLVM binaries emitted via `emit-*` do not link `runtime/stone_rt.c` or `libc` at all.

---

### 4. How does Stone 0.2.0 compare to Blood, Rust, C/C++, Go, and Zig?

Each language makes distinct engineering tradeoffs. The table below compares concrete measured dimensions:

| Dimension | C / C++ | Rust | Blood (`0.0.20`) | Go / Zig | Stone `0.2.0` |
|---|---|---|---|---|---|
| Compiler implementation & size | Clang/LLVM or GCC (C++) | `rustc` (self-hosted Rust) | 100% Blood (`45.0 MB` stripped) | Go (self-hosted) / Zig (self-hosted + LLVM) | 100% Stone (`0` `.rs`, `2.86 MB` stripped, `15.7x` smaller than Blood) |
| Primary backend | Direct to LLVM/GCC IR | Rust -> LLVM IR | Blood -> LLVM IR | Go SSA / Zig -> LLVM + native | Direct Stone AST -> LLVM 23 IR (`0` C11 emitted for Stone code) + `201-282 B` `wasm32` |
| Zero-LLVM direct machine code | External toolchain | External linker/SDK | Native x64 & ARM64 dev backends | Go built-in linker / Zig self-hosted backends | 5 live-verified `env -i` targets: Linux x64 & ARM64 ELF64, Win11 PE32+, Intel & Apple Silicon `codesign`-valid Mach-O |
| Memory & safety model | Manual / RAII | Borrow checker with lifetime annotations | Generational references | Go tracing GC / Zig manual allocators | Ownership & linear types without lifetime annotations + deterministic RC-1 scope drops (`2.42 MB` RSS, `0` GC sweeps) |
| Effects & C interop | External idioms / native C ABI | Traits + `extern "C"` | Algebraic effect handlers + C FFI | Interfaces / Zig `@cImport` | Capability offices/stewards (`office`/`steward`/`entrust`/`@sanctuary`) + resumable 0/1/multi-shot algebraic effects + `extern "C"` FFI |
| Built-in proofs & model checking | External (CBMC, Frama-C) | External (Kani, Verus) | External tools | External tools | Built-in `Demonstratio` prover + built-in exhaustive BFS `verify` model checker |
| KiCad 10 T3 100k-seg DRC (`--all-rules`) | `160.59 ms` (`141.99 MB` RSS, `-O3` C++20) | — | `503.63 ms` (`286.26 MB` RSS, `30.05 MB` CLI) | — | `81.97 ms` (`76.94 ms` default), `46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so` |
| Ecosystem maturity | Decades of libraries | Large mature crate ecosystem | Early self-hosted ecosystem | Mature (Go) / active pre-1.0 (Zig) | 0.2.0 release; `65/65` first-party `canon/`+`pkg/` modules, young external ecosystem |

Pick Rust, C++, Go, or Zig when you need mature third-party package ecosystems or externally audited production cryptography today. Evaluate Stone 0.2.0 when you want a tiny pure self-hosted LLVM 23 compiler, ownership without lifetime syntax, resumable multi-shot algebraic effects, built-in static proofs and BFS model checking, and direct 5-target native codegen in one MIT repository.

---

### 5. How did `stone-kicad` beat `-O3` C++20 and Blood? What is its scope?

First, the scope boundary: `ports/stone-kicad/` is a **14-module headless CLI and C-FFI engine** covering PCB/schematic parsing, DRC, ERC, copper zones, `.kicad_dru` custom rules DSL, `.kicad_sym`/`.kicad_mod` library loading, RS-274X Gerbers (`20.50 ms`), Excellon Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full), and 3D STEP AP214 (`17.84 ms`) / VRML 2.0 (`17.89 ms`) export. It does **not** include KiCad's wxWidgets/OpenGL desktop GUI.

On the deterministic benchmark corpus (`docs/KICAD_BENCHMARK_RESULTS.md`, quiet AMD Ryzen 7 2700X, 16 threads, LLVM 23.1.8), `stone-kicad` reached `16/16` default Oracle Parity and `12/12` exact rule-for-rule `--all-rules` parity (`451/451` T3 DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms` vs C++20 `20.01 ms`, Blood `58.76 ms`), while holding `46.68 MB` peak RSS (vs `141.99 MB` C++20, `286.26 MB` Blood, `784.64 MB` KiCad) and stripping to `965 KB` CLI / `378 KB` `.so` (ASan+LSan+UBSan clean).

Three concrete architectural decisions explain the gap:

1. **Flat Structure-of-Arrays (SoA) parse & compact arena layout:** `stone-kicad` parses the 13.36 MB T3 `.kicad_pcb` file directly into contiguous flat arrays at `322.2 MB/s` (`41.46 ms` warm) instead of allocating pointer-heavy AST nodes and `std::vector`/`std::string` objects (`122.0 MB/s` in the C++20 reference), cutting peak RSS by `3.04x` vs C++20 and `6.13x` vs Blood.
2. **Cache-local spatial grid & branchless inner checks:** Parallel 16-thread DRC walks flat grid buckets over unboxed `i64`/`f64` arrays with zero RC/GC overhead in inner loops and `Demonstratio`-elided bounds/division checks.
3. **Direct LLVM 23 `-O3` IR lowering without generational runtime indirection:** Pure-Stone compiles straight to unboxed LLVM 23 IR (`--no-cycle-gc` for acyclic SoA arenas), avoiding the generational reference overhead and `30.05 MB` runtime footprint carried by `blood-kicad-cli`.

Every generator script, corpus file, and comparison harness lives in `ports/stone-kicad/` so anyone can inspect or rerun all four implementations.

---

### 6. Has Stone's Post-Quantum cryptography and TLS 1.3 stack had a third-party human audit?

**No.** An independent third-party human cryptographic audit is pending (`SECURITY.md`).

Here is what is verified today (`0` OpenSSL, `0` `libzstd`):

- **Hardware AES-256-GCM:** Inline x86-64 AES-NI + PCLMULQDQ runs at `998.43 MiB/s` with `12/12` NIST SP 800-38D Known Answer Tests and bit-identical parity against the portable software path.
- **Post-Quantum primitives:** NIST FIPS 203 ML-KEM-768, WOTS+/XMSS, and NIST FIPS 202 SHA3-256 in `runtime/stone_rt.c` and pure-Stone `pkg/pqc/`.
- **Live public PQ-TLS 1.3:** Live HTTPS connections verified against `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301) using OS Root CA trust verification and fail-closed hostname/CA rejection.
- **RFC 8878 Zstandard:** `55/55` bidirectional interop vectors with the `zstd` CLI (`-1` through `-19`).
- **Sanitizers:** Pure-Stone `tests/stone/crypto_tls_zstd.stone` and native sanitizer runs pass ASan+LSan+UBSan with `0` errors and `0` leaks.

Known-answer tests, live interop, and sanitizers are necessary engineering checks, not a substitute for an independent human cryptographic review. Keep that boundary in mind before using Stone's built-in crypto for high-stakes production secrets.

---

### 7. What does zero-LLVM direct machine-code emission actually support today?

Under `env -i` (completely empty environment, zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode), `./bootstrap/bin/stone` emits five live-verified executable targets:

- **Linux `x86_64` ELF64 (`emit-elf`):** `1,598 B` (`native_hello.stone`) / `2,081 B` (full `f64` + struct + `Vec<i64>`), live `EXIT=0` / OOB trap `EXIT=101`.
- **Linux `ARM64` (`aarch64`) ELF64 (`emit-arm64-elf`):** `2,920 B` full `f64` + struct + `Vec<i64>` (`625` insns, `0` invalid opcodes), live via `qemu-aarch64-static`.
- **Windows 11 `x86_64` PE32+ `.exe` (`emit-pe`):** `2,560 B` / `3,072 B` with `VirtualAlloc`, live on Windows 11 Home Build 26300 (`KERNEL32.dll` imports only).
- **macOS `x86_64` Mach-O (`emit-macho`):** `4,244 B`, live on macOS 26.7.4 (`25G429`) with pure-Stone ad-hoc SHA-256 `LC_CODE_SIGNATURE` passing Apple `codesign --verify --verbose=4` (`valid on disk`).
- **Apple Silicon `ARM64` Mach-O (`emit-arm64-macho`):** `16,628 B`, 16 KB page alignment, pure-Stone ad-hoc SHA-256 `LC_CODE_SIGNATURE` with `4/4` page slots passing Apple `codesign --verify --verbose=4` (`valid on disk`) on macOS 26.7.4.

**Supported language surface in zero-LLVM mode:** 64-bit integer and IEEE-754 `f64` math (SSE2 on x86-64, ARMv8 FP on ARM64), structs, dynamic `Vec<i64>` (`mmap` on Unix, `VirtualAlloc` on Windows, deterministic out-of-bounds trap `EXIT=101`), `const`, `if` expressions, `match`, `mut`, functions with >6/>8 arguments, and `Demonstratio`-elided division checks.

**Honest boundary:** Zero-LLVM binaries do not link `runtime/stone_rt.c` or `libc`, so full TLS 1.3, Zstd, multithreaded `stone-kicad`, `extern "C"` shared library linking, and the full 60-package ecosystem use the primary pure-Stone LLVM 23 backend (`stone build --release`). Also note that macOS ad-hoc signatures satisfy Apple's local `codesign --verify` requirement without asserting a Developer ID publisher identity.

---

### 8. How do algebraic effect handlers, capability offices, and `extern "C"` FFI interact?

Stone separates two complementary mechanisms cleanly:

- **Capability offices & stewards (`office`, `steward`, `entrust`, `@sanctuary`):** Scoped dependency injection verified at compile time. Tests can bind a virtual-root `MemFs` or nested `FixedClock` via `entrust { ... }` without touching host files or wall clocks, and `@sanctuary` enforces transitive purity (rejecting ambient I/O and foreign calls).
- **Resumable algebraic effect handlers (`effect`, `perform`, `handle ... with`, `resume(...)`):** Delimited control supporting 0-shot abort, single-shot state/generator resumption, and true multi-shot continuation cloning (for backtracking search or nondeterminism), verified in `tests/stone/algebraic_effects.stone`.
- **First-class `extern "C" { fn ... }` FFI:** Direct C-ABI imports and exports (`--emit shared` / `--emit-header`), checked against `@sanctuary` so foreign calls cannot sneak into pure functions (verified in `tests/stone/extern_c_ffi.stone`).

---

### 9. How does deterministic RC-1 + scope drops manage memory without GC pauses?

Stone combines compile-time ownership and linear-type checking (no lifetime annotations) with deterministic RC-1 reference counting and compiler-inserted drops at statement and scope exits. Unboxed numeric loops emit zero RC/GC instructions. A `64 MiB` tracing mark-and-sweep fallback exists for rare cyclic graphs (and can be disabled completely with `--no-cycle-gc` for acyclic SoA/arena code like `stone-kicad`).

Across a 200,000-object allocation churn test (`tests/stone/memory_and_perf.stone`), native Stone held `2.42 MB` peak RSS and `0` GC sweeps with zero leaks or use-after-free findings under ASan+LSan+UBSan.

---

### 10. Why do Stone's keywords use classical architectural and Scholastic terms?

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

### 11. What is the license and how do I verify Stone 0.2.0 myself?

Stone 0.2.0 is MIT-licensed (`LICENSE`) with no CLA and no telemetry. Every commit passes the zero-Rust verification gates:

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone
sh bootstrap/build-standalone.sh        # ~90s, 3-way LLVM 23 IR fixed point
bash compiler-stone/bootstrap.sh        # 8/8 verification stages
python3 bench/hillclimb.py              # 100.00 / 100.00 scorecard
```
