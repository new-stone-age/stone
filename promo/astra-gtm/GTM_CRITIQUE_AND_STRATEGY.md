# Stone 0.2.0 · Launch strategy

## The decision

**Lead with verifiable artifacts, starting with the live disassembly, zero-Rust/zero-C bootstrap, and #1 overall 1BRC.** A systems engineer can clone Stone 0.2.0 with `0` `.rs`, `0` `.c`, and `0` `.h` files in compiler, runtime, and bootstrap, run `sh bootstrap/build-standalone.sh` to verify the double 3-way LLVM 23 IR fixed point (compiler + freestanding runtime), change one divisor precondition (`d != 0` to `d > 0`) to see the remaining 34-byte overflow guard disappear, and inspect five direct x86-64/ARM64 binaries emitted under `env -i`.

**Category:** 100% Pure Self-Hosted Systems Language · Pure-Stone Compiler & Freestanding Runtime · LLVM 23 + Zero-LLVM Native Codegen

Keep that label scoped accurately. Stone 0.2.0 compiles both Stone programs (`compiler-stone/`, 6 modules) and its 14-module freestanding runtime (`runtime/*.stone`) directly to LLVM 23 IR (via `stone emit-llvm --no-runtime`, calling Linux libc/libm/libpthread, macOS libSystem, and Windows 11 UCRT/Kernel32/Advapi32/Winsock2 directly via `extern "C"` with compile-time 3-OS branch pruning — same architecture as Rust, Zig, Go, and Blood) or directly to x86-64 and ARM64 machine code under `env -i` with no external linker or SDK. Bootstrapping compiles pure LLVM 23 IR seeds: `bootstrap/stonec_seed.ll.gz` (`2.1 MB` gz, `20,332,893 B` raw, `861` fns) and `bootstrap/stone_rt_seed.ll.gz` (`603 KB` gz, `4,255,298 B` raw, `928` fns), plus 3-OS cross-compiled runtime seeds for macOS ARM64 (`598 KB`), macOS x64 (`603 KB`), and Windows 11 (`608 KB`).

**Public headline:** A proof you can disassemble.

Introduce the engineering behavior before the Stone keyword. Explain `Demonstratio` as the static contract prover, `covenant` as a trait, `office`/`steward`/`entrust` as scoped capability injection (`MemFs`, `FixedClock`), `effect`/`perform`/`handle ... with` as resumable 0/1/multi-shot algebraic effects, `@sanctuary` as transitive purity checking, and `canon` as the 5 foundation library modules alongside 60 `pkg/` libraries.

**First action:** Toggle `d != 0` and `d > 0` in the [offline explorer](index.html) to inspect the live pure-Stone 0.2.0 division disassembly. **Second action:** Run `sh bootstrap/build-standalone.sh` and `env -i ./bootstrap/bin/stone emit-*` locally with zero Rust and zero C/H runtime source. **Ask:** Open an issue with the smallest `.stone` function where a runtime guard stayed when you expected it to drop, or a cross-OS native execution report on Windows 11, macOS, or ARM64.

## What changed for Stone 0.2.0

Stone 0.2.0 retired both the earlier host-language compiler and the C runtime layer (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap) and unified the CLI (`bootstrap/bin/stone` and `bootstrap/bin/stonec`) on `compiler-stone/` and `runtime/`. Every GTM surface reflects live pure-Stone 0.2.0 evidence:

