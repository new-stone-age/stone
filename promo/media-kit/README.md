# Stone 0.2.0 Media Kit

Press assets, verified engineering measurements, brand guidelines, and launch materials for **Stone 0.2.0** (`github.com/new-stone-age/stone`), a 100% pure self-hosted, zero-GC systems programming language with a 100% pure-Stone freestanding runtime (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap) from ModularDevLabs.

Tagline: **Welcome to the New Stone Age.** / **Systems software built to last. Carved in Stone.**

## Contents

| Document | Purpose |
|---|---|
| [PRESS_RELEASE.md](PRESS_RELEASE.md) | Launch press release, technical fact sheet, and copy-paste verification commands for Stone 0.2.0 |
| [COMMERCIAL_STORYBOARD.md](COMMERCIAL_STORYBOARD.md) | 45-second 6-scene shot list for `promo/stone_commercial.mp4`, audio cue sheet, and voiceover script |
| [FOUNDER_FAQ.md](FOUNDER_FAQ.md) | Direct answers to sceptical engineering questions on zero-Rust/zero-C pure-Stone self-hosting, the 14-module freestanding runtime & 3-OS seeds, #1 overall 1BRC, `stone-kicad` CLI/FFI + Native OpenGL 3.3 GUI, zero-LLVM targets, algebraic effects, Blood/Rust comparisons, and crypto audit status |
| [SOCIAL_PLAYBOOK.md](SOCIAL_PLAYBOOK.md) | Launch-day timing and copy for Show HN, X/Twitter, Lobsters, `r/ProgrammingLanguages`, `r/systems`, LinkedIn, and short-form video hooks |
| [BRAND_GUIDELINES.md](BRAND_GUIDELINES.md) | Color palette, typography, keystone mark rules (`assets/icon.svg`), and editorial voice |
| [../LAUNCH_KIT.md](../LAUNCH_KIT.md) | Master launch index linking the site, commercial, showcases, and media kit |
| [../astra-gtm/README.md](../astra-gtm/README.md) | Offline interactive proof and 5-target binary inspector (`promo/astra-gtm/index.html`) |

## Visual and Web Assets

### Flagship Web and Video
- `site/index.html`: Flagship editorial launch site
- `site/getting-started.html`: Interactive 10-minute Getting Started web guide
- `site/llms.txt`: Machine-readable technical summary for indexing and tooling
- `promo/stone_commercial.mp4`: 45-second 1080p HD launch commercial
- `promo/stone_commercial_poster.png`: Static poster frame for video embeds
- `promo/astra-gtm/index.html`: Offline interactive proof, 5-target hex inspector, and benchmark explorer

### Emblem and Social Cards
- `assets/icon.svg`: Faceted architectural keystone vector mark (128x128 viewBox, SVG)
- `promo/stone_launch_hero.png`: 16:9 hero banner for GitHub, articles, and X
- `promo/stone_ecosystem_card.png`: 16:9 technical summary card
- `promo/stone_announcement_card.png`: 16:9 release announcement card
- `promo/stone_kicad_benchmark_card.png`: 16:9 benchmark comparison card for the 14-module KiCad 10 clean sweep
- `promo/media-kit/stone_og_card_1200x630.png`: 1200×630 Obsidian + Cobalt Open Graph link preview card
- `promo/media-kit/stone_github_social_1280x640.png`: 1280×640 GitHub repository Social Preview card
- `promo/media-kit/stone_avatar_1024x1024.png`: 1024×1024 Obsidian + Cobalt monolith avatar (GitHub org, X, Discord, YouTube)
- `promo/media-kit/stone_x_banner_1500x500.png`: 1500×500 X / Twitter header banner (bottom-left clear for profile avatar overlay)

### Native Stone Showcases and Workloads
Every render below came from compiled Stone binaries inside this repository with zero external graphics or media libraries:

- `assets/showcase/petra_terrain_3d.png`: Petra 3D Z-buffered Phong alpine terrain rasterizer
- `assets/showcase/petra_raycast_25d.png`: Petra 2.5D DDA sandstone labyrinth raycaster
- `assets/showcase/petra_orbital_2d.png`: Petra 2D deterministic orbital mechanics simulation
- `assets/showcase/sanctum_playable.png`: `opus/sanctum-playable` (6,330 B WASM32 build and 186.5 FPS TrueColor terminal engine)

