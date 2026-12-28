# Stone 0.2.0 — Launch Kit

Launch index for **Stone 0.2.0** (*Stone — Systems software built to last. Carved in Stone.*), published by ModularDevLabs under the MIT License at `https://github.com/ModularDevLabs/stone`.

Every figure below comes from reproducible zero-Rust runs on Linux x86-64, Linux ARM64 (`qemu-aarch64-static`), Windows 11 Home (Build 26300), and macOS 26.7.4 (`25G429`): `sh bootstrap/build-standalone.sh` (90s), `bash compiler-stone/bootstrap.sh` (`8/8` stages), `python3 bench/hillclimb.py` (`100.00 / 100.00`), `65/65` `canon/` + `pkg/` tests via `./bootstrap/bin/stone test`, and the 14-module `ports/stone-kicad/` benchmark suite.

---

## Launch Hub & Flagship Assets

| Asset | Path | Notes |
|---|---|---|
| Flagship Website | [`../site/index.html`](../site/index.html) | Main Stone 0.2.0 site with 5 interactive compiler sandboxes (`../site/llms.txt` for LLM/agent discovery) |
| Static Launch Hub | [`index.html`](index.html) | Single-page Stone 0.2.0 launch overview, asset gallery, KiCad 10 results, and quickstart commands |
| KiCad 10 Benchmark Card (16:9) | [`stone_kicad_benchmark_card.png`](stone_kicad_benchmark_card.png) | 14-module KiCad 10 clean sweep vs C++20 `-O3`, `blood-kicad-cli`, and `kicad-cli 10.0.9` |
| 45s 1080p Commercial | [`stone_commercial.mp4`](stone_commercial.mp4) | 6-scene HD launch film; poster at [`stone_commercial_poster.png`](stone_commercial_poster.png) |
| Hero Launch Banner (16:9) | [`stone_launch_hero.png`](stone_launch_hero.png) | Faceted limestone keystone lockup for GitHub README, blog header, and social cards |
| Announcement Card (16:9) | [`stone_announcement_card.png`](stone_announcement_card.png) | Stone 0.2.0 release graphic |
| Ecosystem Summary Card (16:9) | [`stone_ecosystem_card.png`](stone_ecosystem_card.png) | Zero-LLVM targets, Post-Quantum crypto, and 65-module overview |
| Open Graph Preview (1200×630) | [`media-kit/stone_og_card_1200x630.png`](media-kit/stone_og_card_1200x630.png) | Social link card for X, HN, LinkedIn, and Discord |
| Vector Emblem | [`../assets/icon.svg`](../assets/icon.svg) | Faceted architectural keystone SVG mark |
| Astra GTM Strategy & Deck | [`astra-gtm/README.md`](astra-gtm/README.md) | Positioning critique, copy deck (`astra-gtm/LAUNCH_COPY_DECK.md`), and presentation ([`astra-gtm/index.html`](astra-gtm/index.html)) |

### In-Tree Showcases & Workloads

1. **14-Module KiCad 10 Headless Engine (`ports/stone-kicad/`)** — Zones, `.kicad_dru` custom rules DSL, 3D STEP AP214 & VRML 2.0, `.kicad_sym`/`.kicad_mod` library loader, Gerbers, Drill, SVG, DRC, and ERC (`965 KB` stripped CLI, `378 KB` `.so`). Headless CLI/FFI engine, not KiCad's wxWidgets/OpenGL desktop GUI.
2. **Petra 3D Alpine Terrain** — Z-buffered Phong heightfield rasterizer ([`../assets/showcase/petra_terrain_3d.png`](../assets/showcase/petra_terrain_3d.png))
3. **Petra 2.5D Sandstone Labyrinth** — DDA textured raycaster ([`../assets/showcase/petra_raycast_25d.png`](../assets/showcase/petra_raycast_25d.png))
4. **Petra 2D Orbital Mechanics** — Multi-body RK4 simulation and rasterizer ([`../assets/showcase/petra_orbital_2d.png`](../assets/showcase/petra_orbital_2d.png))
5. **`opus/sanctum-playable`** — Browser WebAssembly demo ([`../opus/sanctum-playable/web/index.html`](../opus/sanctum-playable/web/index.html), screenshot [`../assets/showcase/sanctum_playable.png`](../assets/showcase/sanctum_playable.png))
6. **Networking & GPU Packages** — `suites/basilica-net/`, `pkg/pqc` (ML-KEM-768 + WOTS+/XMSS), and `pkg/gpu` + `pkg/shader` (WebGPU-style command encoder + Khronos SPIR-V emitter)

