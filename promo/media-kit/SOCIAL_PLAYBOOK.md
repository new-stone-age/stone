# Stone 0.2.0 — Launch-Day Social Playbook

Sequenced launch checklist and ready-to-post copy for Show HN, X/Twitter, Lobsters, Reddit (`r/ProgrammingLanguages` and `r/systems`), LinkedIn, and short-form video / YouTube. Every metric matches live-verified gates, `docs/KICAD_BENCHMARK_RESULTS.md`, `docs/HILL_CLIMB_LOG.md`, and `SECURITY.md`.

## Launch-Day Timing Checklist (UTC / US Eastern)

| Window | Channel | Action |
|---|---|---|
| `T - 24h` | Repo & Web | On a clean clone with zero Rust and zero C/H runtime source, run `sh bootstrap/build-standalone.sh`, `bash compiler-stone/bootstrap.sh`, and `python3 bench/hillclimb.py`. Confirm `promo/stone_commercial.mp4` and `promo/astra-gtm/index.html`. |
| `T - 1h` | YouTube | Upload `promo/stone_commercial.mp4` (1080p HD, 45s) with `promo/stone_commercial_poster.png` so social posts can link directly. |
| `08:30 ET` (`13:30 UTC`) | Hacker News | Submit Show HN linking to `github.com/new-stone-age/stone` and post the author comment personally within 60 seconds. Stay online for technical Q&A using [FOUNDER_FAQ.md](FOUNDER_FAQ.md). |
| `09:00 ET` (`14:00 UTC`) | X / Twitter | Publish the 7-post thread attaching `promo/stone_commercial.mp4` to Post 1, `promo/stone_kicad_benchmark_card.png` to Post 4, and the three Petra renders to Post 6. |
| `Day 1` | Lobsters & `r/ProgrammingLanguages` | Post the compiler architecture note (double 3-way pure LLVM 23 fixed point + 14-module freestanding runtime, resumable multi-shot algebraic effects, `Demonstratio` check splitting, 5 zero-LLVM native targets). Space communities out so every thread gets direct engineering replies. |
| `Day 2` | `r/systems` & LinkedIn | Share the #1 overall 1BRC (`1.01 s`), KiCad 10 CLI/FFI + Native OpenGL 3.3 Desktop GUI (`325.5 ms` vs `pcbnew` `4.20 s`), 5 zero-LLVM x86-64/ARM64 executables, and pure-Stone AES-NI (`2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec) + PQ-TLS 1.3 / Zstd stack with honest audit boundaries. |

---

## 1. Show HN

Note: Hacker News expects maintainers to write submissions and top comments in their own voice. Treat the draft below as an engineering brief to edit before posting.

**Title:**
`Show HN: Stone 0.2.0 – 100% pure-Stone compiler & runtime (0 C/Rust), 1.01s 1BRC, OpenGL KiCad`

**Author Comment:**
We just released **Stone 0.2.0** (`v0.2.2` prebuilt binaries on Linux/macOS/Windows at `github.com/new-stone-age/stone`, live web demos at `https://new-stone-age.github.io/stone/`, MIT OR Apache-2.0 license). Both the compiler (`compiler-stone/`, 16 modules, `78/78` unit tests) and freestanding runtime (`runtime/`, 14 modules) are now 100% pure Stone — `0` `.rs`, `0` `.c`, and `0` `.h` files in compiler, runtime, and bootstrap.

Here is what is live and reproducible from a clean clone:

