# Security Policy

## Supported Versions

| Version | Supported | Notes |
|---|---|---|
| `0.2.x` | Yes | Active self-hosted branch (`ModularDevLabs/stone`, 0 Rust files) |
| `< 0.2.0` | No | Superseded by `0.2.0` pure self-hosted compiler and security updates |

## Reporting a Vulnerability

Report security vulnerabilities, compiler soundness bugs (false static proofs, ownership or linearity bypasses, `@sanctuary` or `extern "C"` purity leaks), or cryptographic/TLS flaws responsibly:

- Open a private GitHub Security Advisory at `https://github.com/ModularDevLabs/stone/security/advisories/new` (preferred).
- Open an issue tagged `security` only when no sensitive exploit details need embargo.

Include:
1. Affected component (`compiler-stone/main.stone`, `compiler-stone/arm64.stone`, `compiler-stone/driver.stone`, `runtime/stone_rt.c`, `ports/stone-kicad/`, `canon/`, or `pkg/`).
2. Minimal `.stone` reproducer and exact CLI command (`stone check --prove`, `stone run`, `stone test`, `stone verify`, `stone build --emit ...`, or `stone emit-elf`/`emit-arm64-elf`/`emit-pe`/`emit-macho`/`emit-arm64-macho`).
3. Observed vs. expected behavior across affected backends (Direct LLVM 23 native, `wasm32`, zero-LLVM x86-64 ELF64/PE32+/Mach-O, or zero-LLVM ARM64 ELF64/Mach-O).

---

## Toolchain Provenance & Verification Status

Stone `0.2.0` is 100% self-hosted in Stone (`0` `.rs` files, `0` `Cargo.toml`, `0` `Cargo.lock`). The compiler (`compiler-stone/`) bootstraps from an auditable pure LLVM 23 IR seed (`bootstrap/stonec_seed.ll.gz`, `1.7 MB` gzipped, `16,395,634 B` uncompressed, `814` functions) linked with the standalone C11 OS/crypto runtime library (`runtime/stone_rt.c`, `654 KB`; zero C11 is emitted for Stone source code). Both `sh bootstrap/build-standalone.sh` and `bash compiler-stone/bootstrap.sh` verify a 3-way bit-for-bit LLVM 23 IR fixed point (`seed.ll == stage2.ll == stage3.ll`, `0 B` diff, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`) with zero Rust on `PATH`.

---

## Cryptographic Audit Status & Boundaries

Stone ships a self-contained runtime cryptography, PQ-TLS 1.3, and Zstandard stack in `runtime/stone_rt.c` alongside pure-Stone implementations in `pkg/pqc/` and `pkg/crypto/`. Binaries link only `libc` and `libm`, with zero OpenSSL and zero `libzstd` dependencies.

### What Is Verified Today

- **Known Answer Tests (KATs):** NIST FIPS 202 (SHA3-256, SHAKE-256), NIST FIPS 203 (ML-KEM-768 keygen, encaps, decaps, and Fujisaki-Okamoto implicit rejection), NIST SP 800-38D (AES-256-GCM vectors plus ciphertext, tag, and AAD tamper rejection), FIPS 180-4 (SHA-256/SHA-512), RFC 4231 (HMAC-SHA256), and WOTS+/XMSS tamper rejection, verified via `stone test tests/stone/crypto_tls_zstd.stone` and `pkg/pqc`/`pkg/crypto`.
- **Hardware AES-NI Acceleration:** Inline x86-64 `AES-NI + PCLMULQDQ` (`998.43 MiB/s`) with a portable constant-time software path on architectures without AES-NI/PCLMULQDQ.
- **Live PQ-TLS 1.3 & Zstd Interoperability:** RFC 8446 hybrid Post-Quantum `X25519MLKEM768` (`0x11EC`) + `TLS_AES_256_GCM_SHA384` with X.509v3 chain verification against the OS Root CA trust store and fail-closed hostname/untrusted-CA rejection, tested live over HTTPS against `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301). Bidirectional RFC 8878 Zstandard interoperability passes `55/55` vectors against the `zstd` CLI across compression levels `-1` through `-19`.
- **Memory & UB Sanitizers:** AddressSanitizer, LeakSanitizer, and UndefinedBehaviorSanitizer (`ASan + LSan + UBSan`) pass with `0` errors and `0` leaks across `runtime/stone_rt.c`, the compiler driver, and all 14 modules of `ports/stone-kicad/`.

