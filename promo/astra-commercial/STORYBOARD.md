# Carved in Stone

[Watch the 45-second Stone 0.2.0 film](stone_astra_commercial.mp4) · [Lossless poster](stone_astra_poster.png) · [English captions](source/narration.en.vtt)

The camera starts close enough to see the cut edges of the blue diamond. It pulls back to reveal the monolith, then follows Stone from its compiler to a circuit board and the world of SOLSTICE. The final shot reveals the monolith from the other side as the build command appears.

## Edit

Timecodes use 30 frames per second. The out point of each scene is the first frame of the next.

| Scene | In → out | Picture and sound | Review frame |
|---|---|---|---|
| 1 · Identity | `00:00:00:00 → 00:00:07:00` | A chisel strike lights the diamond. The release number, “Welcome to the New Stone Age.” and self-hosting results appear beside the stone. | [5.0 s](keyframes/s1.png) |
| 2 · Performance | `00:00:07:00 → 00:00:16:00` | A linear chart compares the one-billion-row medians. At `00:00:11:00` the bevel wipes to two native board views, the T3 DRC timings and the OpenGL cold open. | [13.2 s](keyframes/s2.png) |
| 3 · Safety and native code | `00:00:16:00 → 00:00:23:15` | The proof example, algebraic effects and model checker sit above five branches. A stereo tick follows each native target as it lights up. | [21.5 s](keyframes/s3.png) |
| 4 · SOLSTICE 3D | `00:00:23:15 → 00:00:31:15` | The valley at dusk leads into the sanctuary at 25.5 s, the mammoth at 27.5 s and the aurora at 29.2 s. The last two cuts follow the narrator’s description. | [30.0 s](keyframes/s4.png) |
| 5 · WebAssembly and libraries | `00:00:31:15 → 00:00:39:15` | Three running kernels share the screen. The package count, raw AES-NI rates, TLS group and Zstandard results follow. The disclosure appears before the narrator reads it and stays through the cut. | [36.5 s](keyframes/s5.png) |
| 6 · Signature | `00:00:39:15 → 00:00:45:00` | The closing chime brings the monolith back on the left. “STONE 0.2.0 — Welcome to the New Stone Age.” holds beside `sh bootstrap/build-standalone.sh` and `github.com/ModularDevLabs/stone · MIT License`. | [43.0 s](keyframes/s6.png) |

## What the numbers measure

**Self-hosting.** The compiler and 14-module freestanding runtime are 100% Stone. The compiler, runtime and bootstrap trees contain `0 .rs · 0 .c · 0 .h`. The [LLVM 23 bootstrap](../../README.md) reaches a double three-way, bit-for-bit fixed point. Seed, stage 2 and stage 3 agree for both compiler and runtime, with `0 B diff`. The stripped compiler is 5.7 MB, 7.9× smaller than Blood 0.0.20 at 45.0 MB.

**One Billion Row Challenge.** Stone ranked #1 overall in the [16-thread comparison](../../bench/1brc/README.md) on a Ryzen 7 2700X. The five-run median was 1.01 s for 13.80 GB, or 13.66 GB/s, with a 361 KiB binary. Strict-parity AVX2 C++20 took 1.17 s and Rust took 1.53 s. DuckDB took 12.79 s.

**KiCad 10.** The [100,000-track T3 benchmark](../../docs/KICAD_BENCHMARK_RESULTS.md) reports a cold CLI median of 81.97 ms with `--all-rules` and 451/451 matches. C++20 took 160.6 ms, Blood 503.6 ms and KiCad 6,194 ms. The default T3 run peaked at 46.68 MB RSS, rounded to **46.7 MB** in the film. The all-rules run peaked at 46.92 MB. The separate native OpenGL 3.3 GUI reached its first T3 frame in 325.5 ms including 451 DRC checks. Its stripped binary is 973 KB with zero C glue. The [T3 2D](../../assets/showcase/kicad_gui_t3_2d.png) and [T2 3D](../../assets/showcase/kicad_gui_t2_3d.png) viewports exclude the live redraw counters.

**Safety and code generation.** CFG views and deterministic RC-1 handle ownership without `<'a>` lifetime annotations. The 200k churn test recorded zero GC sweeps. In the Demonstratio example, static proofs remove division and bounds traps, cutting 34 B and leaving zero guards. Unproven paths retain checks. Resumable algebraic effects support zero, one or multiple resumptions. The built-in `stone verify` checker explores states by breadth-first search.

The [five direct native emitters](../../docs/ARCHITECTURE.md) run under `env -i` without LLVM. The sizes are for the individual reported target examples.

| Linux x64 | Linux ARM64 | Windows 11 PE | macOS x64 | Apple Silicon |
|---:|---:|---:|---:|---:|
| 1,598 B | 2,920 B | 2,560 B | 4,244 B | 16,628 B |

