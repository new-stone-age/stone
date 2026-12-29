# Changelog

All notable changes to Stone are documented in this file.

## [0.2.0] — 2026-12-29

### Highlights
- **100% Pure Self-Hosted Compiler & Freestanding Runtime (`0` `.rs`, `0` `.c`, `0` `.h`):**
  - 6 pure-Stone compiler modules (`compiler-stone/{main,arm64,driver,fmt,lint,lsp}.stone`, `5.7 MB` stripped binary).
  - 14 pure-Stone freestanding runtime modules (`runtime/*.stone`) with compile-time 3-OS branch pruning (`Ptr.target_os()`, `Ptr.target_arch()`).
  - Double 3-way bit-for-bit LLVM 23 IR fixed point (`seed.ll == stage2.ll == stage3.ll` and `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`, `0 B` diff) with verified Linux, macOS (ARM64/x86-64), and Windows 11 seeds.
- **5 Live-Verified Zero-LLVM Native Backends (`env -i`):**
  - Direct machine-code emission (`emit-elf`, `emit-arm64-elf`, `emit-pe`, `emit-macho`, `emit-arm64-macho`) across Linux x86-64 (`1,598 B` / `2,081 B`), Linux ARM64 (`2,448 B` / `2,920 B`), Windows 11 x86-64 (`2,560 B` / `3,072 B`), macOS x86-64 (`4,244 B`), and Apple Silicon ARM64 (`16,628 B`, ad-hoc `codesign --verify` valid).
- **Language & Verification:**
  - Compile-time CFG ownership, zero-copy `view`, explicit `move`, and deterministic RC-1 + scope-drop memory management (`--no-cycle-gc` CLI support).
  - Resumable 0-shot, single-shot, and multi-shot algebraic effect handlers (`effect` / `perform` / `handle ... with`) and capability offices/stewards (`office`, `steward`, `entrust`, `@sanctuary`).
  - `Demonstratio` static contract prover with check elision across LLVM 23, direct x86-64, and direct ARM64.
  - Exhaustive BFS `stone verify` model checker and `Tape` seeded property tests with delta-minimization shrinking (`canon/verify.stone`).
- **Standard Canon & First-Party Ecosystem (`66/66` modules passing `stone test`):**
  - 5 `canon/` modules + 61 `pkg/` packages, including `pkg/engine3d` (reusable pure-Stone glTF 2.0 `.glb` PBR loader, frustum culling, ray-AABB picking, sphere collision), `pkg/tls` (PQ-TLS 1.3 with `CryptoRng`/`TlsSocket` capability offices and `TlsAbort` effect), `pkg/pqc` (ML-KEM-768, WOTS+/XMSS), `pkg/sql`, `pkg/arrow`, `pkg/kv`, and `pkg/compress` (RFC 8878 Zstd, 55/55 CLI interop).
  - Cryptography note: pure-Stone cryptography and PQ-TLS 1.3 pass NIST KATs, live HTTPS interop, and ASan+LSan+UBSan, and have not been independently audited ([`SECURITY.md`](SECURITY.md)).
- **Flagship Workloads & Showcases:**
  - **One Billion Row Challenge (`bench/1brc/stone_1brc.stone`):** `1.01 s` median (`13.66 GB/s`, `#1` overall, `361 KiB` stripped binary, 5/5 exact SHA-256).
  - **KiCad 10 Port (`ports/stone-kicad/`):** 14-module pure-Stone headless CLI/FFI (`81.97 ms` T3 100k-track DRC, `11.10 ms` T4 ERC, `46.68 MB` RSS) + Native OpenGL 3.3 Desktop GUI (`973 KB`, `325.5 ms` open-to-first-frame).
  - **SOLSTICE 3D (`opus/stone-age-3d/`):** Native OpenGL 3.3 PBR showcase loading 8 Blender 5.2.0 `.glb` models + offline playable WebGL2 / `16,726 B` zero-import `wasm32` edition.
  - **Pure-Stone WASM & Tooling:** `First Light` (`28,711 B`), `Lithophone` (`26,008 B`), `stone fmt`, `stone lint --json`, `stone lsp`, and `tools/stone-mcp.py`.