| Area | Earlier pre-selfhost state | Pure-Stone 0.2.0 state |
|---|---|---|
| Compiler & runtime identity | Dual compilers + C support layer | 100% pure-Stone compiler (`compiler-stone/`, 6 mods, `5.7 MB` stripped, `7.9×` smaller than `blood 0.0.20` at `45.0 MB`) + 14-module pure-Stone freestanding runtime (`runtime/*.stone`); `0` `.rs`, `0` `.c`, `0` `.h` |
| Bootstrap seeds | Generated C seed + single fixed point | Double 3-way bit-for-bit LLVM 23 IR fixed point (`0 B` diff): compiler `stonec_seed.ll.gz` (`20,332,893 B`, `861` fns, SHA-256 `cb40d7b4...`) + Linux runtime `stone_rt_seed.ll.gz` (`4,255,298 B`, `928` fns, SHA-256 `3b5393ef...`) + macOS ARM64 (`598 KB`), macOS x64 (`603 KB`), Windows 11 (`608 KB`) seeds verified to Mach-O / COFF `.obj` (zero POSIX leaks on Windows) |
| Division proof (`quotient.stone`) | Kept both zero and overflow checks together under `d != 0` | Splits hazards: `d != 0` drops the 10 B zero test at the division site while keeping the 34 B `i64::MIN / -1` guard; `d > 0` drops all division guards to 5 bytes (`48 99 48 f7 f9`) |
| Zero-LLVM direct targets (`env -i`) | 3 x86-64 scalar console targets | 5 live targets across x86-64 & ARM64 with `f64`, structs, dynamic `Vec<i64>`, OOB `EXIT=101` (Linux x64 & ARM64 ELF64, Win11 PE32+ w/ `VirtualAlloc`, Intel & Apple Silicon `codesign`-valid Mach-O) |
| Headline workloads | Microbenchmarks with `noinline` caveats | **1BRC #1 overall** (`1.01 s` median / `1.00 s` min, `13.66 GB/s`, `361 KiB` stripped, beating AVX2 C++20, AVX2 Rust, DuckDB 2.0.1); **KiCad 10 CLI/FFI + Native OpenGL 3.3 GUI** (`81.97 ms` T3 DRC `451/451` CLI; `325.5 ms` 973 KB OpenGL 3.3 GUI vs `pcbnew` `4.20 s`, `12.9×` faster); **Pure-Stone AES-NI** (`2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec, `2.7×` faster than retired C runtime) |
| Verification gates | Mixed host/Stone test suites | Pure zero-Rust/zero-C gates: `9/9` `tests/stone/*.stone` suites (`47/47` tests + `3/3` BFS `verify` models), `66/66` `canon/`+`pkg/` modules (including `pkg/engine3d`), `100.00 / 100.00` `bench/hillclimb.py` (`201 B` `wasm32`, `1.9 ms` cached check), 5 zero-LLVM `env -i` targets |

### Publication gates

1. **Verify clean zero-Rust, zero-C reproduction.** Run `sh bootstrap/build-standalone.sh`, `bash compiler-stone/bootstrap.sh`, and `python3 bench/hillclimb.py` on a clean checkout with no Rust binaries on `PATH`.
2. **Keep scope boundaries visible.** Always state clearly that Stone has `0` `.c` and `0` `.h` files in compiler, runtime, and bootstrap (calling host OS libraries directly via `extern "C"` from `runtime/*.stone`), and that `ports/stone-kicad/` ships both the 14-module headless CLI/C-FFI engine and a Native OpenGL 3.3 PCB viewer/DRC desktop GUI (zero C wrappers, zero wxWidgets) focused on fast inspection, DRC, and export rather than replacing KiCad's entire interactive CAD authoring suite.
3. **Keep security disclosure intact.** State plainly beside cryptography claims that no independent external third-party human cryptographic audit has been performed. Make no claim of FIPS certification.
4. **Keep offline verification automated.** Run `python3 promo/astra-gtm/tools/check.py` before publishing so balanced HTML, embedded JS (`node --check`), local links, PNG metadata, 5-target byte hashes, and X thread character limits all pass automatically.

## The evidence a maintainer should carry

### One Billion Row Challenge (`bench/1brc/stone_1brc.stone`) — #1 Overall

- **Throughput & verification:** `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` Peak RSS, `361 KiB` stripped, 5/5 exact SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`).
- **Head-to-head comparisons:** Beats original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`).

### Five live zero-LLVM targets (`env -i ./bootstrap/bin/stone`)

| Target | `native_hello.stone` | Full `f64`+struct+`Vec` | Verification record |
|---|---:|---:|---|
| Linux `x86_64` ELF64 (`emit-elf`) | 1,598 B | 2,081 B | Live `EXIT=0`, OOB `EXIT=101`, entry `0x400078` |
| Linux `ARM64` ELF64 (`emit-arm64-elf`) | 2,448 B | 2,920 B | Live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes |
| Windows 11 `x86_64` PE32+ (`emit-pe`) | 2,560 B | 3,072 B (`VirtualAlloc`) | Live on Windows 11 Home Build 26300, `KERNEL32.dll` only |
| macOS `x86_64` Mach-O (`emit-macho`) | 4,244 B | — | Live on macOS 26.7.4 (`25G429`), Apple `codesign --verify --verbose=4` `valid on disk` |
| Apple Silicon `ARM64` Mach-O (`emit-arm64-macho`) | 16,628 B | — | Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, `4/4` SHA-256 slots |

### KiCad 10 Headless CLI/FFI + Native OpenGL 3.3 Desktop GUI ([full report](../../docs/KICAD_BENCHMARK_RESULTS.md))