**SOLSTICE 3D.** The [pure-Stone glTF 2.0 pipeline](../../opus/stone-age-3d/README.md) uses `gltf.stone`, `png.stone` and `jpeg.stone` to load eight Blender 5.2.0 LTS `.glb` assets containing 72,606 triangles and 24 PBR maps. Four native 1600 × 900 captures show HDR, SSAO, reflected water and the aurora. The project contains `0 .c / 0 .h / 0 .rs`. The sources are [dusk](../../assets/showcase/solstice3d_dusk.png), [sanctuary](../../assets/showcase/solstice3d_sanctuary.png), [mammoth](../../assets/showcase/solstice3d_mammoth.png) and [night](../../assets/showcase/solstice3d_night.png).

**WebAssembly.** The [film adapter](source/wasm.cjs) checks byte lengths and import tables before running each binary for 240 frames. It samples First Light’s radiance, ray-marches Lithophone’s rotating sculpture and draws contour lines from the SOLSTICE terrain and solar functions.

| Module | Bytes | Display size | Imports |
|---|---:|---:|---:|
| [first_light.wasm](../../opus/astra-opus/web/first_light.wasm) | 28,711 | 28.7 KB | 0 |
| [lithophone_kernel.wasm](../../opus/lithophone/web/lithophone_kernel.wasm) | 26,008 | 26.0 KB | 0 |
| [solstice_sim.wasm](../../opus/stone-age-3d/web/solstice_sim.wasm) | 16,726 | 16.7 KB | 0 |

**Libraries.** All 65/65 modules in `canon/` and `pkg/` pass `stone test`. Inline AES-NI measured 3,246 MiB/s for raw decryption and 2,695 MiB/s for raw encryption. Hybrid TLS 1.3 uses X25519MLKEM768 with zero OpenSSL. Pure-Stone Zstandard passed 55/55 interop cases with zero `libzstd`.

**Cryptography and PQ-TLS have not been independently audited.**

## Picture and sound

The [shader](source/section.glsl) renders the tapered slab, recessed diamond, chipped edges and ground at 3840 × 2160. The renderer downsamples to HD before adding the type. The poster comes from the uncompressed RGB frame at 5.0 s. The six review PNGs come from decoding the finished MP4.

The artwork uses Obsidian `#080809`, panels `#0e0e10`, rules `#242428` and inks `#f4f4f6`, `#d6d6dc` and `#8f8f96`. International Klein Blue `#002FA7` marks solid fills, `#1344D8` lights edges and `#5B84FF` highlights text. The renderer grades the native captures into this palette in memory.

The [mono narration](source/narration.flac) uses twelve separately timed takes of `en-US-AndrewMultilingualNeural`. Each English WebVTT cue follows its recorded take. The [stereo score and foley](source/section.flac) use the original procedural instruments, with the chisel strikes, target tones and closing chime retimed to the edit. Both lossless stems run 45.000 s at 48 kHz. The mix lowers the score by 5 dB under speech.

## Rebuild and verify

The Linux build uses `uv` with Python 3.13, Node.js, OpenGL 3.3 over EGL, Adwaita Sans, Fira Code, FFmpeg and ffprobe. FFmpeg needs libx264 and an AAC encoder. The [renderer](render_astra_commercial.py) pins its Python packages and selects Mesa software rendering on standard GLVND Linux installations. A normal build reuses the recorded voice.

Run these commands from the repository root.

```sh
uv run --script promo/astra-commercial/render_astra_commercial.py
uv run --script promo/astra-commercial/render_astra_commercial.py --verify
```

Pass `--regen-voice` to re-record with the online Edge TTS service. FFmpeg’s Rubber Band filter handles any small timing adjustments. For a layout check, `--keyframes-only` overwrites the six review PNGs with uncompressed previews and regenerates the poster. Run a full build afterward to restore frames decoded from the master before using `--verify`.

The renderer checks title bounds and intersections before encoding. The verifier checks the caption timing, lossless stems, streams, duration, frame count, fast-start atom order and decoded loudness. It also runs a full audio and video null decode of both copies and compares the six review PNGs with fresh RGB decodes.

## Verified delivery

The [promo MP4](../stone_commercial.mp4) and [poster](../stone_commercial_poster.png) match the copies in this directory byte for byte. Both masters passed full decoding without errors. The six review frames and poster passed visual inspection at 1920 × 1080. The review frames match frames 150, 396, 645, 900, 1095 and 1290, counting from zero.

| Item | Measured result |
|---|---|
| MP4 | 40,725,965 bytes · 7,240,171 bit/s overall · `moov` before `mdat` |
| Timeline | 45.000 s · 1,350 progressive frames · 30/1 fps · square pixels |
| Picture | 1920 × 1080 · H.264 High Level 4.1 · BT.709 · `yuv420p` · 7,038,942 bit/s |
| Sound | AAC-LC · 48,000 Hz · stereo · 192,057 bit/s |
| Decoded mix | −14.0 LUFS integrated · 2.0 LU loudness range · −3.2 dBTP |
| Poster | 2,309,097 bytes · 1920 × 1080 · lossless 8-bit RGB PNG |
| Captions and stems | 12 WebVTT cues · 2,160,000 samples per channel in each FLAC |

| File | SHA-256 |
|---|---|
| MP4 | `e7a7be58f87b751cd3b82dc7ff374a5ce558477eee821c9e3bd5016931d2f215` |
| PNG poster | `17d7291a945eaa617f91b3c798ec3e305f885bb5c4d73505625b0c51d65a0ea6` |
