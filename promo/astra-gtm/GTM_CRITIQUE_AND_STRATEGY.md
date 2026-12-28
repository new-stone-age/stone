# Stone 0.2.0 · Launch strategy

## The decision

**Lead with verifiable artifacts, starting with the live disassembly and zero-Rust bootstrap.** A systems engineer can clone Stone 0.2.0 with zero Rust installed, run `sh bootstrap/build-standalone.sh` to check the 3-way LLVM 23 IR fixed point, change one divisor precondition (`d != 0` to `d > 0`) to see the remaining 34-byte overflow guard disappear, and inspect five direct x86-64/ARM64 binaries emitted under `env -i`.

**Category:** Pure Self-Hosted Systems Language · LLVM 23 + Zero-LLVM Native Codegen

Keep that label scoped accurately. Stone 0.2.0 compiles Stone source directly to LLVM 23 IR (linking `runtime/stone_rt.c`, a 654 KB C11 OS and crypto runtime library; zero C11 is emitted for Stone source code) or directly to x86-64 and ARM64 machine code under `env -i` with no external linker or SDK. Bootstrapping the compiler uses Clang/LLVM 23 over `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` functions).

**Public headline:** A proof you can disassemble.

Introduce the engineering behavior before the Stone keyword. Explain `Demonstratio` as the static contract prover, `covenant` as a trait, `office`/`steward`/`entrust` as scoped capability injection (`MemFs`, `FixedClock`), `effect`/`perform`/`handle ... with` as resumable 0/1/multi-shot algebraic effects, `@sanctuary` as transitive purity checking, and `canon` as the 5 foundation library modules alongside 60 `pkg/` libraries.

**First action:** Toggle `d != 0` and `d > 0` in the [offline explorer](index.html) to inspect the live pure-Stone 0.2.0 division disassembly. **Second action:** Run `sh bootstrap/build-standalone.sh` and `env -i ./bootstrap/bin/stone emit-*` locally with zero Rust on `PATH`. **Ask:** Open an issue with the smallest `.stone` function where a runtime guard stayed when you expected it to drop, or a cross-OS native execution report on Windows 11, macOS, or ARM64.

## What changed for Stone 0.2.0

Stone 0.2.0 retired the earlier host-language compiler (`0` `.rs` files, `0` Rust toolchain dependency) and unified the CLI (`bootstrap/bin/stone` and `bootstrap/bin/stonec`) on `compiler-stone/`. Every GTM surface was updated to match live pure-Stone 0.2.0 evidence:

| Area | Earlier pre-selfhost state | Pure-Stone 0.2.0 state |
|---|---|---|
| Compiler identity | Dual compilers with mismatched version strings (`0.1.0` vs `0.2.0`) | One pure-Stone compiler (`stone 0.2.0`, `2.86 MB` stripped, `15.7x` smaller than `blood 0.0.20`), `0` `.rs` files |
| Bootstrap seed | Generated C11 seed | Pure LLVM 23 IR seed (`bootstrap/stonec_seed.ll.gz`, `16,395,634 B`, `814` fns), 3-way bit-for-bit fixed point `seed.ll == stage2.ll == stage3.ll` (`0 B` diff, SHA-256 `a91972fa...`) |
| Division proof (`quotient.stone`) | Kept both zero and overflow checks together under `d != 0` | Splits hazards: `d != 0` drops the 10 B zero test at the division site while keeping the 34 B `i64::MIN / -1` guard; `d > 0` drops all division guards to 5 bytes (`48 99 48 f7 f9`) |
| Zero-LLVM direct targets (`env -i`) | 3 x86-64 scalar console targets | 5 live targets across x86-64 & ARM64 with `f64`, structs, dynamic `Vec<i64>`, OOB `EXIT=101` (Linux x64 & ARM64 ELF64, Win11 PE32+ w/ `VirtualAlloc`, Intel & Apple Silicon `codesign`-valid Mach-O) |
| Headline benchmark | Microbenchmarks with `noinline` baseline caveats | 14-module headless KiCad 10 clean sweep (`ports/stone-kicad/`): `451/451` T3 100k-seg `--all-rules` DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `46.68 MB` peak RSS |
| Verification gates | Mixed host/Stone test suites | Pure zero-Rust gates: `8/8` `compiler-stone/bootstrap.sh`, `100.00 / 100.00` `bench/hillclimb.py`, `1.5 ms` check cache, `201-282 B` `wasm32`, `65/65` `canon/`+`pkg/` modules |

### Publication gates