Additional engineering showcases in the repository:
- `bench/1brc/stone_1brc.stone`: One Billion Row Challenge — #1 overall (`1.01 s` median / `1.00 s` min, `13.66 GB/s`, `990M rows/s`, `420.1 KiB` stripped, 5/5 exact SHA-256)
- `ports/stone-kicad/`: 16-module headless KiCad 10 PCB/schematic DRC, ERC, Gerber, Drill, SVG, and 3D STEP/VRML engine + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets; `325.5 ms` T3 open+DRC+render vs `pcbnew` `4.20 s`, `12.9×` faster)
- `tests/stone/`: `12/12` pure-Stone regression & fuzz suites (`79/79` ASan/UBSan tests + 17-suite continuous mutation fuzzer + `3/3` BFS `verify` models + `8/8` multi-arch bare-metal gate) covering core language, algebraic effects, `extern "C"` FFI, freestanding pointers, SIMD/bitops, PQ-TLS 1.3/Zstd, memory, and BFS `verify` models
- `suites/basilica-net/`: `basilica-net` HTTP/1.1 router (`42,990 req/s` at flat `8.5 MB` RSS)
- `pkg/pqc/`: Pure-Stone NIST FIPS 202/203 ML-KEM-768 and WOTS+/XMSS post-quantum package
- `pkg/gpu/` + `pkg/shader/`: WebGPU-style 3D rasterizer pipeline and Khronos SPIR-V binary emitter

## Verified Quick Facts (Stone 0.2.0)

All numbers below come from live local verification gates (`docs/KICAD_BENCHMARK_RESULTS.md`, `docs/HILL_CLIMB_LOG.md`, `bench/1brc/README.md`), tested with `0` `.rs`, `0` `.c`, and `0` `.h` files in compiler, runtime, and bootstrap.

| Area | Verified Metric |
|---|---|
| Compiler, Runtime & License | 100% pure self-hosted compiler (`compiler-stone/`: 16 Stone modules `ast`, `lexer`, `parser`, `typeck`, `ownership`, `verifier`, `codegen_c`, `codegen_wasm`, `codegen_llvm`, `codegen_x64`, `main`, `arm64`, `driver`, `fmt`, `lint`, `lsp`; `78/78` unit tests) + 100% pure-Stone freestanding runtime (`runtime/`: 14 modules `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`); `0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap; `6.55 MiB` stripped compiler (`6.6×` smaller than `blood 0.0.20` at `45.0 MB`); MIT OR Apache-2.0 |
| Double 3-Way LLVM 23 Fixed Point & 5 OS/Arch Seeds | `sh bootstrap/build-standalone.sh` (`0 B` diff): compiler seed `bootstrap/stonec_seed.ll.gz` (`2.86 MiB` gz, `27,306,801 B` raw, `1,185` fns) `seed.ll == stage2.ll == stage3.ll` (SHA-256 `c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb`) + Linux runtime seed `bootstrap/stone_rt_seed.ll.gz` (`687 KiB` gz, `4,822,242 B` raw, `964` fns) `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` (SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`); cross-OS runtime seeds `stone_rt_seed_linux_arm64.ll.gz` (`683 KiB`), `stone_rt_seed_macos_arm64.ll.gz` (`682 KiB`), `stone_rt_seed_macos_x64.ll.gz` (`686 KiB`), `stone_rt_seed_windows.ll.gz` (`693 KiB`) all cross-compiled & OS-import verified to ELF / Mach-O / COFF `.obj` with zero POSIX leaks on Windows |
| Verification Gates | `12/12` `tests/stone/*.stone` suites (`79/79` ASan/UBSan tests + 17-suite continuous mutation fuzzer + `3/3` BFS `verify` models), `8/8` multi-arch bare-metal gate, `68/68` `canon/` (5) + `pkg/` (63, incl. `pkg/engine3d`, `pkg/openssl`, `pkg/awslc`) modules passing `stone test` (`0` failures), `100.00 / 100.00` `python3 bench/hillclimb.py` (`312 B` `wasm32`, `2.6 ms` cached check), 5 zero-LLVM `env -i` targets, `bash compiler-stone/bootstrap.sh` (`8/8` stages) |
| Language Features | Compile-time ownership and linear types without lifetime annotations; resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`); capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, explicit `Unsafe` office for raw pointers & FFI, virtual-root `MemFs`, nested `FixedClock`); `must_use` + debug checked signed overflow; first-class `extern "C" { fn ... }` FFI; `Demonstratio` static contract prover; exhaustive BFS `verify` model checker |
| One Billion Row Challenge (`bench/1brc/stone_1brc.stone`) — #1 Overall | `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` Peak RSS, `420.1 KiB` stripped, 5/5 exact SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`); beats original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`) |
| 5 Live Zero-LLVM Native Targets (`env -i`) | Direct machine code with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode supporting `f64`, structs, dynamic `Vec<i64>`, and OOB trap `EXIT=101`: Linux `x86_64` ELF64 (`1,598 B` `native_hello` / `2,081 B` full), Linux `ARM64` ELF64 (`2,920 B` full, `625` insns, `0` invalid opcodes, live via `qemu-aarch64-static`), Windows 11 `x86_64` PE32+ (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Win11 Build 26300), macOS `x86_64` Mach-O (`4,244 B`, live on macOS 26.7.4 `25G429`, Apple `codesign --verify --verbose=4` `valid on disk`), Apple Silicon `ARM64` Mach-O (`16,628 B`, `codesign --verify --verbose=4` `valid on disk`, `4/4` SHA-256 slots) |
| KiCad 10 Headless CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`) | Headless CLI/FFI (`16/16` default + `12/12` exact `--all-rules` parity): `451/451` T3 DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms`; `46.68 MB` peak RSS; `965 KB` CLI / `378 KB` `.so`; STEP AP214 (`17.84 ms`), VRML 2.0 (`17.89 ms`), Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` / `17.33 ms`). Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets): opens 100k-track T3 PCB + runs 451 DRC rules + renders first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster) |
| Pure-Stone Hardware AES-NI, PQ Crypto, TLS 1.3 & Zstd | `100%` pure Stone (`runtime/crypto.stone`, `runtime/zstd.stone`, `pkg/pqc/`), zero OpenSSL, zero `libzstd`: LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`cpuid` dispatch + portable fallback) at **`2,695.44 MiB/s`** raw AES-256-GCM encrypt (`2.7×` faster than retired C runtime) and **`3,246.39 MiB/s`** decrypt; FIPS 203 ML-KEM-768, WOTS+/XMSS, FIPS 202 SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), ASan+LSan+UBSan clean |
| Memory Runtime | Deterministic RC-1 + statement/scope drops (64 MiB cycle fallback): `2.42 MB` peak RSS and `0` GC sweeps across 200k allocation churn |

