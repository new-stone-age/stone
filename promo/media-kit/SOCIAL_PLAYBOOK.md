# Stone 0.2.0 — Launch-Day Social Playbook

Sequenced launch checklist and ready-to-post copy for Show HN, X/Twitter, Lobsters, Reddit (`r/ProgrammingLanguages` and `r/systems`), LinkedIn, and short-form video / YouTube. Every metric matches `docs/KICAD_BENCHMARK_RESULTS.md`, `docs/HILL_CLIMB_LOG.md`, and `SECURITY.md`.

## Launch-Day Timing Checklist (UTC / US Eastern)

| Window | Channel | Action |
|---|---|---|
| `T - 24h` | Repo & Web | On a clean clone with zero Rust on `PATH`, run `sh bootstrap/build-standalone.sh`, `bash compiler-stone/bootstrap.sh`, and `python3 bench/hillclimb.py`. Confirm `promo/stone_commercial.mp4` and `promo/astra-gtm/index.html`. |
| `T - 1h` | YouTube | Upload `promo/stone_commercial.mp4` (1080p HD, 45s) with `promo/stone_commercial_poster.png` so social posts can link directly. |
| `08:30 ET` (`13:30 UTC`) | Hacker News | Submit Show HN linking to `github.com/ModularDevLabs/stone` and post the author comment personally within 60 seconds. Stay online for technical Q&A using [FOUNDER_FAQ.md](FOUNDER_FAQ.md). |
| `09:00 ET` (`14:00 UTC`) | X / Twitter | Publish the 7-post thread attaching `promo/stone_commercial.mp4` to Post 1, `promo/stone_kicad_benchmark_card.png` to Post 4, and the three Petra renders to Post 6. |
| `Day 1` | Lobsters & `r/ProgrammingLanguages` | Post the compiler architecture note (pure LLVM 23 3-way fixed point, resumable multi-shot algebraic effects, `Demonstratio` check splitting, 5 zero-LLVM native targets). Space communities out so every thread gets direct engineering replies. |
| `Day 2` | `r/systems` & LinkedIn | Share the KiCad 10 clean sweep, 5 zero-LLVM x86-64/ARM64 executables, and self-contained PQ-TLS 1.3 / Zstd stack with honest audit and scope boundaries. |

---

## 1. Show HN

Note: Hacker News expects maintainers to write submissions and top comments in their own voice. Treat the draft below as an engineering brief to edit before posting.

**Title:**
`Show HN: Stone 0.2.0 – Pure self-hosted LLVM 23 language, 5 zero-LLVM targets, KiCad 10 CLI`

**Author Comment:**
We just released **Stone 0.2.0** (`github.com/ModularDevLabs/stone`, MIT license). The compiler is now 100% pure self-hosted in Stone with zero `.rs` files and zero Rust on `PATH`.

Here is what is live and reproducible from a clean clone:

1. **Zero-Rust 3-way LLVM 23 IR fixed point (`compiler-stone/`):**
   - One compiler written in six Stone modules (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`), stripping down to a `2.86 MB` binary (`15.7x` smaller than `blood 0.0.20`).
   - Bootstraps via `sh bootstrap/build-standalone.sh` (~90s) from `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` functions) and `runtime/stone_rt.c` (`654 KB` C11 OS/crypto runtime; zero C11 is emitted for Stone source code).
   - `seed.ll == stage2.ll == stage3.ll` with `0 B` diff (SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`).
   - Verification gates: `bash compiler-stone/bootstrap.sh` (`8/8` stages), `python3 bench/hillclimb.py` (`100.00 / 100.00`), `1.5 ms` incremental check cache, `201-282 B` `wasm32`, `65/65` `canon/` (5) + `pkg/` (60) modules passing `stone test` (`0` failures), plus pure-Stone suites in `tests/stone/`.

