# Stone 0.2.0 · Astra launch kit

Start with [the offline explorer](index.html). Toggle `No condition`, `d != 0`, and `d > 0` to inspect how pure-Stone 0.2.0 splits zero-divisor and signed-overflow guards in live x86-64 disassembly, then step through all five zero-LLVM binaries and the KiCad 10 benchmark tables.

## Preview

Open `promo/astra-gtm/index.html` directly in any browser with no local server or network connection:

```sh
xdg-open promo/astra-gtm/index.html
```

On macOS run `open promo/astra-gtm/index.html`; on Windows double-click `index.html`. The single HTML file embeds all 7 WebP artworks, live pure-Stone 0.2.0 proof disassemblies, five complete zero-LLVM executable byte streams (x86-64 and ARM64), and the verified KiCad 10 benchmark tables. Keep the repository directory layout intact so source links to `compiler-stone/`, `runtime/`, `bench/1brc/`, `ports/stone-kicad/`, `tests/stone/`, `docs/`, and the [Lithophone studio](../../opus/lithophone/web/index.html) resolve locally.

| File | Use |
|---|---|
| [Strategy and critique](GTM_CRITIQUE_AND_STRATEGY.md) | Positioning, verified Stone 0.2.0 evidence matrix, channel sequencing, objections, and 30/60/90-day plan |
| [Copy deck](LAUNCH_COPY_DECK.md) | Show HN brief, Lobsters note, eight X posts, Reddit posts, engineering essay, press brief, and FAQ |
| [Microsite](index.html) | Interactive `Demonstratio` proof explorer, 5-target hex inspector, KiCad 10 benchmark charts, and runtime overview |
| [Launch hero](assets/astra_hero_1600x900.png) | 1600 x 900 · Article and repository header |
| [Social preview](assets/astra_og_1200x630.png) | 1200 x 630 · Open Graph link preview card |
| [Engineering sheet](assets/astra_architecture_card_1600x900.png) | 1600 x 900 · Architectural summary card |

See image alt descriptions in [LAUNCH_COPY_DECK.md](LAUNCH_COPY_DECK.md#image-descriptions). When hosting `index.html` publicly, update `og:image` to an absolute HTTPS URL pointing at `assets/astra_og_1200x630.png`.

## Reproduce locally (0 Rust, 0 C/H runtime)

Stone 0.2.0 has `0` `.rs`, `0` `.c`, and `0` `.h` files in its compiler (`compiler-stone/`, 6 modules), freestanding runtime (`runtime/`, 14 modules), and bootstrap (`bootstrap/`). The stripped compiler weighs `5.7 MB` (`7.9×` smaller than `blood 0.0.20` at `45.0 MB`). Run these commands from the repository root:

```sh
# 1. Double 3-way pure LLVM 23 IR fixed-point bootstrap (compiler + runtime, 0 B diff)
sh bootstrap/build-standalone.sh

# 2. Full 8-stage bootstrap gate and 100.00 / 100.00 hillclimb scorecard (201 B wasm32, 1.9 ms check)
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

**Live-verified pure-Stone highlights:**
- **Double 3-way LLVM 23 IR fixed point & 3-OS runtime seeds:** Compiler `bootstrap/stonec_seed.ll.gz` (`2.1 MB` gz, `20,332,893 B` raw, `861` fns, SHA-256 `cb40d7b410c2c0ca03d295be033fdb814c440bdfc62c6c0743d1430abd0050b1`) and Linux runtime `bootstrap/stone_rt_seed.ll.gz` (`603 KB` gz, `4,255,298 B` raw, `928` fns, SHA-256 `3b5393ef00e529d73880e6c80d566d21b6ac33b4a3c14fc42787a3f9ebff026e`), plus cross-OS seeds `stone_rt_seed_macos_arm64.ll.gz` (`598 KB`), `stone_rt_seed_macos_x64.ll.gz` (`603 KB`), and `stone_rt_seed_windows.ll.gz` (`608 KB`) verified to Mach-O / COFF `.obj` with zero POSIX leaks on Windows.
- **1BRC #1 overall (`bench/1brc/stone_1brc.stone`):** `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in `1.01 s` median (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` RSS, `361 KiB` stripped, 5/5 SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`), beating original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`).
- **Verification gates:** `9/9` `tests/stone/*.stone` suites (`47/47` tests + `3/3` BFS `verify` models), `66/66` `canon/`+`pkg/` modules (including `pkg/engine3d`), `100.00 / 100.00` `bench/hillclimb.py` (`201 B` `wasm32`, `1.9 ms` cached check), and 5 zero-LLVM `env -i` targets.

**Compiler, runtime & KiCad boundaries.** Stone has `0` `.c` and `0` `.h` files in its compiler, runtime, and bootstrap. Its 14-module freestanding runtime (`runtime/*.stone`) compiles directly to LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning (Linux libc/libm/libpthread, macOS libSystem, Windows 11 UCRT/Kernel32/Advapi32/Winsock2 — the same architecture as Rust, Zig, Go, and Blood). `ports/stone-kicad/` ships both the 14-module headless CLI/C-FFI engine (`81.97 ms` T3 DRC `451/451`, `11.10 ms` T4 ERC `595/595`, `46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`) and a pure-Stone Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets) that opens the 100k-track T3 PCB + runs 451 DRC rules + renders the first 1280×720 frame in `325.5 ms` (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).

**Cryptography.** Stone's 100% pure-Stone crypto and transport stack (`runtime/crypto.stone`, `runtime/zstd.stone`, `pkg/pqc/`, zero OpenSSL, zero `libzstd`) runs LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`cpuid` dispatch + portable fallback) at `2,695.44 MiB/s` raw AES-256-GCM encrypt (`2.7×` faster than the retired C runtime) and `3,246.39 MiB/s` decrypt. It reports passing NIST FIPS 202/203 and SP 800-38D known-answer tests (KATs), live HTTPS PQ-TLS 1.3 interoperability with `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301), `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`), and clean ASan+LSan+UBSan runs. No independent external third-party human cryptographic audit has been performed ([SECURITY.md](../../SECURITY.md)). No FIPS certification is claimed.

## Automated validation

Run the static verification gate to validate HTML tag balance, inline JS (`node --check`), local file links, zero stale pre-selfhost claims, all 3 live proof captures, all 5 zero-LLVM binary hashes and region offsets, KiCad 10 benchmark figures, Lithophone manifest checks, X thread lengths, and PNG launch cards:

```sh
python3 promo/astra-gtm/tools/check.py
```

All artwork and documentation in this folder are licensed under the [MIT License](../../LICENSE). Credit ModularDevLabs / Stone.
