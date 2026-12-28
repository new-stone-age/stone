# Stone 0.2.0 Media Kit

Press assets, verified engineering measurements, brand guidelines, and launch materials for **Stone 0.2.0** (`github.com/ModularDevLabs/stone`), a 100% self-hosted, zero-GC systems programming language from ModularDevLabs.

Tagline: **Stone: Systems software built to last.** / **Carved in Stone.**

## Contents

| Document | Purpose |
|---|---|
| [PRESS_RELEASE.md](PRESS_RELEASE.md) | Launch press release, technical fact sheet, and copy-paste verification commands for Stone 0.2.0 |
| [COMMERCIAL_STORYBOARD.md](COMMERCIAL_STORYBOARD.md) | 45-second 6-scene shot list for `promo/stone_commercial.mp4`, audio cue sheet, and voiceover script |
| [FOUNDER_FAQ.md](FOUNDER_FAQ.md) | Direct answers to sceptical engineering questions on zero-Rust self-hosting, `runtime/stone_rt.c`, zero-LLVM targets, `stone-kicad`, algebraic effects, Blood/Rust comparisons, and crypto audit status |
| [SOCIAL_PLAYBOOK.md](SOCIAL_PLAYBOOK.md) | Launch-day timing and copy for Show HN, X/Twitter, Lobsters, `r/ProgrammingLanguages`, `r/systems`, LinkedIn, and short-form video hooks |
| [BRAND_GUIDELINES.md](BRAND_GUIDELINES.md) | Color palette, typography, keystone mark rules (`assets/icon.svg`), and editorial voice |
| [../LAUNCH_KIT.md](../LAUNCH_KIT.md) | Master launch index linking the site, commercial, showcases, and media kit |
| [../astra-gtm/README.md](../astra-gtm/README.md) | Offline interactive proof and 5-target binary inspector (`promo/astra-gtm/index.html`) |

## Visual and Web Assets

### Flagship Web and Video
- `site/index.html`: Flagship launch site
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
- `promo/media-kit/stone_og_card_1200x630.png`: 1200x630 Open Graph link preview card

### Native Stone Showcases and Workloads
Every render below came from compiled Stone binaries inside this repository with zero external graphics or media libraries:

- `assets/showcase/petra_terrain_3d.png`: Petra 3D Z-buffered Phong alpine terrain rasterizer
- `assets/showcase/petra_raycast_25d.png`: Petra 2.5D DDA sandstone labyrinth raycaster
- `assets/showcase/petra_orbital_2d.png`: Petra 2D deterministic orbital mechanics simulation
- `assets/showcase/sanctum_playable.png`: `opus/sanctum-playable` (6,330 B WASM32 build and 186.5 FPS TrueColor terminal engine)

Additional engineering showcases in the repository:
- `ports/stone-kicad/`: 14-module headless KiCad 10 PCB/schematic DRC, ERC, Gerber, Drill, SVG, and 3D STEP/VRML engine
- `tests/stone/`: Pure-Stone regression suites covering core language, algebraic effects, `extern "C"` FFI, PQ-TLS 1.3/Zstd, memory, and BFS `verify` models
- `suites/basilica-net/`: `basilica-net` HTTP/1.1 router (`42,990 req/s` at flat `8.5 MB` RSS)
- `pkg/pqc/`: Pure-Stone NIST FIPS 202/203 ML-KEM-768 and WOTS+/XMSS post-quantum package
- `pkg/gpu/` + `pkg/shader/`: WebGPU-style 3D rasterizer pipeline and Khronos SPIR-V binary emitter

## Verified Quick Facts (Stone 0.2.0)

All numbers below come from local verification gates recorded in `docs/KICAD_BENCHMARK_RESULTS.md` and `docs/HILL_CLIMB_LOG.md`, tested with zero Rust installed on `PATH`.

