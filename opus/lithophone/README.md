# Lithophone — Mathematically Proven, Post-Quantum Sealed 3D Raymarched Sculpture & Acoustic Instrument

**Lithophone** (`opus/lithophone/`) is a self-contained visual, acoustic, formally verified, and Post-Quantum-sealed showcase written 100% in **Stone** with zero external graphics, audio, compression, or cryptographic libraries.

## What It Demonstrates in One Codebase

1. **Pure `@sanctuary` 3D SDF Raymarching (`wasm_kernel.stone` & `main.stone`)**
   - 5 continuously morphable mathematical sculptures: **Faceted Keystone**, **Resonance Torus**, **Schoen Gyroid Vault**, **Quantum Lattice**, and **Helical Obelisk**.
   - Tetrahedral surface normals, soft penumbra raymarched shadows, 4-tap ambient occlusion, procedural mineral veining, brushed-gold / emerald / sapphire metallic inlays, real single-bounce mirror reflections on an engraved obsidian plinth, luminous acoustic strike shockwaves, and ACES filmic tone mapping.
2. **Zero-Import Stone-to-WASM32 Interactive Studio (`web/index.html` + `web/lithophone_kernel.wasm`)**
   - `wasm_kernel.stone` compiles directly via `stone build --emit wasm` to a **26,008-byte** standalone `\0asm` binary (`0` host imports, `19` Demonstratio proofs, `6/6` WASM traps elided, `4/4` tests).
   - Open [`web/index.html`](web/index.html) directly via `file://` or HTTP to drag-orbit 360°, smoothly morph & twist all 5 sculptures, switch mineral materials, and **click anywhere on the 3D stone** to strike physical Euler-Bernoulli modal acoustics computed live inside Stone WASM.
3. **Physical-Modeling Audio DSP (48 kHz in Pure Stone)**
   - Synthesizes [`out/lithophone_resonance.wav`](out/lithophone_resonance.wav) (`288,000` samples in `623 ms`, `9.6×` real time) using 6-partial Euler-Bernoulli modal stone-bar synthesis, Karplus-Strong waveguide plucked crystal strings, a breathing resonant chamber fifth bed, and a 4-tap prime-delay Schroeder reverb—synchronized sample-accurately to the 12 visual shockwave pulses in [`out/lithophone_showcase.mp4`](out/lithophone_showcase.mp4).
4. **Compile-Time Verification (`Demonstratio` + Built-In `verify` BFS)**
   - **77 total Demonstratio static proofs** (`19` in `wasm_kernel.stone`, `58` in `main.stone`, `0` disproven).
   - **2 built-in BFS finite-state models exhaustively verified (`100` states, `0` violated, `0` inconclusive)**:
     - `lithophone_resonator_polyphony_and_headroom_safety` (90 states) — reaches all 8 active voices and exercises `strike_steal_voice`, proving voice count stays in `[0, 8]` and acoustic energy headroom stays `<= 100`.
     - `pq_time_capsule_seal_and_tamper_lifecycle` (10 states) — proves no capsule can enter `verified` without Merkle + Zstd + ML-KEM/AES + WOTS+ and no tampered capsule can ever verify.
5. **Typed Capability Isolation (`office` / `steward` / `entrust`)**
   - Pure `@sanctuary` raymarching & DSP are statically isolated from `Host`, `PqCrypto`, `NativeZstd`, and a custom `Telemetry` office (`StudioTelemetry` in production, swapped for `SilentTelemetry` in unit tests).
6. **Self-Verifying Post-Quantum Digital Time-Capsule (`out/lithophone_capsule.stcaps`)**
   - Seals a **4-leaf SHA3-256 Binary Merkle Tree** committing full pixel/audio/WASM artifact digests inside pure **RFC 8878 Zstandard** (`0 libzstd`), encapsulated with **NIST FIPS 203 ML-KEM-768** (with live Fujisaki-Okamoto implicit-rejection check), authenticated-encrypted with **Hardware AES-NI AES-256-GCM** (with live AAD + ciphertext tamper rejection), and signed with **WOTS+ over SHAKE-256** (`0 OpenSSL`; `ldd` links only `libc` + `libm`; independent third-party cryptographic audit pending — see [`SECURITY.md`](../../SECURITY.md)). Non-zero exit code is returned on any write or self-audit failure.

## Build, Verify & Run

```sh
# 1. Prove, test, and compile the standalone 26 KB Stone WASM32 engine
./target/release/stone check --prove opus/lithophone/wasm_kernel.stone
./target/release/stone test opus/lithophone/wasm_kernel.stone
./target/release/stone build --emit wasm opus/lithophone/wasm_kernel.stone -o opus/lithophone/web/lithophone_kernel.wasm

# 2. Prove, BFS-verify, test, and compile the native -O3 studio binary
./target/release/stone check --prove opus/lithophone/main.stone
./target/release/stone verify opus/lithophone/main.stone
./target/release/stone test opus/lithophone/main.stone
./target/release/stone build --release opus/lithophone/main.stone -o /tmp/lithophone

# 3. Execute the native binary (renders heroes, 5-sculpture gallery, 180 frames, 48 kHz WAV, and PQ capsule)
/tmp/lithophone

# 4. Open the interactive pure-Stone WASM32 browser studio (works directly via file://)
xdg-open opus/lithophone/web/index.html
```