2. **Five live-verified zero-LLVM direct machine-code targets (`env -i`):**
   - No `clang`, `gcc`, `ld`, `link.exe`, or Xcode required after bootstrap. Supports IEEE-754 `f64`, structs, dynamic `Vec<i64>`, and out-of-bounds traps (`EXIT=101`):
   - Linux `x86_64` ELF64 (`1,598 B` `native_hello` / `2,081 B` full `f64`+struct+`Vec`, live `EXIT=0` / OOB `101`)
   - Linux `ARM64` ELF64 (`2,920 B`, `625` insns, `0` invalid opcodes, live via `qemu-aarch64-static`)
   - Windows 11 `x86_64` PE32+ `.exe` (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Win11 Home Build 26300)
   - macOS `x86_64` Mach-O (`4,244 B`, live on macOS 26.7.4 `25G429`, Apple `codesign --verify --verbose=4` `valid on disk`)
   - Apple Silicon `ARM64` Mach-O (`16,628 B`, Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, `4/4` SHA-256 slots)

3. **Language features:**
   - Compile-time ownership and linear types without lifetime annotations.
   - Resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`), alongside capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`).
   - First-class `extern "C" { fn ... }` FFI with `@sanctuary` purity checking.
   - `Demonstratio` static contract prover and exhaustive BFS `verify` model checker; deterministic RC-1 + scope drops (`2.42 MB` peak RSS, `0` GC sweeps across 200k churn).

4. **14-module KiCad 10 headless engine (`ports/stone-kicad/`):**
   - Headless CLI and C-FFI engine (not KiCad's wxWidgets/OpenGL desktop GUI) covering copper zones, `.kicad_dru` custom rules DSL, 3D STEP AP214 (`17.84 ms`), VRML 2.0 (`17.89 ms`), `.kicad_sym`/`.kicad_mod` libraries, Gerbers (`20.50 ms`), Drill (`16.77 ms`), and SVG (`14.98 ms` 3-layer / `17.33 ms` full).
   - `16/16` default Oracle Parity + `12/12` exact rule-for-rule `--all-rules` parity: `451/451` T3 100k-track DRC in `81.97 ms` (`76.94 ms` default) vs C++20 `-O3` `160.59 ms`, Blood `503.63 ms`, and KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms` vs C++20 `20.01 ms` and Blood `58.76 ms`. `46.68 MB` peak RSS, `965 KB` stripped CLI / `378 KB` `.so`, ASan+LSan+UBSan clean.

5. **Post-Quantum crypto & Zstd (`0` OpenSSL, `0` `libzstd`):**
   - x86-64 AES-NI `998.43 MiB/s`, ML-KEM-768, WOTS+/XMSS, SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), and `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), ASan+LSan+UBSan clean.
   - Audit boundary: passes NIST FIPS 202/203 and SP 800-38D KATs and live interop, while an independent third-party human cryptographic audit is still pending (`SECURITY.md`).

Reproduce locally with zero Rust installed:

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone
sh bootstrap/build-standalone.sh
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py
env -i ./bootstrap/bin/stone emit-arm64-elf compiler-stone/examples/native_hello.stone hello_arm64
```

Happy to dig into the LLVM 23 fixed point, multi-shot effect lowering, ARM64 Mach-O signing, or how `stone-kicad` structures its DRC spatial index.

---

## 2. X / Twitter Launch Thread (7 Posts)

**Post 1 (attach `promo/stone_commercial.mp4`):**
Stone 0.2.0 is out (MIT). 100% pure self-hosted in Stone — 0 `.rs` files, 0 Rust on `PATH`.

- 3-way LLVM 23 IR fixed point (`2.86 MB` stripped compiler)
- 5 live zero-LLVM x86-64 & ARM64 targets (`env -i`)
- Multi-shot algebraic effects + `extern "C"` FFI
- 14-module KiCad 10 clean sweep (`82.0 ms` 100k-track DRC)

Numbers & commands below.

**Post 2 (Zero-Rust LLVM 23 Fixed Point):**
`sh bootstrap/build-standalone.sh` builds Stone 0.2.0 in ~90s from `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` fns) + `runtime/stone_rt.c` (`654 KB` OS/crypto runtime; 0 C11 emitted for Stone code).

`seed.ll == stage2.ll == stage3.ll` (`0 B` diff):
`a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`

`8/8` bootstrap stages · `100.00/100` hillclimb · `65/65` `canon/`+`pkg/` modules.

**Post 3 (5 Live Zero-LLVM Native Targets):**
Under `env -i` (no `clang`, `gcc`, `ld`, `link.exe`, or Xcode), one pure-Stone compiler writes 5 direct targets with `f64`, structs, dynamic `Vec<i64>`, and OOB `EXIT=101`:

- Linux x86-64 ELF64: `1,598 B` / `2,081 B`
- Linux ARM64 ELF64: `2,920 B` (qemu-aarch64 live)
- Win11 PE32+: `2,560 B` / `3,072 B` (Build 26300 live)
- macOS x64 Mach-O: `4,244 B` (`codesign` valid)
- Apple Silicon ARM64 Mach-O: `16,628 B` (`codesign` valid, 4/4 SHA-256 slots)

**Post 4 (attach `promo/stone_kicad_benchmark_card.png`):**
14-module `ports/stone-kicad/` headless CLI/FFI engine (not KiCad's desktop GUI): zones, `.kicad_dru`, STEP AP214 (`17.84 ms`), VRML 2.0 (`17.89 ms`), Gerber, Drill, SVG.

16/16 default + 12/12 exact `--all-rules` parity:
- T3 100k-seg DRC (451/451): `81.97 ms` vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms`
- T4 ERC (595/595): `11.10 ms` vs C++20 `20.01 ms` / Blood `58.76 ms`
- `46.68 MB` peak RSS · `965 KB` CLI · `378 KB` `.so`

