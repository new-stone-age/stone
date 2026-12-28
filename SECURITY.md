# Security Policy

## Supported Versions

| Version | Supported | Notes |
|---|---|---|
| `0.2.x` | Yes | Active self-hosted branch (`ModularDevLabs/stone`, `0` `.rs` / `0` `.c` / `0` `.h` files in compiler, runtime, or bootstrap) |
| `< 0.2.0` | No | Superseded by `0.2.0` pure self-hosted compiler and security updates |

## Reporting a Vulnerability

Report security vulnerabilities, compiler soundness bugs (false static proofs, ownership or linearity bypasses, `@sanctuary` or `extern "C"` purity leaks), or cryptographic/TLS flaws responsibly:

- Open a private GitHub Security Advisory at `https://github.com/ModularDevLabs/stone/security/advisories/new` (preferred).
- Open an issue tagged `security` only when no sensitive exploit details need embargo.

Include:
1. Affected component (`compiler-stone/main.stone`, `compiler-stone/arm64.stone`, `compiler-stone/driver.stone`, `runtime/*.stone`, `ports/stone-kicad/`, `canon/`, or `pkg/`).
2. Minimal `.stone` reproducer and exact CLI command (`stone check --prove`, `stone run`, `stone test`, `stone verify`, `stone build --emit ...`, or `stone emit-elf`/`emit-arm64-elf`/`emit-pe`/`emit-macho`/`emit-arm64-macho`).
3. Observed vs. expected behavior across affected backends (Direct LLVM 23 native, `wasm32`, zero-LLVM x86-64 ELF64/PE32+/Mach-O, or zero-LLVM ARM64 ELF64/Mach-O).

---

## Toolchain Provenance & Verification Status

Stone `0.2.0` is 100% self-hosted in Stone (`0` `.rs`, `0` `.c`, `0` `.h`, `0` `Cargo.toml`, `0` `Cargo.lock` in compiler, runtime, or bootstrap). Both the 6-module compiler (`compiler-stone/`) and the 14-module freestanding runtime (`runtime/*.stone`) bootstrap from auditable pure LLVM 23 IR seeds:

- **Compiler seed (`bootstrap/stonec_seed.ll.gz`)**: `1.9 MB` gzipped (`18,380,117 B` raw, `835` functions), SHA-256 `78b72cb371e0a45b1cd70fc447495c02f3c75ab118b2ee57fe6552cba47a3da9`
- **Linux runtime seed (`bootstrap/stone_rt_seed.ll.gz`)**: `550 KB` gzipped (`3,885,739 B` raw, `872` functions), SHA-256 `2606e67ab4828c8dcbf1ec5624ea90d9055116fbdf33e7e9d6a71743d857dd8e`
- **Cross-OS runtime seeds** (cross-compiled & OS-import verified via `llvm-as`/`llvm-link`/`opt`/`llc` to native Mach-O / COFF `.obj`):
  - `bootstrap/stone_rt_seed_macos_arm64.ll.gz` (`544 KB` gz, `aarch64-apple-darwin`, `61` clean `libSystem` imports)
  - `bootstrap/stone_rt_seed_macos_x64.ll.gz` (`549 KB` gz, `x86_64-apple-darwin`, `61` clean `libSystem` + `$INODE64` imports)
  - `bootstrap/stone_rt_seed_windows.ll.gz` (`552 KB` gz, `x86_64-pc-windows-msvc`, `66` clean UCRT/Kernel32/Advapi32/Winsock2 imports, `0` POSIX leaks)