1. **Verify clean zero-Rust reproduction.** Run `sh bootstrap/build-standalone.sh`, `bash compiler-stone/bootstrap.sh`, and `python3 bench/hillclimb.py` on a clean checkout with no Rust binaries on `PATH`.
2. **Keep scope boundaries visible.** Always state that `ports/stone-kicad/` is a headless CLI and C-FFI engine (not KiCad's wxWidgets/OpenGL desktop GUI), and that `runtime/stone_rt.c` (`654 KB`) is Stone's C11 OS/crypto runtime library while zero C11 is emitted for Stone source code.
3. **Keep security disclosure intact.** Place the pending external audit notice beside every cryptography claim. Make no claim of FIPS certification or suitability for unaudited high-stakes production secrets.
4. **Keep offline verification automated.** Run `python3 promo/astra-gtm/tools/check.py` before publishing so balanced HTML, embedded JS (`node --check`), local links, PNG metadata, 5-target byte hashes, and X thread character limits all pass automatically.

## The evidence a maintainer should carry

### Five live zero-LLVM targets (`env -i ./bootstrap/bin/stone`)

| Target | `native_hello.stone` | Full `f64`+struct+`Vec` | Verification record |
|---|---:|---:|---|
| Linux `x86_64` ELF64 (`emit-elf`) | 1,598 B | 2,081 B | Live `EXIT=0`, OOB `EXIT=101`, entry `0x400078` |
| Linux `ARM64` ELF64 (`emit-arm64-elf`) | 2,448 B | 2,920 B | Live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes |
| Windows 11 `x86_64` PE32+ (`emit-pe`) | 2,560 B | 3,072 B (`VirtualAlloc`) | Live on Windows 11 Home Build 26300, `KERNEL32.dll` only |
| macOS `x86_64` Mach-O (`emit-macho`) | 4,244 B | — | Live on macOS 26.7.4 (`25G429`), Apple `codesign --verify --verbose=4` `valid on disk` |
| Apple Silicon `ARM64` Mach-O (`emit-arm64-macho`) | 16,628 B | — | Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, `4/4` SHA-256 slots |

### 14-module KiCad 10 clean sweep ([full report](../../docs/KICAD_BENCHMARK_RESULTS.md))

- **T3 100k-seg DRC (16T, `--all-rules`, `451/451` exact):** `81.97 ms` (`76.94 ms` default) vs C++20 `-O3` `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`.
- **T4 20-sheet ERC (`--all-rules`, `595/595` exact):** `11.10 ms` (`10.29 ms` default) vs C++20 `20.01 ms`, Blood `58.76 ms`, KiCad `1,089 ms`.
- **T2 fabrication & 3D exports:** Gerbers `20.50 ms`, Excellon Drill `16.77 ms`, SVG `14.98 ms` (3-layer) / `17.33 ms` (full), STEP AP214 `17.84 ms`, VRML 2.0 `17.89 ms`.
- **Memory & binary footprint:** `46.68 MB` peak RSS (vs C++20 `141.99 MB`, Blood `286.26 MB`, KiCad `784.64 MB`), `965 KB` stripped CLI / `378 KB` `.so`, ASan+LSan+UBSan clean.

**Security disclosure.** Stone reports passing NIST FIPS 202/203 and SP 800-38D known-answer tests (KATs), live HTTPS PQ-TLS 1.3 interoperability with `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), and clean ASan+LSan+UBSan runs. An independent external third-party human cryptographic audit is pending. See [SECURITY.md](../../SECURITY.md), [tests/stone/crypto_tls_zstd.stone](../../tests/stone/crypto_tls_zstd.stone), and [pkg/pqc/README.md](../../pkg/pqc/README.md).

## Target early adopters

| Early adopter | Immediate job | First experiment | Evidence of adoption |
|---|---|---|---|
| Compiler engineer or PL researcher | Inspect self-hosted LLVM 23 lowering, hazard-split contract elision, and multi-shot effects | Run `sh bootstrap/build-standalone.sh`, disassemble `quotient.stone`, and read `tests/stone/algebraic_effects.stone` | Minimized `.stone` test case or compiler PR |
| Systems / build engineer | Measure zero-linker binary emission across desktop and ARM64 targets | Run all 5 `env -i ./bootstrap/bin/stone emit-*` commands and check loader headers and exit codes | Cross-OS execution transcript with sizes and SHA-256 hashes |
| EDA / CAD / C++ performance engineer | Evaluate flat SoA LLVM 23 codegen and C-FFI `.so` packaging on real workloads | Build and run `ports/stone-kicad/` on T3 DRC and inspect memory RSS against C++20 | Reproduced timing/RSS report or C-FFI host integration |
| Runtime or security reviewer | Audit constant-time crypto, PQ-TLS 1.3, and sanitizer hygiene | Inspect `runtime/stone_rt.c`, `pkg/pqc/pqc.stone`, and `tests/stone/crypto_tls_zstd.stone` | Review issue noting missing test vectors or hardening gaps |
| Graphics / simulation developer | Combine pure `@sanctuary` kernels with deterministic zero-GC loops | Build `examples/petra_showcases.stone` or inspect `opus/lithophone/wasm_kernel.stone` | Independent render or deterministic simulation benchmark |

Defer adoption pitches to teams requiring large third-party registries or an externally audited production cryptography supply chain today.

## Channel sequence

Advance to the next channel only while maintainers can respond directly in the current thread.

| Window | Channel and owner | Publish or demonstrate | Continue when |
|---|---|---|---|
| T-3 to T-1 days | Release engineering | Run `sh bootstrap/build-standalone.sh`, `bash compiler-stone/bootstrap.sh`, `python3 bench/hillclimb.py`, and `python3 promo/astra-gtm/tools/check.py` on a clean clone with zero Rust on `PATH`. | All four gates exit 0 cleanly. |
| Day 0 | Hacker News · maintainer | Link directly to the repository, post the author brief personally, highlight the 0-Rust 3-way fixed point and live division disassembly. | Maintainer answers setup and design questions directly for 4+ hours. |
| Day 1 | Lobsters · compiler author | Publish the engineering note on splitting zero-divisor and `i64::MIN / -1` overflow checks plus `pub fn` entry guards. | Respect Lobsters participation rules; otherwise publish on the project site. |
| Days 2–3 | Reddit (`r/ProgrammingLanguages`, `r/systems`) | Share the contract/effect design in `r/ProgrammingLanguages` and the 5-target zero-LLVM + KiCad 10 data in `r/systems`. | Each post carries a distinct technical question matching subreddit norms. |
| Days 3–4 | X & LinkedIn · maintainer | Post the 8-part X thread (`promo/astra-gtm/LAUNCH_COPY_DECK.md`) and native video `promo/stone_commercial.mp4`. | Any reproduction corrections from Day 0–2 are already reflected in the repo. |
| Week 2 | YouTube · compiler engineer | Record one uninterrupted terminal session: zero-Rust bootstrap, `objdump`, all 5 `emit-*` binaries, and `stone-kicad` T3 DRC. | Viewers can copy every command directly from the description. |

## Objections worth answering on the record

| Question | Short answer | Evidence or verification path |
|---|---|---|
| "Is Rust really gone?" | Yes: `0` `.rs` files and zero Rust package manifests or lockfiles, verified with zero Rust on `PATH`. | Run `sh bootstrap/build-standalone.sh` and `bash compiler-stone/bootstrap.sh`. |
| "Wait, why is `runtime/stone_rt.c` in C11?" | It is the OS/memory/crypto runtime support library (`654 KB`). Stone emits zero C11 for Stone source code; Stone compiles straight to LLVM 23 IR or direct x86-64/ARM64 machine code. | Inspect `bootstrap/stonec_seed.ll.gz` (`16.4 MB` LLVM 23 IR) and `runtime/stone_rt.c`. |
| "Does `stone-kicad` replace KiCad?" | No. It is a headless 14-module CLI and `.so` C-FFI engine for DRC, ERC, and exports, not KiCad's wxWidgets/OpenGL desktop GUI. | Read [docs/KICAD_BENCHMARK_RESULTS.md](../../docs/KICAD_BENCHMARK_RESULTS.md) and `ports/stone-kicad/src/main.stone`. |
| "Does `d != 0` shrink the binary?" | At the division site, yes (`10 B` zero check removed, `34 B` overflow guard kept). In `pub fn`, the entry contract guard adds `33 B`, so `915 B` total until `d > 0` removes the remaining `34 B` (`881 B`). | Toggle all three contracts in [index.html](index.html) and inspect with `objdump`. |
| "Does ad-hoc Mach-O signing mean Apple notarization?" | No. Ad-hoc SHA-256 `LC_CODE_SIGNATURE` satisfies `codesign --verify --verbose=4` (`valid on disk`) locally without asserting a Developer ID publisher identity. | Inspect offsets `0x1000` (x64) and `0x4000` (ARM64) in [index.html](index.html). |
| "Can we deploy the built-in crypto for production secrets?" | Treat it as experimental until an independent third-party human cryptographic audit completes. | Read [SECURITY.md](../../SECURITY.md) and [tests/stone/crypto_tls_zstd.stone](../../tests/stone/crypto_tls_zstd.stone). |

## 30 / 60 / 90-day adoption plan

These are planning targets tracking real outside engineering use rather than vanity star counts:

| Horizon | Focus | Concrete test of progress | If a target slips |
|---|---|---|---|
| Day 30 | Independent zero-Rust reproduction | 10 external clean-clone bootstrap transcripts across Linux, macOS, and Windows 11, plus 5 minimized compiler or diagnostic reports. | Fix the top onboarding failure before running additional promotion. |
| Day 60 | External Stone programs | 6 external programs with `stone test` suites (parsers, CLIs, FFI wrappers, or simulations) and 2 merged external fixes. | Address the missing stdlib API or error message that stalled external authors. |
| Day 90 | Repeat maintainers & external audit scoping | 3 external projects updated 30+ days after initial release, 1 independently reproduced `stone-kicad` report, and a published cryptographic audit scope brief. | Narrow support surface to the highest-retention workflow and document exact boundaries. |