- **T3 100k-seg DRC (16T, `--all-rules`, `451/451` exact):** `81.97 ms` (`76.94 ms` default) vs C++20 `-O3` `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`.
- **T4 20-sheet ERC (`--all-rules`, `595/595` exact):** `11.10 ms` (`10.29 ms` default) vs C++20 `20.01 ms`, Blood `58.76 ms`, KiCad `1,089 ms`.
- **T2 fabrication & 3D exports:** Gerbers `20.50 ms`, Excellon Drill `16.77 ms`, SVG `14.98 ms` (3-layer) / `17.33 ms` (full), STEP AP214 `17.84 ms`, VRML 2.0 `17.89 ms`.
- **Headless memory & binary footprint:** `46.68 MB` peak RSS (vs C++20 `141.99 MB`, Blood `286.26 MB`, KiCad `784.64 MB`), `965 KB` stripped CLI / `378 KB` `.so`, ASan+LSan+UBSan clean.
- **Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`):** `973 KB` stripped binary (zero C wrappers, zero wxWidgets) opens the 100k-track T3 PCB + runs 451 DRC rules + renders the first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).

**Security disclosure.** Stone's 100% pure-Stone crypto and transport stack (`runtime/crypto.stone` + `runtime/zstd.stone` + `pkg/pqc/`, zero OpenSSL, zero `libzstd`) runs LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`cpuid` dispatch + portable fallback) at `2,695.44 MiB/s` raw AES-256-GCM encrypt (`2.7×` faster than the retired C runtime) and `3,246.39 MiB/s` decrypt. It reports passing NIST FIPS 202/203 and SP 800-38D known-answer tests (KATs), live HTTPS PQ-TLS 1.3 interoperability with `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), and clean ASan+LSan+UBSan runs. No independent external third-party human cryptographic audit has been performed. See [SECURITY.md](../../SECURITY.md), [tests/stone/crypto_tls_zstd.stone](../../tests/stone/crypto_tls_zstd.stone), and [pkg/pqc/README.md](../../pkg/pqc/README.md).

## Target early adopters

| Early adopter | Immediate job | First experiment | Evidence of adoption |
|---|---|---|---|
| Compiler engineer or PL researcher | Inspect self-hosted LLVM 23 lowering, freestanding 3-OS runtime pruning, hazard-split contract elision, and multi-shot effects | Run `sh bootstrap/build-standalone.sh`, disassemble `quotient.stone`, and read `tests/stone/algebraic_effects.stone` | Minimized `.stone` test case or compiler PR |
| Systems / performance engineer | Measure 1BRC SIMD throughput and zero-linker binary emission across desktop and ARM64 targets | Run `bench/1brc/stone_1brc.stone` and all 5 `env -i ./bootstrap/bin/stone emit-*` commands | Reproduced 1BRC timing or cross-OS execution transcript |
| EDA / CAD / C++ graphics engineer | Evaluate flat SoA LLVM 23 codegen, C-FFI `.so` packaging, and zero-wrapper OpenGL 3.3 GUI rendering | Build and run `ports/stone-kicad/` CLI DRC and `ports/stone-kicad/src/{gl,gui}.stone` against KiCad 10 | Reproduced timing/RSS report or C-FFI host integration |
| Runtime or security reviewer | Audit pure-Stone inline AES-NI + PCLMULQDQ, PQ-TLS 1.3, and sanitizer hygiene | Inspect `runtime/crypto.stone`, `runtime/zstd.stone`, `pkg/pqc/pqc.stone`, and `tests/stone/crypto_tls_zstd.stone` | Review issue noting missing test vectors or hardening gaps |
| Graphics / simulation developer | Combine pure `@sanctuary` kernels with deterministic zero-GC loops | Build `examples/petra_showcases.stone` or inspect `opus/lithophone/wasm_kernel.stone` | Independent render or deterministic simulation benchmark |

Defer adoption pitches to teams requiring large third-party registries or an externally audited production cryptography supply chain today.

## Channel sequence

Advance to the next channel only while maintainers can respond directly in the current thread.