| Area | Verified Metric |
|---|---|
| Compiler & License | 100% pure self-hosted in Stone (`compiler-stone/`: `main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`), `0` `.rs` files, `0` Rust dependency, `2.86 MB` stripped binary (`15.7x` smaller than `blood 0.0.20`), MIT License |
| 3-Way LLVM 23 Fixed Point | `sh bootstrap/build-standalone.sh` (~90s) from `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` functions) + `runtime/stone_rt.c` (`654 KB` OS/crypto runtime; zero C11 emitted for Stone code). `seed.ll == stage2.ll == stage3.ll` (`0 B` diff, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`) |
| Verification Gates | `bash compiler-stone/bootstrap.sh` (`8/8` stages), `python3 bench/hillclimb.py` (`100.00 / 100.00`), incremental check cache `1.5 ms`, `wasm32` output `201-282 B`, `65/65` `canon/` (5) + `pkg/` (60) modules passing `stone test` (`0` failures), pure-Stone regression suites in `tests/stone/` |
| Language Features | Compile-time ownership and linear types without lifetime annotations; resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`); capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`); first-class `extern "C" { fn ... }` FFI; `Demonstratio` static contract prover; exhaustive BFS `verify` model checker |
| 5 Live Zero-LLVM Native Targets (`env -i`) | Direct machine code with zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode supporting `f64`, structs, dynamic `Vec<i64>`, and OOB trap `EXIT=101`: Linux `x86_64` ELF64 (`1,598 B` `native_hello` / `2,081 B` full), Linux `ARM64` ELF64 (`2,920 B` full, `625` insns, `0` invalid opcodes, live via `qemu-aarch64-static`), Windows 11 `x86_64` PE32+ (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Win11 Build 26300), macOS `x86_64` Mach-O (`4,244 B`, live on macOS 26.7.4 `25G429`, Apple `codesign --verify --verbose=4` `valid on disk`), Apple Silicon `ARM64` Mach-O (`16,628 B`, `codesign --verify --verbose=4` `valid on disk`, `4/4` SHA-256 slots) |
| 14-Module KiCad 10 Clean Sweep (`ports/stone-kicad/`) | Zones, `.kicad_dru` custom rules DSL, 3D STEP AP214 (`17.84 ms`) & VRML 2.0 (`17.89 ms`), `.kicad_sym`/`.kicad_mod` libraries, Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full). `16/16` default Oracle Parity + `12/12` exact `--all-rules` parity (`451/451` T3 DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms` vs C++20 `20.01 ms`, Blood `58.76 ms`), `46.68 MB` peak RSS, `965 KB` stripped CLI / `378 KB` `.so`, ASan+LSan+UBSan clean |
| Post-Quantum Crypto, TLS 1.3 & Zstd | Zero OpenSSL, zero `libzstd`: x86-64 AES-NI `998.43 MiB/s`, ML-KEM-768, WOTS+/XMSS, SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), ASan+LSan+UBSan clean |
| Memory Runtime | Deterministic RC-1 + statement/scope drops (64 MiB cycle fallback): `2.42 MB` peak RSS and `0` GC sweeps across 200k allocation churn |

## Honest Boundaries

Keep these three scope boundaries intact whenever quoting Stone 0.2.0:

1. **Cryptographic audit status:** Stone's self-contained cryptography and TLS 1.3 pass NIST FIPS 202/203 and SP 800-38D Known Answer Tests, live public internet interop (`example.com`, `cloudflare.com`), and ASan+LSan+UBSan checks, and have not yet undergone an independent third-party human cryptographic audit (see `SECURITY.md`).
2. **Runtime library boundary:** Stone compiles Stone source directly to LLVM 23 IR (or direct machine code via `emit-*`) and emits zero C11 for Stone code. `runtime/stone_rt.c` (`654 KB`) is Stone's C11 OS, memory, crypto, TLS, and Zstd runtime library linked into full LLVM-compiled binaries.
3. **`stone-kicad` scope:** `ports/stone-kicad/` is a headless CLI and C-FFI engine for PCB/schematic DRC, ERC, and fabrication/3D export. It does not replace KiCad's wxWidgets/OpenGL desktop GUI.

## Reproduce Locally (Zero Rust Required)

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone

# 1. Pure LLVM 23 3-way fixed-point bootstrap (~90s, zero Rust on PATH)
sh bootstrap/build-standalone.sh

# 2. 8-stage self-hosted compiler verification gate
bash compiler-stone/bootstrap.sh

# 3. 100.00 / 100.00 pure-Stone soundness, proof, cache, and perf scorecard
python3 bench/hillclimb.py

# 4. Run pure-Stone test suites
./bootstrap/bin/stone test tests/stone/core_language.stone
./bootstrap/bin/stone test tests/stone/algebraic_effects.stone
./bootstrap/bin/stone test tests/stone/extern_c_ffi.stone
./bootstrap/bin/stone test tests/stone/crypto_tls_zstd.stone
./bootstrap/bin/stone verify tests/stone/verify_models.stone

# 5. Direct zero-LLVM executables under an empty environment (env -i)
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone hello_x64
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone hello_arm64
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone hello_win11.exe
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone hello_macos_x64
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone hello_macos_arm64
```

## Usage License and Attribution

All documentation, renders, video files, and brand assets in `promo/` and `assets/` are released under the **MIT License** (`LICENSE`). Journalists, writers, educators, and creators may crop, quote, redistribute, and embed these materials with attribution to **ModularDevLabs / Stone (`github.com/ModularDevLabs/stone`)**.

When using `assets/icon.svg`, keep the keystone proportions and clear-space rules in [BRAND_GUIDELINES.md](BRAND_GUIDELINES.md).

## Press Contact

- Repository & Issues: `https://github.com/ModularDevLabs/stone`
- Organization: ModularDevLabs
- Inquiries: Open an issue or discussion labeled `press` on `github.com/ModularDevLabs/stone`