Both `sh bootstrap/build-standalone.sh` and `bash compiler-stone/bootstrap.sh` verify a **DOUBLE 3-way bit-for-bit LLVM 23 IR fixed point** (`seed.ll == stage2.ll == stage3.ll` AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`, `0 B` diff) with zero Rust and zero C files. Stripped `bootstrap/bin/stone` is `4.9 MB` (`9.2×` smaller than `blood 0.0.20` at `45.0 MB`).

---

## Cryptographic Audit Status & Boundaries

Stone ships a 100% pure-Stone self-contained runtime cryptography, PQ-TLS 1.3, and Zstandard stack in `runtime/*.stone` (`runtime/crypto.stone`, `runtime/net_media.stone`, `runtime/zstd.stone`) alongside pure-Stone implementations in `pkg/pqc/` and `pkg/crypto/`. Binaries call OS system libraries directly via `extern "C"` (`libc`/`libm`/`libpthread` on Linux, `libSystem` on macOS, UCRT/Kernel32/Advapi32/Winsock2 on Windows 11) with zero OpenSSL and zero `libzstd` dependencies.

### What Is Verified Today

- **Known Answer Tests (KATs):** NIST FIPS 202 (SHA3-256, SHAKE-256), NIST FIPS 203 (ML-KEM-768 keygen, encaps, decaps, and Fujisaki-Okamoto implicit rejection), NIST SP 800-38D (AES-256-GCM vectors plus ciphertext, tag, and AAD tamper rejection), FIPS 180-4 (SHA-256/SHA-512), RFC 4231 (HMAC-SHA256), and WOTS+/XMSS tamper rejection, verified via `stone test tests/stone/crypto_tls_zstd.stone` and `pkg/pqc`/`pkg/crypto`.
- **Hardware AES-NI + PCLMULQDQ Acceleration:** Inline LLVM 23 x86-64 `AES-NI` + 4-way Karatsuba `PCLMULQDQ` intrinsics in `runtime/crypto.stone` with `Ptr.cpu_has_aesni()` runtime `cpuid` dispatch (**`2,695.44 MiB/s`** raw AES-256-GCM encrypt, **`3,246.39 MiB/s`** raw decrypt across 256 MiB; `307.58 MiB/s` high-level hex-string API) and a portable software fallback on architectures without AES-NI/PCLMULQDQ.
- **Live PQ-TLS 1.3 & Zstd Interoperability:** RFC 8446 hybrid Post-Quantum `X25519MLKEM768` (`0x11EC`) + `TLS_AES_256_GCM_SHA384` with X.509v3 chain verification against the OS Root CA trust store and fail-closed hostname/untrusted-CA rejection, tested live over HTTPS against `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301). Bidirectional RFC 8878 Zstandard interoperability passes `55/55` vectors against the `zstd` CLI across compression levels `-1` through `-19`.
- **Verification & Sanitizers:** AddressSanitizer, LeakSanitizer, and UndefinedBehaviorSanitizer (`ASan + LSan + UBSan`) are supported via `--asan`/`--ubsan`/`--tsan` in `compiler-stone/driver.stone` and pass with `0` errors and `0` leaks across the compiler driver and all 14 modules of `ports/stone-kicad/`; `runtime/*.stone` passes all `8/8` `tests/stone/*.stone` suites (`38/38` tests + `3/3` BFS `verify` models) and `65/65` `canon/`+`pkg/` modules.

### What Is Not Yet Completed

- **Independent Third-Party Human Cryptographic Audit (Pending):** Stone's cryptography and PQ-TLS 1.3 implementations have not undergone an independent third-party human cryptographic audit. Apply appropriate caution before deploying unaudited cryptographic code in high-stakes production systems.
- **Physical Side-Channel Audit:** Hardware AES-NI + PCLMULQDQ applies on x86-64 CPUs exposing those instructions; other targets execute the portable software path. Side-channel resistance has not been externally audited on physical hardware.

---

## Entropy, Randomness, Sandboxing & HashDoS Defenses

- **Live Cryptographic Entropy (`PqCrypto` / `Host`):** Key generation, encapsulation, nonces, and `Crypto.random_hex` in `runtime/crypto.stone` and `runtime/ffi.stone` read directly from the OS CSPRNG (`/dev/urandom` on Linux, `arc4random_buf` on macOS, `Advapi32` `RtlGenRandom` / `SystemFunction036` on Windows 11). If OS entropy cannot be obtained, live `PqCrypto` fails closed with `CryptoError` and never falls back to a PRNG.
- **Deterministic Testing (`MockCrypto`):** Deterministic pseudo-random crypto outputs are active only when a test explicitly binds `entrust { MockCrypto(seed) }`.
- **Virtual-Root `MemFs` Traversal Clamping:** Inside `entrust { MemFs } { ... }`, `stone_ll_memfs_resolve` in `runtime/offices.stone` confines every `Fs` path to a thread-local sandbox root (up to 32 nested scopes). It strips drive prefixes on Windows, collapses `.` segments, and clamps `..` segments at the virtual root so traversal cannot escape outside the sandbox directory.
- **HashDoS-Resistant Maps (`Map` / `Set`):** Default hash maps in `runtime/map.stone` use 128-bit keyed SipHash-1-3 seeded from the OS CSPRNG at process initialization.

---

## Static Verification & Memory Safety Boundaries

- **Demonstratio Static Prover (`compiler-stone/main.stone`, `compiler-stone/arm64.stone`):** Statically verifies division-by-zero, signed overflow, and contract obligations with check elision across LLVM 23, direct x86-64, and direct ARM64 backends. Unproven obligations retain deterministic runtime traps (`EXIT=101` / `@llvm.trap()`). Dynamic `Vec<i64>` out-of-bounds indexing traps with `EXIT=101` across all 5 zero-LLVM native targets.
- **Ownership, Linearity, Purity & FFI (`compiler-stone/main.stone`):** CFG dataflow analysis enforces move, view, partial-move, NLL, and linear-type rules across all exit paths. `@sanctuary` purity is checked transitively across the call graph: capability offices (`Fs`, `Net`, `Clock`, etc.) and unmarked `extern "C"` declarations are rejected inside `@sanctuary` functions and `sanctuary { ... }` blocks, while locally discharged pure algebraic effect handlers (`handle ... with`) are permitted.
- **Deterministic Memory Reclamation (`runtime/mem.stone`, `runtime/val.stone`, `runtime/obj.stone`):** Native binaries reclaim allocations deterministically via RC-1 reference counting and scope drops, backed by a 64 MiB mark-and-sweep cycle fallback (`2.42 MB` peak RSS and measured `0` GC sweeps across 200k churn; acyclic workloads may pass `--no-cycle-gc`, wired natively into `@main` via `stone_ll_set_no_cycle_gc(true)`).
- **Bounded BFS Model Checker (`stone verify`):** Exhaustively explores reachable states up to `max_states`. If exploration stops at the state cap with unexplored successors remaining, `stone verify` fails closed as `INCONCLUSIVE` (`complete: false`, `passed: false`) with a non-zero exit code.