| Window | Channel and owner | Publish or demonstrate | Continue when |
|---|---|---|---|
| T-3 to T-1 days | Release engineering | Run `sh bootstrap/build-standalone.sh`, `bash compiler-stone/bootstrap.sh`, `python3 bench/hillclimb.py`, and `python3 promo/astra-gtm/tools/check.py` on a clean clone with zero Rust on `PATH`. | All four gates exit 0 cleanly. |
| Day 0 | Hacker News · maintainer | Link directly to the repository, post the author brief personally, highlight the 0-Rust/0-C double 3-way fixed point, live division disassembly, 1BRC #1, and OpenGL 3.3 KiCad GUI. | Maintainer answers setup and design questions directly for 4+ hours. |
| Day 1 | Lobsters · compiler author | Publish the engineering note on splitting zero-divisor and `i64::MIN / -1` overflow checks plus `pub fn` entry guards. | Respect Lobsters participation rules; otherwise publish on the project site. |
| Days 2–3 | Reddit (`r/ProgrammingLanguages`, `r/systems`) | Share the contract/effect design in `r/ProgrammingLanguages` and the 1BRC #1 + 5-target zero-LLVM + KiCad 10 CLI/OpenGL GUI data in `r/systems`. | Each post carries a distinct technical question matching subreddit norms. |
| Days 3–4 | X & LinkedIn · maintainer | Post the 8-part X thread (`promo/astra-gtm/LAUNCH_COPY_DECK.md`) and native video `promo/stone_commercial.mp4`. | Any reproduction corrections from Day 0–2 are already reflected in the repo. |
| Week 2 | YouTube · compiler engineer | Record one uninterrupted terminal session: double fixed-point bootstrap, `objdump`, all 5 `emit-*` binaries, 1BRC, and `stone-kicad` CLI + OpenGL GUI. | Viewers can copy every command directly from the description. |

## Objections worth answering on the record

| Question | Short answer | Evidence or verification path |
|---|---|---|
| "Are Rust and C really gone?" | Yes: `0` `.rs`, `0` `.c`, and `0` `.h` files in compiler, runtime, and bootstrap, verified with zero Rust on `PATH`. | Run `sh bootstrap/build-standalone.sh` and `bash compiler-stone/bootstrap.sh`. |
| "Wait — is there any C code in Stone?" | No. Stone has zero `.c` and zero `.h` files in compiler, runtime, and bootstrap. The 14-module freestanding runtime (`runtime/*.stone`) compiles directly to LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning (same architecture as Rust, Zig, Go, and Blood). | Inspect `runtime/`, `bootstrap/stonec_seed.ll.gz` (`18.4 MB` raw), and `bootstrap/stone_rt_seed*.ll.gz`. |
| "Does `stone-kicad` replace KiCad?" | It ships both the 14-module headless CLI/C-FFI engine (`81.97 ms` T3 DRC) and a `973 KB` Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, zero C wrappers, zero wxWidgets; `325.5 ms` T3 open+DRC+render vs `pcbnew` `4.20 s`, `12.9×` faster) for fast inspection, DRC, and export — not a full replacement for KiCad's interactive CAD authoring suite. | Read [docs/KICAD_BENCHMARK_RESULTS.md](../../docs/KICAD_BENCHMARK_RESULTS.md) and `ports/stone-kicad/src/{gl,gui}.stone`. |
| "Does `d != 0` shrink the binary?" | At the division site, yes (`10 B` zero check removed, `34 B` overflow guard kept). In `pub fn`, the entry contract guard adds `33 B`, so `915 B` total until `d > 0` removes the remaining `34 B` (`881 B`). | Toggle all three contracts in [index.html](index.html) and inspect with `objdump`. |
| "Does ad-hoc Mach-O signing mean Apple notarization?" | No. Ad-hoc SHA-256 `LC_CODE_SIGNATURE` satisfies `codesign --verify --verbose=4` (`valid on disk`) locally without asserting a Developer ID publisher identity. | Inspect offsets `0x1000` (x64) and `0x4000` (ARM64) in [index.html](index.html). |
| "Can we deploy the built-in crypto for production secrets?" | Treat it as experimental until an independent third-party human cryptographic audit completes. | Read [SECURITY.md](../../SECURITY.md) and [tests/stone/crypto_tls_zstd.stone](../../tests/stone/crypto_tls_zstd.stone). |

## 30 / 60 / 90-day adoption plan

These are planning targets tracking real outside engineering use rather than vanity star counts:

| Horizon | Focus | Concrete test of progress | If a target slips |
|---|---|---|---|
| Day 30 | Independent zero-Rust/zero-C reproduction | 10 external clean-clone bootstrap transcripts across Linux, macOS, and Windows 11, plus 5 minimized compiler or diagnostic reports. | Fix the top onboarding failure before running additional promotion. |
| Day 60 | External Stone programs | 6 external programs with `stone test` suites (parsers, CLIs, FFI wrappers, or simulations) and 2 merged external fixes. | Address the missing stdlib API or error message that stalled external authors. |
| Day 90 | Repeat maintainers & external audit scoping | 3 external projects updated 30+ days after initial release, 1 independently reproduced 1BRC / `stone-kicad` report, and a published cryptographic audit scope brief. | Narrow support surface to the highest-retention workflow and document exact boundaries. |