## Honest Boundaries

Keep these three scope boundaries intact whenever quoting Stone 0.2.0:

1. **Cryptographic audit status:** Stone's 100% pure-Stone cryptography and TLS 1.3 pass NIST FIPS 202/203 and SP 800-38D Known Answer Tests, live public internet interop (`example.com`, `cloudflare.com`), and ASan+LSan+UBSan checks, and have not yet undergone an independent third-party human cryptographic audit (see `SECURITY.md`).
2. **Freestanding runtime & OS ABI boundary:** Stone has **zero `.rs`, zero `.c`, and zero `.h` files** in its compiler, runtime, and bootstrap. Its 14-module freestanding runtime (`runtime/*.stone`) compiles directly to LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning (Linux libc/libm/libpthread, macOS libSystem, Windows 11 UCRT/Kernel32/Advapi32/Winsock2 — the same architecture as Rust, Zig, Go, and Blood).
3. **`stone-kicad` scope:** `ports/stone-kicad/` ships both a 14-module headless CLI/C-FFI engine (DRC, ERC, fabrication & 3D export) and a pure-Stone Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets) that opens 100k-track PCBs, runs 451 DRC rules, and renders in `325.5 ms` — targeting fast PCB viewing, verification, and export rather than replacing KiCad's entire interactive schematic/PCB authoring suite.

## Reproduce Locally (Zero Rust, Zero C/H Runtime)

```sh
git clone https://github.com/new-stone-age/stone && cd stone

# 1. Double 3-way pure LLVM 23 fixed-point bootstrap (compiler + runtime, 0 B diff)
sh bootstrap/build-standalone.sh

# 2. 8-stage self-hosted compiler verification gate
bash compiler-stone/bootstrap.sh

# 3. 100.00 / 100.00 pure-Stone soundness, proof, cache (1.9 ms), and wasm32 (201 B) scorecard
python3 bench/hillclimb.py

# 4. Run 9/9 pure-Stone test suites (47/47 tests + 3/3 BFS verify models)
./bootstrap/bin/stone test tests/stone/core_language.stone
./bootstrap/bin/stone test tests/stone/algebraic_effects.stone
./bootstrap/bin/stone test tests/stone/extern_c_ffi.stone
./bootstrap/bin/stone test tests/stone/freestanding_ptr.stone
./bootstrap/bin/stone test tests/stone/simd_bitops_inline.stone
./bootstrap/bin/stone test tests/stone/crypto_tls_zstd.stone
./bootstrap/bin/stone test tests/stone/memory_and_perf.stone
./bootstrap/bin/stone verify tests/stone/verify_models.stone

# 5. Direct zero-LLVM executables under an empty environment (env -i)
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone hello_x64
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone hello_arm64
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone hello_win11.exe
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone hello_macos_x64
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone hello_macos_arm64
```

## Usage License and Attribution

All documentation, renders, video files, and brand assets in `promo/` and `assets/` are released under the **MIT License** (`LICENSE`). Journalists, writers, educators, and creators may crop, quote, redistribute, and embed these materials with attribution to **ModularDevLabs / Stone (`github.com/new-stone-age/stone`)**.

When using `assets/icon.svg`, keep the keystone proportions and clear-space rules in [BRAND_GUIDELINES.md](BRAND_GUIDELINES.md).

## Press Contact

- Repository & Issues: `https://github.com/new-stone-age/stone`
- Organization: ModularDevLabs
- Inquiries: Open an issue or discussion labeled `press` on `github.com/new-stone-age/stone`