---

## Media Kit (`promo/media-kit/`)

| Document | Contents |
|---|---|
| [`media-kit/README.md`](media-kit/README.md) | Asset inventory, verified metrics table, MIT press usage terms, and verification commands |
| [`media-kit/PRESS_RELEASE.md`](media-kit/PRESS_RELEASE.md) | Release announcement, technical fact sheet, and reproduction steps |
| [`media-kit/COMMERCIAL_STORYBOARD.md`](media-kit/COMMERCIAL_STORYBOARD.md) | 45-second shot list (`0:00–0:45`), audio cues, and narration for `stone_commercial.mp4` |
| [`media-kit/FOUNDER_FAQ.md`](media-kit/FOUNDER_FAQ.md) | Direct answers to engineering, architecture, and audit questions |
| [`media-kit/SOCIAL_PLAYBOOK.md`](media-kit/SOCIAL_PLAYBOOK.md) | Launch-day copy and reproducible commands for Show HN, X, Reddit, LinkedIn, and YouTube |
| [`media-kit/BRAND_GUIDELINES.md`](media-kit/BRAND_GUIDELINES.md) | Color tokens (Obsidian Slate `#0B0E1D`, Masonry Slate `#131830`, Raw Limestone `#F6F1E6`, Carved Stone `#DFD7C5`, Chiseled Gold `#E2B64C`, Verified Emerald `#5FD394`), type pairing, and `assets/icon.svg` usage |

---

## Verified Stone 0.2.0 Release Summary

