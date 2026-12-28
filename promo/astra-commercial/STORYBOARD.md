# Stone 0.2 — Launch Commercial Storyboard

[Watch the 45-second film](stone_astra_commercial.mp4) · [Full HD poster](stone_astra_poster.png) · [Render script](render_astra_commercial.py) · [English WebVTT captions](source/narration.en.vtt)

A 45-second 1080p launch film for Stone 0.2.0, rendered directly from verified Stone artifacts and real native Petra renders with neural narration, an architectural synth/cello score, and dry stone-chisel foley mastered to `-14.0 LUFS`.

## 6-Scene Edit (`0:00.0–0:45.0`, 30 fps)

| Scene | In → out | Picture and action | Keyframe |
|---|---|---|---|
| 1 · Pure self-hosted identity | `00:00:00:00` → `00:00:07:15` | Slow push-in on the chamfered limestone keystone over Obsidian Slate (`#0B0E1D`). Right-hand cards reveal `100% pure Stone` (`0` Rust files, `0` `Cargo.toml`, `0` Rust on `PATH`), `LLVM 23 fixed point` (`seed == s2 == s3`, `2.86 MB` binary), and `Direct native & IR pipeline` (`0` C11 emitted for Stone code, 5 native emitters). | [s1.png](keyframes/s1.png) |
| 2 · Static proof & algebraic effects | `00:00:07:15` → `00:00:15:00` | Dark architectural drafting grid. Left panel shows `extern "C"`, `effect Choice`, `requires { den > 0 }` division, and multi-shot `handle ... with { resume(...) }`. Right panel locks four Verified Emerald badges: Demonstratio branchless `cqo`/`idiv`, resumable 0/1/multi-shot algebraic effects, RC-1 deterministic drops (`0` GC sweeps, `0` lifetimes), and bounded BFS `verify` model checking. | [s2.png](keyframes/s2.png) |
| 3 · Five live-verified zero-LLVM targets | `00:00:15:00` → `00:00:22:15` | Top strip displays `env -i ./bootstrap/bin/stone emit-elf \| emit-arm64-elf \| emit-pe \| emit-macho \| emit-arm64-macho` (`0` clang/gcc/ld/link.exe/Xcode). Five target columns light up left-to-right for the same `f64` + struct + `Vec<i64>` workload: Linux x86-64 (`2,081 B`), Linux ARM64 (`2,920 B`, `qemu-aarch64` live), Windows 11 (`3,072 B`, Build 26300 live), macOS x86-64 (`4,244 B`, 26.7.4 `codesign` valid), and Apple Silicon ARM64 (`16,628 B`, `codesign` valid, 4/4 SHA-256). | [s3.png](keyframes/s3.png) |
| 4 · 14-module KiCad 10 clean sweep & PQ security | `00:00:22:15` → `00:00:30:15` | Animated horizontal bars compare `stone-kicad` against C++20 `-O3`, `blood-kicad-cli 10.99`, and `kicad-cli 10.0.9`: 100k-seg T3 DRC (`82.0 ms` `--all-rules` 451/451, `76.9 ms` default vs `160.6 ms` / `503.6 ms` / `6,194 ms`), 20-sheet T4 ERC (`11.1 ms` 595/595 vs `20.0 ms` / `58.8 ms`), and Peak RAM (`46.7 MB` vs `142` / `286` / `785 MB`, explicitly scoped as a headless CLI/FFI engine). Lower security strip shows `998 MiB/s` AES-NI, live `X25519MLKEM768` PQ-TLS 1.3, `55/55` Zstd CLI interop, and clean ASan+LSan+UBSan (external crypto audit pending). | [s4.png](keyframes/s4.png) |
| 5 · 65/65 packages & Petra showcase | `00:00:30:15` → `00:00:37:15` | Three real native Stone renders slide into framed panels with subtle pan: Petra 3D Terrain, Petra 2.5D Raycaster, and Petra 2D Orbital RK4. Lower metrics lock `65/65` `canon/` & `pkg/` modules passing, `100.00 / 100.00` scorecard, `basilica-net` (`42,990 req/s`), and `201–282 B` standalone Wasm32 binaries. | [s5.png](keyframes/s5.png) |
| 6 · Architectural keystone signature | `00:00:37:15` → `00:00:45:00` | Dissolves to the centered keystone silhouette, `STONE 0.2`, `Systems software, built to last.`, `$ sh bootstrap/build-standalone.sh`, and `github.com/ModularDevLabs/stone · MIT License`, holding cleanly through the closing harmonic decay. | [s6.png](keyframes/s6.png) |

## Recorded Narration (`source/narration.en.vtt`)

Synthesized with `en-US-AndrewMultilingualNeural` into [source/narration.flac](source/narration.flac) and mixed with `-5 dB` sidechain ducking against the architectural score.

| In → out (s) | Spoken line |
|---|---|
| `00.76 → 07.08` | Stone 0.2. A memory-safe systems language whose compiler is written entirely in Stone, with zero Rust dependency. |
| `07.86 → 14.59` | Stone checks ownership without lifetime annotations, proves bounds and division at compile time, and ships resumable algebraic effect handlers. |
| `15.25 → 22.14` | From one source file, Stone emits standalone native binaries for Linux, Windows 11, and macOS across x86-64 and ARM64, with no external linker. |
| `22.86 → 30.14` | On a 100k-track KiCad 10 board, Stone finishes full design rule checks in 82 ms, beating C++20, Blood, and KiCad itself. |
| `30.86 → 37.14` | 65 first-party packages pass every test, alongside Petra, a unified 2D and 3D engine running with zero garbage collection sweeps. |
| `38.00 → 43.64` | Stone 0.2. Zero Rust, pure LLVM 23, MIT licensed. Clone it on GitHub under ModularDevLabs. |

## Reproduction

Run from the repository root (reuses `source/narration.flac` unless `--regen-voice` is passed):

```sh
uv run --script promo/astra-commercial/render_astra_commercial.py
```

The script renders all 1,350 HD frames across CPU workers (`spawn` context), synthesizes and masters the stereo score/foley/narration mix with EBU R128 loudness normalization, encodes `promo/stone_commercial.mp4` and `promo/astra-commercial/stone_astra_commercial.mp4`, writes both lossless posters, extracts `keyframes/s1.png`–`s6.png`, and verifies every stream via `ffprobe` and a full null decode.

## Verified Delivery Master

| Field | Verified value |
|---|---|
| Container | MP4 (`+faststart`), `12,333,725` bytes, `45.000000 s` |
| Video | H.264 High, level 4.1, `1920 × 1080`, progressive, `30/1 fps` (`1,350` frames), `yuv420p`, BT.709, `1,991,915 bps` |
| Audio | AAC-LC, stereo, `48,000 Hz`, `192,057 bps` |
| Loudness (EBU R128) | `-14.0 LUFS` integrated, `2.0 LU` loudness range, `-2.3 dBTP` true peak |
| Render time | `49.57 s` total (`38.78 s` video render + encode, `6.99 s` audio mastering) |
| Master SHA-256 | `f914b4f2671423471ed992d568b8938796330a6df84eaf279a86638599f0a98e` |