**Post 5 (Algebraic Effects, FFI & Proofs):**
Stone 0.2.0 supports:
- Resumable 0-shot, single-shot & true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`)
- Capability offices & stewards (`office`, `steward`, `entrust`, `@sanctuary`, `MemFs`, `FixedClock`)
- First-class `extern "C"` FFI with `@sanctuary` purity
- `Demonstratio` static proofs + BFS `verify` model checker
- `1.5 ms` incremental check cache · `201-282 B` `wasm32`

**Post 6 (PQ Crypto, Zstd & Petra Renders — attach Petra PNGs):**
Zero OpenSSL, zero `libzstd`:
- `998.43 MiB/s` x86-64 AES-NI, ML-KEM-768, WOTS+/XMSS, SHA3-256
- Live PQ-TLS 1.3 (`example.com` 200, `cloudflare.com` 301)
- `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`)
- ASan+LSan+UBSan clean; independent third-party human crypto audit pending (`SECURITY.md`)

Plus `2.42 MB` peak RSS, `0` GC sweeps (200k churn), and Petra 2D/2.5D/3D native renders below.

**Post 7 (CTA):**
Clone and verify Stone 0.2.0 locally with zero Rust installed:

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone
sh bootstrap/build-standalone.sh
bash compiler-stone/bootstrap.sh
```

MIT License · https://github.com/ModularDevLabs/stone

---

## 3. Lobsters & `r/ProgrammingLanguages`

**Title:**
`Stone 0.2.0: Pure self-hosted LLVM 23 compiler, resumable multi-shot algebraic effects, and 5 zero-LLVM native backends`

**Body:**
We just cut **Stone 0.2.0** (`github.com/ModularDevLabs/stone`, MIT). The previous Rust bootstrap compiler has been deleted completely (`0` `.rs` files, `0` Rust toolchain manifests or lockfiles). Stone's sole compiler now lives in `compiler-stone/` (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`) and strips to `2.86 MB` (`15.7x` smaller than `blood 0.0.20`).

Compiler and language details:

- **3-way pure LLVM 23 IR fixed point:** `sh bootstrap/build-standalone.sh` (~90s, zero Rust on `PATH`) compiles `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` functions) and `runtime/stone_rt.c` (`654 KB` C11 OS/crypto runtime; Stone code itself lowers directly to LLVM 23 IR with zero C11 emitted), converging `seed.ll == stage2.ll == stage3.ll` with `0 B` diff (SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`).
- **Algebraic effects and capability stewardship:** Stone pairs scoped capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`) with resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`).
- **Ownership, `extern "C"` FFI, proofs, and model checking:** Compile-time ownership and linear types without lifetime annotations; first-class `extern "C" { fn ... }` FFI checked against `@sanctuary` purity; `Demonstratio` static contract prover (splits division-by-zero from `i64::MIN / -1` overflow checks on x86-64); exhaustive BFS `verify` model checker; deterministic RC-1 + scope drops (`2.42 MB` peak RSS, `0` GC sweeps across 200k churn).
- **Five live-verified zero-LLVM direct backends (`env -i`):** Linux `x86_64` ELF64 (`1,598 B` `native_hello` / `2,081 B` full `f64`+struct+`Vec`), Linux `ARM64` ELF64 (`2,920 B`, `625` insns, live via `qemu-aarch64-static`), Windows 11 `x86_64` PE32+ (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Win11 Build 26300), macOS `x86_64` Mach-O (`4,244 B`, live + Apple `codesign --verify --verbose=4` `valid on disk` on macOS 26.7.4), and Apple Silicon `ARM64` Mach-O (`16,628 B`, `codesign --verify --verbose=4` `valid on disk`, `4/4` SHA-256 slots). All support `f64`, structs, dynamic `Vec<i64>`, and OOB exit `101`.
- **Real workload stress test (`ports/stone-kicad/`):** 14-module headless KiCad 10 engine (zones, `.kicad_dru`, STEP AP214, VRML 2.0, Gerbers, Drill, SVG — CLI/FFI only, not the desktop GUI) hitting `16/16` default + `12/12` exact `--all-rules` parity (`451/451` T3 100k-track DRC in `81.97 ms` vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms`; `46.68 MB` peak RSS; `965 KB` CLI / `378 KB` `.so`).
- **Test gates:** `bash compiler-stone/bootstrap.sh` (`8/8`), `python3 bench/hillclimb.py` (`100.00 / 100.00`), `1.5 ms` incremental check cache, `201-282 B` `wasm32`, `65/65` `canon/`+`pkg/` modules passing `stone test`.

*(Disclosure on the bundled crypto/TLS stack in `runtime/stone_rt.c` and `pkg/pqc/`: passes NIST FIPS 202/203 and SP 800-38D KATs, live `example.com`/`cloudflare.com` PQ-TLS 1.3 interop, `55/55` `zstd` CLI interop, and ASan+LSan+UBSan; independent third-party human cryptographic audit is pending per `SECURITY.md`.)*

Curious how other compiler authors handle splitting `requires` entry enforcement from internal division-site guard elision, and where people draw the line between a direct zero-LLVM dev backend and full LLVM IR.

---

## 4. LinkedIn Post

*(Attach `promo/stone_commercial.mp4` or `promo/stone_kicad_benchmark_card.png` natively; keep the GitHub URL at the bottom.)*

We released Stone 0.2.0 at ModularDevLabs under the MIT License. The compiler is now 100% pure self-hosted in Stone with zero Rust files in the repository.

What is verified in 0.2.0:

1. Pure LLVM 23 self-hosting: `sh bootstrap/build-standalone.sh` (~90s, zero Rust on `PATH`) compiles `bootstrap/stonec_seed.ll.gz` (`16,395,634 B` LLVM 23 IR, `814` functions) and `runtime/stone_rt.c` (`654 KB` OS/crypto runtime; zero C11 emitted for Stone code) to a 3-way bit-for-bit fixed point (`seed.ll == stage2.ll == stage3.ll`, `0 B` diff). Stripped compiler binary: `2.86 MB`.
2. Five live-verified zero-LLVM native targets under `env -i` (supporting `f64`, structs, dynamic `Vec<i64>`, and OOB exit `101`): Linux x86-64 ELF64 (`1,598 B` / `2,081 B`), Linux ARM64 ELF64 (`2,920 B` via `qemu-aarch64-static`), Windows 11 PE32+ (`2,560 B` / `3,072 B` on Build 26300), macOS x86-64 Mach-O (`4,244 B`, Apple `codesign` valid on macOS 26.7.4), and Apple Silicon ARM64 Mach-O (`16,628 B`, Apple `codesign` valid, `4/4` SHA-256 slots).
3. 14-module KiCad 10 headless CLI/FFI engine (`ports/stone-kicad/`, excluding desktop GUI): `16/16` default + `12/12` exact `--all-rules` parity (`451/451` T3 100k-seg DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms`; `46.68 MB` peak RSS; `965 KB` CLI / `378 KB` `.so`).
4. Language & verification gates: resumable 0-shot, single-shot, and multi-shot algebraic effect handlers, capability offices/stewards, first-class `extern "C"` FFI, `Demonstratio` static proofs, BFS `verify`, `8/8` bootstrap stages, `100.00/100.00` hillclimb scorecard, `1.5 ms` check cache, and `65/65` `canon/`+`pkg/` modules passing `stone test`.
5. Built-in post-quantum crypto & Zstd (0 OpenSSL, 0 `libzstd`): `998.43 MiB/s` AES-NI, ML-KEM-768, WOTS+/XMSS, live HTTPS PQ-TLS 1.3 (`example.com` 200, `cloudflare.com` 301), `55/55` bidirectional `zstd` interop, ASan+LSan+UBSan clean. Independent third-party human cryptographic audit pending (`SECURITY.md`).

Source, bootstrap scripts, and benchmark reports: https://github.com/ModularDevLabs/stone

---

## 5. Short-Form Video Hooks & YouTube Metadata (`promo/stone_commercial.mp4`)

### Short-Form Hooks (X / Reels / Shorts — First 3 Seconds)

1. **Zero-Rust Bootstrap Hook:**
   "Zero `.rs` files. Zero Rust toolchain. One 90-second shell command compiles a 2.86 MB self-hosted LLVM 23 compiler to a bit-for-bit 3-way IR fixed point."
2. **Five Zero-LLVM Targets Hook:**
   "Run `env -i` — empty `PATH`, no Clang, no GCC, no Xcode. Stone writes runnable x86-64 and ARM64 binaries for Linux, Windows 11, and Apple Silicon right to disk."
3. **KiCad 10 Clean Sweep Hook:**
   "100,000 PCB tracks, full `--all-rules` DRC parity (451/451 violations): KiCad takes 6.2 seconds, Blood takes 503 ms, C++20 takes 161 ms, pure-Stone takes 82 ms in 47 MB of RAM."

### YouTube Upload Metadata

- **Title:** `Stone 0.2.0 — 100% Pure Self-Hosted LLVM 23 Language | 5 Zero-LLVM Targets & KiCad 10 Clean Sweep (45s)`
- **Thumbnail:** `promo/stone_commercial_poster.png`
- **Description:**
  ```text
  Stone 0.2.0 (MIT License) — Systems software built to last. Carved in Stone.
  Repository: https://github.com/ModularDevLabs/stone

  100% pure self-hosted in Stone (0 .rs files, 0 Rust on PATH, 2.86 MB stripped binary, 3-way LLVM 23 IR fixed point SHA-256 a91972fa..., 8/8 bootstrap stages, 100.00/100.00 hillclimb, 65/65 canon/+pkg/ modules passing).

  Timestamps:
  0:00 Stone 0.2.0 — 100% Zero-Rust LLVM 23 Self-Hosting
  0:07.5 Demonstratio Static Prover, Multi-Shot Algebraic Effects & extern "C" FFI
  0:14.5 Five Live Zero-LLVM Targets (x86-64 & ARM64: Linux, Win11, macOS codesign)
  0:22.5 14-Module KiCad 10 Clean Sweep (82.0 ms DRC), PQ-TLS 1.3 & 55/55 Zstd
  0:30.0 65/65 Modules & Petra 2D/2.5D/3D Native Renders (0 GC sweeps)
  0:37.5 Clone & Bootstrap (sh bootstrap/build-standalone.sh)

  Disclosures:
  - ports/stone-kicad/ is a headless CLI/FFI engine, not KiCad's wxWidgets/OpenGL desktop GUI.
  - runtime/stone_rt.c (654 KB) is Stone's C11 OS/crypto runtime library; zero C11 is emitted for Stone source code.
  - Cryptography and PQ-TLS 1.3 pass NIST FIPS 202/203 & SP 800-38D KATs, live example.com/cloudflare.com interop, and ASan+LSan+UBSan; independent third-party human cryptographic audit is pending (SECURITY.md).

  Reproduce locally:
  git clone https://github.com/ModularDevLabs/stone && cd stone
  sh bootstrap/build-standalone.sh
  ```
- **Tags:** `stone programming language, self hosting compiler, LLVM 23, systems programming, ARM64, Mach-O, PE32+, ELF64, algebraic effects, KiCad DRC, post quantum cryptography, ML-KEM-768, TLS 1.3, AES-NI, zstd, ModularDevLabs`
