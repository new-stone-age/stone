# Stone 0.2.0 · Astra launch kit

Start with [the offline explorer](index.html). Toggle `No condition`, `d != 0`, and `d > 0` to inspect how pure-Stone 0.2.0 splits zero-divisor and signed-overflow guards in live x86-64 disassembly, then step through all five zero-LLVM binaries and the 14-module KiCad 10 clean sweep.

## Preview

Open `promo/astra-gtm/index.html` directly in any browser with no local server or network connection:

```sh
xdg-open promo/astra-gtm/index.html
```

On macOS run `open promo/astra-gtm/index.html`; on Windows double-click `index.html`. The single HTML file embeds all 7 WebP artworks, live pure-Stone 0.2.0 proof disassemblies, five complete zero-LLVM executable byte streams (x86-64 and ARM64), and the verified KiCad 10 benchmark tables. Keep the repository directory layout intact so source links to `compiler-stone/`, `ports/stone-kicad/`, `runtime/stone_rt.c`, `tests/stone/`, `docs/`, and the [Lithophone studio](../../opus/lithophone/web/index.html) resolve locally.

| File | Use |
|---|---|
| [Strategy and critique](GTM_CRITIQUE_AND_STRATEGY.md) | Positioning, verified Stone 0.2.0 evidence matrix, channel sequencing, objections, and 30/60/90-day plan |
| [Copy deck](LAUNCH_COPY_DECK.md) | Show HN brief, Lobsters note, eight X posts, Reddit posts, engineering essay, press brief, and FAQ |
| [Microsite](index.html) | Interactive `Demonstratio` proof explorer, 5-target hex inspector, KiCad 10 benchmark charts, and runtime overview |
| [Launch hero](assets/astra_hero_1600x900.png) | 1600 x 900 · Article and repository header |
| [Social preview](assets/astra_og_1200x630.png) | 1200 x 630 · Open Graph link preview card |
| [Engineering sheet](assets/astra_architecture_card_1600x900.png) | 1600 x 900 · Architectural summary card |

See image alt descriptions in [LAUNCH_COPY_DECK.md](LAUNCH_COPY_DECK.md#image-descriptions). When hosting `index.html` publicly, update `og:image` to an absolute HTTPS URL pointing at `assets/astra_og_1200x630.png`.

## Reproduce locally (100% zero Rust)

Stone 0.2.0 has `0` `.rs` files and zero Rust toolchain dependency. Run these commands from the repository root:

```sh
# 1. Pure LLVM 23 3-way fixed-point bootstrap (~90s, zero Rust on PATH)
sh bootstrap/build-standalone.sh

# 2. Full 8-stage bootstrap gate and 100.00 / 100.00 hillclimb scorecard
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py

# 3. Emit all 5 live zero-LLVM targets under an empty environment (env -i)
src=compiler-stone/examples/native_hello.stone
env -i ./bootstrap/bin/stone emit-elf         "$src" hello_x64
env -i ./bootstrap/bin/stone emit-arm64-elf   "$src" hello_arm64
env -i ./bootstrap/bin/stone emit-pe          "$src" hello_win11.exe
env -i ./bootstrap/bin/stone emit-macho       "$src" hello_macos_x64
env -i ./bootstrap/bin/stone emit-arm64-macho "$src" hello_macos_arm64
```

| Live zero-LLVM target (`env -i ./bootstrap/bin/stone`) | `native_hello.stone` | Full `f64`+struct+`Vec` | Live verification |
|---|---:|---:|---|
| Linux `x86_64` ELF64 (`emit-elf`) | 1,598 B | 2,081 B | Live `EXIT=0` / OOB `101` |
| Linux `ARM64` ELF64 (`emit-arm64-elf`) | 2,448 B | 2,920 B | Live via `qemu-aarch64-static` (`625` insns, `0` invalid opcodes) |
| Windows 11 `x86_64` PE32+ (`emit-pe`) | 2,560 B | 3,072 B (`VirtualAlloc`) | Live on Windows 11 Home Build 26300 |
| macOS `x86_64` Mach-O (`emit-macho`) | 4,244 B | — | Live on macOS 26.7.4 (`25G429`), Apple `codesign --verify --verbose=4` `valid on disk` |
| Apple Silicon `ARM64` Mach-O (`emit-arm64-macho`) | 16,628 B | — | Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk` (`4/4` SHA-256 slots) |

**Compiler & runtime boundaries.** Stone compiles Stone source directly to LLVM 23 IR (or direct machine code via `emit-*`) with zero C11 emitted for Stone code. `runtime/stone_rt.c` (`654 KB`) is Stone's C11 OS and crypto runtime library linked into full LLVM builds. `ports/stone-kicad/` is a 14-module headless CLI and C-FFI engine (`docs/KICAD_BENCHMARK_RESULTS.md`), not KiCad's wxWidgets/OpenGL desktop GUI.

**Cryptography.** Stone reports passing NIST FIPS 202/203 and SP 800-38D known-answer tests (KATs), live HTTPS PQ-TLS 1.3 interoperability with `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), and clean ASan+LSan+UBSan runs. An independent external third-party human cryptographic audit is pending ([SECURITY.md](../../SECURITY.md)). No FIPS certification is claimed.

## Automated validation

Run the static verification gate to validate HTML tag balance, inline JS (`node --check`), local file links, zero stale pre-selfhost claims, all 3 live proof captures, all 5 zero-LLVM binary hashes and region offsets, KiCad 10 benchmark figures, Lithophone manifest checks, X thread lengths, and PNG launch cards:

```sh
python3 promo/astra-gtm/tools/check.py
```

All artwork and documentation in this folder are licensed under the [MIT License](../../LICENSE). Credit ModularDevLabs / Stone.