1. **Double 3-way LLVM 23 IR fixed point + 5 OS/arch freestanding runtime seeds:**
   - Compiler (`compiler-stone/`: 16 strictly acyclic modules `ast`, `lexer`, `parser`, `typeck`, `ownership`, `verifier`, `codegen_c`, `codegen_wasm`, `codegen_llvm`, `codegen_x64`, `main`, `arm64`, `driver`, `fmt`, `lint`, `lsp`) strips to `6.55 MiB` (`6.6×` smaller than `blood 0.0.20` at `45.0 MB`).
   - Freestanding runtime (`runtime/`: 14 modules `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`) compiles directly to freestanding LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning (Linux libc/libm/libpthread, macOS libSystem, Windows 11 UCRT/Kernel32/Advapi32/Winsock2 — same architecture as Rust, Zig, Go, and Blood).
   - `sh bootstrap/build-standalone.sh` verifies `0 B` diff across two 3-way fixed points:
     - Compiler seed `bootstrap/stonec_seed.ll.gz` (`2.86 MiB` gz, `27,306,801 B` raw, `1,185` fns): `seed.ll == stage2.ll == stage3.ll`, SHA-256 `c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb`.
     - Runtime Linux seed `bootstrap/stone_rt_seed.ll.gz` (`687 KiB` gz, `4,822,242 B` raw, `964` fns): `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`, SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`.
     - Cross-OS runtime seeds: `stone_rt_seed_linux_arm64.ll.gz` (`683 KiB`), `stone_rt_seed_macos_arm64.ll.gz` (`682 KiB`), `stone_rt_seed_macos_x64.ll.gz` (`686 KiB`), `stone_rt_seed_windows.ll.gz` (`693 KiB`) — all cross-compiled & OS-import verified to native ELF / Mach-O / COFF `.obj` with zero POSIX leaks on Windows.
   - Verification gates: `12/12` `tests/stone/*.stone` suites (`79/79` ASan/UBSan tests + 17-suite continuous mutation fuzzer + `3/3` BFS `verify` models), `8/8` multi-arch bare-metal gate, `68/68` `canon/` (5) + `pkg/` (63, incl. `pkg/engine3d`, `pkg/openssl`, `pkg/awslc`) modules passing `stone test` (`0` failures), `100.00 / 100.00` `python3 bench/hillclimb.py` (`312 B` `wasm32`, `2.6 ms` cached check), 5 zero-LLVM `env -i` targets.

2. **One Billion Row Challenge (`bench/1brc/stone_1brc.stone`) — #1 Overall:**
   - `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` Peak RSS, `420.1 KiB` stripped, 5/5 exact SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`).
   - Beats original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`).

3. **Five live-verified zero-LLVM direct machine-code targets (`env -i`):**
   - No `clang`, `gcc`, `ld`, `link.exe`, or Xcode required after bootstrap. Supports IEEE-754 `f64`, structs, dynamic `Vec<i64>`, and out-of-bounds traps (`EXIT=101`):
   - Linux `x86_64` ELF64 (`1,598 B` `native_hello` / `2,081 B` full `f64`+struct+`Vec`, live `EXIT=0` / OOB `101`)
   - Linux `ARM64` ELF64 (`2,920 B`, `625` insns, `0` invalid opcodes, live via `qemu-aarch64-static`)
   - Windows 11 `x86_64` PE32+ `.exe` (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Win11 Home Build 26300)
   - macOS `x86_64` Mach-O (`4,244 B`, live on macOS 26.7.4 `25G429`, Apple `codesign --verify --verbose=4` `valid on disk`)
   - Apple Silicon `ARM64` Mach-O (`16,628 B`, Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, `4/4` SHA-256 slots)

4. **Language features:**
   - Compile-time ownership and linear types without lifetime annotations.
   - Resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`), alongside capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`).
   - First-class `extern "C" { fn ... }` FFI with `@sanctuary` purity checking.
   - `Demonstratio` static contract prover and exhaustive BFS `verify` model checker; deterministic RC-1 + scope drops (`2.42 MB` peak RSS, `0` GC sweeps across 200k churn).

5. **KiCad 10 Headless CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`):**
   - Headless CLI/FFI (`16/16` default + `12/12` exact `--all-rules` parity): `451/451` T3 100k-track DRC in `81.97 ms` vs C++20 `-O3` `160.59 ms`, Blood `503.63 ms`, and KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms`; `46.68 MB` RSS; `965 KB` CLI / `378 KB` `.so`; STEP AP214 (`17.84 ms`), VRML 2.0 (`17.89 ms`), Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` / `17.33 ms`).
   - Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets): opens the 100k-track T3 PCB + runs 451 DRC rules + renders first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).

6. **100% Pure-Stone Hardware AES-NI, PQ Crypto & Zstd (`0` OpenSSL, `0` `libzstd`):**
   - Pure-Stone LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`runtime/crypto.stone` + `cpuid` dispatch & portable fallback): **`2,695.44 MiB/s`** raw AES-256-GCM encrypt (`2.7×` faster than retired C runtime) and **`3,246.39 MiB/s`** decrypt.
   - FIPS 203 ML-KEM-768, WOTS+/XMSS, FIPS 202 SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), ASan+LSan+UBSan clean.
   - Audit boundary: passes NIST FIPS 202/203 and SP 800-38D KATs and live interop, while an independent third-party human cryptographic audit is still pending (`SECURITY.md`).

Reproduce locally with zero Rust and zero C/H runtime source:

```sh
git clone https://github.com/new-stone-age/stone && cd stone
sh bootstrap/build-standalone.sh
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py
env -i ./bootstrap/bin/stone emit-arm64-elf compiler-stone/examples/native_hello.stone hello_arm64
```

Happy to dig into the double LLVM 23 fixed point, 3-OS freestanding runtime pruning, 1BRC SIMD parsing, OpenGL 3.3 KiCad GUI, or multi-shot effect lowering.

---

## 2. X / Twitter Launch Thread (7 Posts)

**Post 1 (attach `promo/stone_commercial.mp4`):**
Stone 0.2.0 is out (MIT). 100% pure-Stone compiler + freestanding runtime — 0 `.rs`, 0 `.c`, 0 `.h`.

- Double 3-way LLVM 23 IR fixed point (`6.55 MiB` stripped, `6.6×` smaller than Blood)
- #1 overall 1BRC: `1.01 s` median (`13.66 GB/s`)
- `2,695.44 MiB/s` enc / `3,246.39` dec pure-Stone AES-NI
- KiCad 10 CLI/FFI (`81.97 ms`) + Native OpenGL 3.3 GUI (`325.5 ms`)

Numbers & commands below.

**Post 2 (Double 3-Way LLVM 23 Fixed Point & 5 OS/Arch Runtime Seeds):**
`sh bootstrap/build-standalone.sh` verifies two 3-way bit-for-bit LLVM 23 IR fixed points (`0 B` diff):
- Compiler (`stonec_seed.ll.gz`, `27.31 MB`, `1,185` fns): `c352b3bcebcad9fe...`
- Linux Runtime (`stone_rt_seed.ll.gz`, `4.82 MB`, `964` fns): `7dfbbc6e920952db...`
- Plus Linux ARM64, macOS ARM64/x64 & Win11 `.ll.gz` seeds (ELF/Mach-O/COFF `.obj` verified, 0 POSIX leaks on Windows).

**Post 3 (1BRC #1 Overall & 5 Zero-LLVM Targets):**
1BRC (`bench/1brc/stone_1brc.stone`): `1B` rows (`13.80 GB`) in `1.01 s` median (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `420.1 KiB` stripped, 5/5 exact SHA-256) — beats AVX2 C++20 (`1.787 s` / `1.166 s` parity), AVX2 Rust (`1.799 s` / `1.526 s`), and DuckDB (`12.789 s`).

Plus 5 live `env -i` zero-LLVM targets: Linux x64/ARM64 ELF64, Win11 PE32+, Intel & Apple Silicon `codesign`-valid Mach-O.

**Post 4 (attach `promo/stone_kicad_benchmark_card.png`):**
`ports/stone-kicad/` ships BOTH:
- Headless CLI/FFI: `451/451` T3 100k-track DRC in `81.97 ms` vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms`; `595/595` T4 ERC `11.10 ms`; `46.68 MB` RSS; `965 KB` CLI / `378 KB` `.so`
- Native OpenGL 3.3 Desktop GUI (`src/{gl,gui}.stone`, `973 KB`, 0 C wrappers, 0 wxWidgets): opens T3 PCB + 451 DRC + first 1280×720 frame in `325.5 ms` vs `pcbnew` `4.20 s` (`12.9×` faster).

**Post 5 (Algebraic Effects, FFI & Verification Gates):**
Stone 0.2.0 ships:
- Ownership & linear types without lifetime annotations
- Resumable 0/1/multi-shot algebraic effects (`effect`/`perform`/`handle ... with`) + capability offices (`MemFs`, `FixedClock`)
- First-class `extern "C"` FFI + explicit `Unsafe` office + `Demonstratio` prover + BFS `verify`
- `12/12` `tests/stone/*.stone` (`79/79` ASan/UBSan + 17-suite fuzzer + `3/3` BFS), `8/8` bare-metal gate, `68/68` `canon/`+`pkg/`, `100.00/100` hillclimb (`312 B` `wasm32`, `2.6 ms` cached check)

**Post 6 (Pure-Stone AES-NI, PQ Crypto, Zstd & Petra Renders — attach Petra PNGs):**
100% pure Stone (`runtime/crypto.stone`, `runtime/zstd.stone`, `pkg/pqc/`), zero OpenSSL, zero `libzstd`:
- `2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`2.7×` faster than retired C runtime)
- FIPS 203 ML-KEM-768, WOTS+/XMSS, live PQ-TLS 1.3 (`example.com` 200, `cloudflare.com` 301), `55/55` `zstd` interop
- ASan+LSan+UBSan clean; independent third-party human crypto audit pending (`SECURITY.md`)

**Post 7 (CTA):**
Clone and verify Stone 0.2.0 locally with zero Rust and zero C/H runtime source:

```sh
git clone https://github.com/new-stone-age/stone && cd stone
sh bootstrap/build-standalone.sh
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py
```

MIT License · https://github.com/new-stone-age/stone

---

## 3. Lobsters & `r/ProgrammingLanguages`

**Title:**
`Stone 0.2.0: 100% pure-Stone compiler & freestanding runtime (0 C/Rust), double LLVM 23 fixed point, multi-shot effects`

**Body:**
We just cut **Stone 0.2.0** (`v0.2.2` prebuilt binaries at `github.com/new-stone-age/stone`, MIT OR Apache-2.0). Both the Rust bootstrap host and the C runtime have been deleted completely (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap). Stone's compiler (`compiler-stone/`, 16 modules, `78/78` unit tests) strips to `6.55 MiB` (`6.6×` smaller than `blood 0.0.20` at `45.0 MB`), and its 14-module freestanding runtime (`runtime/*.stone`) compiles directly to freestanding LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning (Linux libc/libm/libpthread, macOS libSystem, Windows 11 UCRT/Kernel32/Advapi32/Winsock2 — the same architecture as Rust, Zig, Go, and Blood).

Compiler and language details:

- **Double 3-way pure LLVM 23 IR fixed point & 5 OS/arch runtime seeds:** `sh bootstrap/build-standalone.sh` verifies `0 B` diff on both `bootstrap/stonec_seed.ll.gz` (`2.86 MiB` gz, `27,306,801 B` raw, `1,185` fns, `seed.ll == stage2.ll == stage3.ll`, SHA-256 `c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb`) and `bootstrap/stone_rt_seed.ll.gz` (`687 KiB` gz, `4,822,242 B` raw, `964` fns, `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`, SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`), alongside cross-compiled Linux ARM64 (`683 KiB`), macOS ARM64 (`682 KiB`), macOS x64 (`686 KiB`), and Windows 11 (`693 KiB`) runtime seeds (ELF / Mach-O / COFF `.obj` verified, zero POSIX leaks on Windows).
- **Algebraic effects and capability stewardship:** Stone pairs scoped capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, explicit `Unsafe` office for raw pointers & FFI, virtual-root `MemFs`, nested `FixedClock`) with resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`).
- **Ownership, `extern "C"` FFI, proofs, and model checking:** Compile-time ownership and linear types without lifetime annotations; first-class `extern "C" { fn ... }` FFI gated by `Unsafe` & checked against `@sanctuary` purity; `Demonstratio` static contract prover (splits division-by-zero from `i64::MIN / -1` overflow checks on x86-64); exhaustive BFS `verify` model checker; Perceus-style RC elision & in-place reuse.
- **Five live-verified zero-LLVM direct backends (`env -i`):** Linux `x86_64` ELF64 (`1,598 B` / `2,081 B`), Linux `ARM64` ELF64 (`2,920 B`, `625` insns, live via `qemu-aarch64-static`), Windows 11 `x86_64` PE32+ (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Win11 Build 26300), macOS `x86_64` Mach-O (`4,244 B`, live + Apple `codesign --verify --verbose=4` `valid on disk`), and Apple Silicon `ARM64` Mach-O (`16,628 B`, `codesign --verify --verbose=4` `valid on disk`, `4/4` SHA-256 slots).
- **Real workload stress tests:**
  - **1BRC #1 overall (`bench/1brc/stone_1brc.stone`):** `1B` rows (`13.80 GB`) in `1.01 s` median (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `420.1 KiB` stripped, 5/5 exact SHA-256 `4924cd96...`), beating AVX2 C++20 (`1.787 s` orig / `1.166 s` parity), AVX2 Rust (`1.799 s` orig / `1.526 s` parity), and DuckDB 2.0.1 (`12.789 s`).
  - **KiCad 10 CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`):** Headless `451/451` T3 100k-track DRC in `81.97 ms` vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms` (`595/595` T4 ERC `11.10 ms`, `46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`), plus Native OpenGL 3.3 Desktop GUI (`src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets) opening T3 PCB + 451 DRC + first 1280×720 frame in `325.5 ms` (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).
- **Test gates:** `12/12` `tests/stone/*.stone` suites (`79/79` ASan/UBSan tests + 17-suite fuzzer + `3/3` BFS `verify` models), `8/8` multi-arch bare-metal gate, `68/68` `canon/`+`pkg/` modules (incl. `pkg/openssl` & `pkg/awslc`) passing `stone test`, `100.00 / 100.00` `bench/hillclimb.py` (`312 B` `wasm32`, `2.6 ms` cached check), 5 zero-LLVM `env -i` targets.

*(Disclosure on the pure-Stone crypto/TLS stack in `runtime/crypto.stone`, `runtime/zstd.stone`, and `pkg/pqc/`: `2,695.44 MiB/s` encrypt / `3,246.39 MiB/s` decrypt inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ; passes NIST FIPS 202/203 and SP 800-38D KATs, live `example.com`/`cloudflare.com` PQ-TLS 1.3 interop, `55/55` `zstd` CLI interop, and ASan+LSan+UBSan; no independent third-party human cryptographic audit has been performed per `SECURITY.md`.)*

Curious how other compiler authors handle splitting `requires` entry enforcement from internal division-site guard elision, and how you structure compile-time OS branch pruning for freestanding runtimes.

---

## 4. LinkedIn Post

*(Attach `promo/stone_commercial.mp4` or `promo/stone_kicad_benchmark_card.png` natively; keep the GitHub URL at the bottom.)*

We released Stone 0.2.0 (`v0.2.2` prebuilt binaries) at ModularDevLabs under the MIT License. Both the compiler (`compiler-stone/`, 16 modules) and freestanding runtime (`runtime/`, 14 modules) are now 100% pure Stone — zero `.rs`, zero `.c`, and zero `.h` files in compiler, runtime, and bootstrap.

What is verified in 0.2.0:

1. Double 3-way pure LLVM 23 IR fixed point & 5 OS/arch runtime seeds: `sh bootstrap/build-standalone.sh` verifies `0 B` diff across both `bootstrap/stonec_seed.ll.gz` (`27,306,801 B` raw, `1,185` fns) and `bootstrap/stone_rt_seed.ll.gz` (`4,822,242 B` raw, `964` fns), plus cross-compiled Linux ARM64, macOS ARM64/x64, and Windows 11 runtime seeds verified to ELF / Mach-O / COFF `.obj` with zero POSIX leaks on Windows. Stripped compiler binary: `6.55 MiB` (`6.6×` smaller than `blood 0.0.20`).
2. #1 overall on the One Billion Row Challenge (`bench/1brc/stone_1brc.stone`): `1B` rows (`13.80 GB`, 413 UTF-8 stations) in `1.01 s` median (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `420.1 KiB` stripped, 5/5 exact SHA-256), beating AVX2 C++20 (`1.787 s` orig / `1.166 s` parity), AVX2 Rust (`1.799 s` orig / `1.526 s` parity), and DuckDB 2.0.1 (`12.789 s`).
3. KiCad 10 headless CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`): `451/451` T3 100k-track DRC in `81.97 ms` vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms` (`595/595` T4 ERC `11.10 ms`, `46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`), plus a `973 KB` pure-Stone OpenGL 3.3 Desktop GUI (zero C wrappers, zero wxWidgets) that opens the 100k-track PCB + runs 451 DRC rules + renders the first 1280×720 frame in `325.5 ms` (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).
4. Five live-verified zero-LLVM native targets under `env -i`: Linux x86-64 ELF64 (`1,598 B` / `2,081 B`), Linux ARM64 ELF64 (`2,920 B`), Windows 11 PE32+ (`2,560 B` / `3,072 B`), macOS x86-64 Mach-O (`4,244 B`, Apple `codesign` valid), and Apple Silicon ARM64 Mach-O (`16,628 B`, Apple `codesign` valid).
5. Pure-Stone hardware AES-NI + PQ crypto & Zstd (0 OpenSSL, 0 `libzstd`): `2,695.44 MiB/s` AES-256-GCM encrypt / `3,246.39 MiB/s` decrypt (`2.7×` faster than retired C runtime), FIPS 203 ML-KEM-768, WOTS+/XMSS, live HTTPS PQ-TLS 1.3 (`example.com` 200, `cloudflare.com` 301), `55/55` bidirectional `zstd` interop, ASan+LSan+UBSan clean. Independent third-party human cryptographic audit pending (`SECURITY.md`); swappable to `pkg/openssl` / `pkg/awslc` via zero-C lexical DI.
6. Verification gates: `12/12` `tests/stone/*.stone` suites (`79/79` ASan/UBSan tests + 17-suite fuzzer + `3/3` BFS `verify` models), `8/8` bare-metal multi-arch gate, `68/68` `canon/`+`pkg/` modules passing `stone test`, `100.00 / 100.00` `bench/hillclimb.py` (`312 B` `wasm32`, `2.6 ms` cached check).

Live demos: https://new-stone-age.github.io/stone/
Source, prebuilt `v0.2.2` binaries, and benchmark reports: https://github.com/new-stone-age/stone

---

## 5. Short-Form Video Hooks & YouTube Metadata (`promo/stone_commercial.mp4`)

### Short-Form Hooks (X / Reels / Shorts — First 3 Seconds)

1. **Zero-Rust, Zero-C Bootstrap Hook:**
   "Zero `.rs` files. Zero `.c` files. Zero `.h` files. One shell command compiles a 6.55 MiB pure-Stone compiler and 14-module freestanding runtime to a double 3-way LLVM 23 IR fixed point."
2. **1BRC #1 Overall Hook:**
   "One billion weather rows, 13.80 GB on disk: DuckDB takes 12.8 seconds, AVX2 C++20 takes 1.17 to 1.79 seconds, pure-Stone finishes in 1.01 seconds median at 13.66 GB/s in a 420.1 KiB binary."
3. **KiCad 10 CLI + OpenGL 3.3 GUI Hook:**
   "100,000 PCB tracks + 451 DRC rules + first 1280×720 OpenGL 3.3 frame: KiCad `pcbnew` takes 4.20 seconds in 451 MB of RAM; pure-Stone's 973 KB zero-wxWidgets GUI does it in 325.5 milliseconds."

### YouTube Upload Metadata

- **Title:** `Stone 0.2.0 — 100% Pure-Stone Compiler & Runtime | 1.01s 1BRC, 2.7 GiB/s AES-NI & 325ms OpenGL KiCad (45s)`
- **Thumbnail:** `promo/stone_commercial_poster.png`
- **Description:**
  ```text
  Stone 0.2.0 (MIT License) — Welcome to the New Stone Age. Systems software built to last. Carved in Stone.
  Website: https://new-stone-age.github.io/stone/
  Repository: https://github.com/new-stone-age/stone

  100% pure self-hosted compiler (16 modules, 78/78 unit tests) + 100% pure-Stone freestanding runtime (14 modules): 0 .rs, 0 .c, 0 .h in compiler, runtime, and bootstrap; 6.55 MiB stripped binary (6.6x smaller than blood 0.0.20). Double 3-way LLVM 23 IR fixed point (compiler SHA-256 c352b3bc..., runtime SHA-256 7dfbbc6e...) + 5 OS/arch runtime seeds. 1BRC #1 overall (1.01s median / 1.00s min, 13.66 GB/s). 2,695.44 MiB/s enc / 3,246.39 MiB/s dec pure-Stone AES-NI. 12/12 tests/stone/*.stone suites (79/79 tests + 17-suite fuzzer), 8/8 bare-metal gate, 68/68 canon/+pkg/ modules, 100.00/100.00 hillclimb (312 B wasm32, 2.6 ms check).

  Timestamps:
  0:00 Stone 0.2.0 — 100% Pure-Stone Compiler & Freestanding Runtime (0 Rust, 0 C)
  0:07.5 Demonstratio Static Prover, Multi-Shot Algebraic Effects & extern "C" FFI
  0:14.5 Five Live Zero-LLVM Targets (x86-64 & ARM64: Linux, Win11, macOS codesign)
  0:22.5 1BRC #1 (1.01s), KiCad 10 CLI (81.97 ms) + OpenGL 3.3 GUI (325.5 ms), Pure-Stone AES-NI & PQ-TLS 1.3
  0:30.0 68/68 Modules & Petra 2D/2.5D/3D Native Renders
  0:37.5 Clone & Bootstrap (sh bootstrap/build-standalone.sh)

  Disclosures:
  - Stone has zero .c and zero .h files in its compiler, runtime, and bootstrap; runtime/*.stone compiles directly to freestanding LLVM 23 IR via stone emit-llvm --no-runtime and calls host OS libraries directly via extern "C".
  - ports/stone-kicad/ includes both the 14-module headless CLI/FFI engine and a 973 KB Native OpenGL 3.3 Desktop GUI (zero C wrappers, zero wxWidgets) for fast PCB inspection, DRC, and export rather than replacing KiCad's entire CAD authoring suite.
  - Pure-Stone cryptography and PQ-TLS 1.3 pass NIST FIPS 202/203 & SP 800-38D KATs, live example.com/cloudflare.com interop, and ASan+LSan+UBSan; no independent third-party human cryptographic audit has been performed (SECURITY.md).

  Reproduce locally:
  git clone https://github.com/new-stone-age/stone && cd stone
  sh bootstrap/build-standalone.sh
  ```
- **Tags:** `stone programming language, self hosting compiler, freestanding runtime, LLVM 23, 1BRC, systems programming, ARM64, Mach-O, PE32+, ELF64, algebraic effects, KiCad DRC, OpenGL 3.3, post quantum cryptography, ML-KEM-768, TLS 1.3, AES-NI, zstd, ModularDevLabs`