- **100% Pure Self-Hosted Compiler (`compiler-stone/`):** Six pure-Stone modules (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`) form Stone's only compiler, with `0` `.rs` files, `0` `Cargo.toml`, and `0` `Cargo.lock`. Bootstraps via `sh bootstrap/build-standalone.sh` (90s) from `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` functions) plus `runtime/stone_rt.c` (`654 KB` C11 OS/crypto runtime; zero C11 emitted for Stone code) to a 3-way bit-for-bit LLVM 23 IR fixed point (`seed.ll == stage2.ll == stage3.ll`, `0 B` diff, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`). Stripped compiler binary: **`2.86 MB`** (`15.7×` smaller than `blood 0.0.20`).
- **Verification Gates (Zero Rust on `PATH`):** `sh bootstrap/build-standalone.sh` (`90s`), `bash compiler-stone/bootstrap.sh` (`8/8` stages), `python3 bench/hillclimb.py` (**`100.00 / 100.00`**), incremental check cache **`1.5 ms`**, WebAssembly `wasm32` **`201–282 B`**, **`65/65` `canon/` (5) + `pkg/` (60) modules passing `stone test` (`0` failures)**, and pure-Stone regression suites in `tests/stone/`.
- **Language Capabilities:** Compile-time ownership and linear types without lifetime annotations; resumable 0-shot, single-shot, and true multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`); capability offices and stewards (`office`, `steward`, `entrust`, `@sanctuary`, virtual-root `MemFs`, nested `FixedClock`); first-class `extern "C" { fn ... }` FFI with `@sanctuary` purity; Demonstratio static contract prover + exhaustive BFS `verify` model checker; deterministic RC-1 + scope drops (`2.42 MB` peak RSS, `0` GC sweeps across 200k churn).
- **5 Live-Verified Zero-LLVM Direct Machine-Code Targets (`env -i`, zero `clang`/`gcc`/`ld`/`link.exe`/Xcode; `f64`, structs, dynamic `Vec<i64>`, OOB trap `EXIT=101`):**
  - **Linux `x86_64` ELF64:** `1,598 B` (`native_hello`) / `2,081 B` (full `f64`+struct+`Vec`), live `EXIT=0` / OOB `101`
  - **Linux `ARM64` (`aarch64`) ELF64:** `2,920 B`, live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes
  - **Windows 11 `x86_64` PE32+ `.exe`:** `2,560 B` / `3,072 B` with `VirtualAlloc`, verified live on Windows 11 Home Build 26300
  - **macOS `x86_64` Mach-O:** `4,244 B`, verified live on macOS 26.7.4 (`25G429`) + Apple `codesign --verify --verbose=4` `valid on disk`
  - **Apple Silicon `ARM64` Mach-O:** `16,628 B`, Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, `4/4` SHA-256 slots
- **14-Module KiCad 10 Clean Sweep (`ports/stone-kicad/`):** Zones, `.kicad_dru` custom rules DSL, 3D STEP AP214 (`17.84 ms`) & VRML 2.0 (`17.89 ms`), `.kicad_sym`/`.kicad_mod` library loader, Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full). **16/16 default Oracle Parity** + **12/12 exact rule-for-rule `--all-rules` parity**:
  - T3 DRC (`451/451` violations): **`81.97 ms`** vs C++20 `-O3` `160.59 ms` (`1.96×`), `blood-kicad-cli` `503.63 ms` (`6.14×`), `kicad-cli 10.0.9` `6,194 ms` (`75.56×`)
  - T4 ERC (`595/595` violations): **`11.10 ms`** vs C++20 `-O3` `20.01 ms` (`1.80×`), `blood-kicad-cli` `58.76 ms` (`5.29×`)
  - Footprint & sanitizers: **`46.68 MB` peak RSS**, `965 KB` stripped CLI, `378 KB` `.so`, ASan+LSan+UBSan clean.
  - *Scope note:* `stone-kicad` is a headless CLI and C-ABI FFI engine, not KiCad's wxWidgets/OpenGL desktop GUI.
- **Post-Quantum Crypto, Live PQ-TLS 1.3 & Zstandard (`0` OpenSSL, `0` `libzstd`):** x86-64 AES-NI `998.43 MiB/s`, ML-KEM-768, WOTS+/XMSS, SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), ASan+LSan+UBSan clean.
  - *Audit disclosure:* Independent third-party human cryptographic audit is pending (`SECURITY.md`).

---

## Tagline Bank

- **Primary tagline:** `Stone — Systems software built to last.`
- **Short mark:** `Carved in Stone.`
- **GitHub description:** `100% pure self-hosted systems language (zero Rust, pure LLVM 23 IR). Five zero-LLVM direct targets (x86-64 & ARM64), resumable algebraic effects, extern "C" FFI, Demonstratio proofs, BFS verify, 14-module KiCad 10 engine, Post-Quantum TLS 1.3, and 65 passing modules.`
- **Technical summary:** `0 .rs files, 3-way LLVM 23 IR fixed point (2.86 MB compiler), 5 zero-LLVM x86-64/ARM64 targets under env -i, KiCad 10 T3 DRC in 81.97 ms (1.96x vs C++20 -O3), 998.43 MiB/s AES-NI + live PQ-TLS 1.3 (0 OpenSSL), 65/65 passing modules.`

---

## Quick Verification Commands (Zero Rust)

```sh
git clone https://github.com/ModularDevLabs/stone && cd stone

# 1. Zero-Rust standalone LLVM 23 bootstrap (90s, 3-way fixed point)
sh bootstrap/build-standalone.sh
# Windows 11 PowerShell: .\bootstrap\build-standalone.ps1

# 2. Full 8-stage verification + 100.00/100.00 hill-climb scorecard
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py

# 3. Direct zero-LLVM emission across all 5 targets under env -i
env -i ./bootstrap/bin/stone emit-elf         compiler-stone/examples/native_hello.stone out_linux_x64
env -i ./bootstrap/bin/stone emit-arm64-elf   compiler-stone/examples/native_hello.stone out_linux_arm64
env -i ./bootstrap/bin/stone emit-pe          compiler-stone/examples/native_hello.stone out_win11.exe
env -i ./bootstrap/bin/stone emit-macho       compiler-stone/examples/native_hello.stone out_mac_x64
env -i ./bootstrap/bin/stone emit-arm64-macho compiler-stone/examples/native_hello.stone out_mac_arm64
```