### What Is Not Yet Completed

- **Independent Third-Party Human Cryptographic Audit (Pending):** Stone's cryptography and PQ-TLS 1.3 implementations have not undergone an independent third-party human cryptographic audit. Apply appropriate caution before deploying unaudited cryptographic code in high-stakes production systems.
- **Physical Side-Channel Audit:** Hardware AES-NI + PCLMULQDQ applies on x86-64 CPUs exposing those instructions; other targets execute the portable software path. Side-channel resistance has not been externally audited on physical hardware.

---

## Entropy, Randomness, Sandboxing & HashDoS Defenses

- **Live Cryptographic Entropy (`PqCrypto` / `Host`):** Key generation, encapsulation, nonces, and `Crypto.random_hex` in `runtime/stone_rt.c` read directly from the OS CSPRNG (`getrandom` / `/dev/urandom` on Linux, `arc4random_buf` on macOS, `BCryptGenRandom` on Windows). If OS entropy cannot be obtained, live `PqCrypto` fails closed with `CryptoError` and never falls back to a PRNG.
- **Deterministic Testing (`MockCrypto`):** Deterministic pseudo-random crypto outputs are active only when a test explicitly binds `entrust { MockCrypto(seed) }`.
- **Virtual-Root `MemFs` Traversal Clamping:** Inside `entrust { MemFs } { ... }`, `stone_memfs_resolve` in `runtime/stone_rt.c` confines every `Fs` path to a thread-local sandbox root (up to 32 nested scopes). It strips drive prefixes on Windows, collapses `.` segments, and clamps `..` segments at the virtual root so traversal cannot escape outside the sandbox directory.
- **HashDoS-Resistant Maps (`Map` / `Set`):** Default hash maps use 128-bit keyed SipHash-1-3 seeded from the OS CSPRNG at process initialization.

---

## Static Verification & Memory Safety Boundaries

- **Demonstratio Static Prover (`compiler-stone/main.stone`, `compiler-stone/arm64.stone`):** Statically verifies division-by-zero, signed overflow, and contract obligations with check elision across LLVM 23, direct x86-64, and direct ARM64 backends. Unproven obligations retain deterministic runtime traps (`EXIT=101` / `@llvm.trap()`). Dynamic `Vec<i64>` out-of-bounds indexing traps with `EXIT=101` across all 5 zero-LLVM native targets.
- **Ownership, Linearity, Purity & FFI (`compiler-stone/main.stone`):** CFG dataflow analysis enforces move, view, partial-move, NLL, and linear-type rules across all exit paths. `@sanctuary` purity is checked transitively across the call graph: capability offices (`Fs`, `Net`, `Clock`, etc.) and unmarked `extern "C"` declarations are rejected inside `@sanctuary` functions and `sanctuary { ... }` blocks, while locally discharged pure algebraic effect handlers (`handle ... with`) are permitted.
- **Deterministic Memory Reclamation (`runtime/stone_rt.c`):** Native binaries reclaim allocations deterministically via RC-1 reference counting and scope drops, backed by a 64 MiB mark-and-sweep cycle fallback (`2.42 MB` peak RSS and measured `0` GC sweeps across 200k churn; acyclic workloads may pass `--no-cycle-gc`).
- **Bounded BFS Model Checker (`stone verify`):** Exhaustively explores reachable states up to `max_states`. If exploration stops at the state cap with unexplored successors remaining, `stone verify` fails closed as `INCONCLUSIVE` (`complete: false`, `passed: false`) with a non-zero exit code.
