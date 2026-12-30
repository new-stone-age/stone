# Security Policy

## Supported Versions

| Version | Supported | Notes |
|---|---|---|
| `0.2.x` | Yes | Active self-hosted branch (`new-stone-age/stone`, `0` `.rs` / `0` `.c` / `0` `.h` files in compiler, runtime, or bootstrap) |
| `< 0.2.0` | No | Superseded by `0.2.0` pure self-hosted compiler and security updates |

## Reporting a Vulnerability

Report security vulnerabilities, compiler soundness bugs (false static proofs, ownership or linearity bypasses, `@sanctuary` or `extern "C"` purity leaks), or cryptographic/TLS flaws responsibly:

- Open a private GitHub Security Advisory at `https://github.com/new-stone-age/stone/security/advisories/new` (preferred).
- Open an issue tagged `security` only when no sensitive exploit details need embargo.

Include:
1. Affected component (`compiler-stone/*.stone` (`16` modules), `runtime/*.stone` (`14` modules), `ports/stone-kicad/`, `canon/`, or `pkg/`).
2. Minimal `.stone` reproducer and exact CLI command (`stone check --prove`, `stone run`, `stone test`, `stone verify`, `stone build --emit ...`, or `stone emit-elf`/`emit-arm64-elf`/`emit-pe`/`emit-macho`/`emit-arm64-macho`).
3. Observed vs. expected behavior across affected backends (Direct LLVM 23 native, `wasm32`, zero-LLVM x86-64 ELF64/PE32+/Mach-O, or zero-LLVM ARM64 ELF64/Mach-O).

---

## Toolchain Provenance & Verification Status

Stone `0.2.0` is 100% self-hosted in Stone (`0` `.rs`, `0` `.c`, `0` `.h`, `0` `Cargo.toml`, `0` `Cargo.lock` in compiler, runtime, or bootstrap). Both the `16`-module compiler (`compiler-stone/`) and the `14`-module freestanding runtime (`runtime/*.stone`, `1,072` Stone fns) bootstrap from auditable pure LLVM 23 IR seeds:

| Seed Artifact | Compressed (`.ll.gz`) | Uncompressed (`.ll`) | `define` / `declare` | Uncompressed `.ll` SHA-256 | `.ll.gz` SHA-256 |
|---|---:|---:|---:|---|---|
| `bootstrap/stonec_seed.ll.gz` | `2,966,528 B` (`2.83 MiB`) | `27,051,839 B` (`25.80 MiB`) | `1,173` / `283` | `bec658763420ce4b9805446524fda5b333b44d614949045b84d10f6c9dbf684e` | `0f983fe030f53793613f962e524d00da2abfe252c9b3504a0c1c1c9a47ef6851` |
| `bootstrap/stone_rt_seed.ll.gz` (Linux `x86_64`) | `702,811 B` (`686.3 KiB`) | `4,822,242 B` (`4.60 MiB`) | `964` / `68` (`62` OS) | `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c` | `b809925ccd79e5f95b2f62989161156c87d23acfbfe120d375c58ee85a19fc17` |
| `bootstrap/stone_rt_seed_linux_arm64.ll.gz` (`aarch64-linux`) | `698,571 B` (`682.2 KiB`) | `4,790,462 B` (`4.57 MiB`) | `950` / `65` (`62` OS) | `8318e9af675512afe3669732bd1c76ef4c28ab3a78454bb91a07cb6fd6af60b5` | `6e17d2b06f238f8b4873d5dee6740b575c963546caee66df6ed794d1f02ac7d6` |
| `bootstrap/stone_rt_seed_macos_arm64.ll.gz` (`aarch64-darwin`) | `698,132 B` (`681.8 KiB`) | `4,788,316 B` (`4.57 MiB`) | `950` / `64` (`61` `libSystem`) | `093410a98cd55e0c38c19a0f9610f73745f9437bbab5b1fce5bc6d06d8a2509` | `d0f4fab3332212ca16d78e67dde0cedcb668e0b2dd4a47167ed41f2574be1bc2` |
| `bootstrap/stone_rt_seed_macos_x64.ll.gz` (`x86_64-darwin`) | `702,453 B` (`686.0 KiB`) | `4,820,165 B` (`4.60 MiB`) | `964` / `67` (`61` `libSystem`+`$INODE64`) | `900383efe477020faf8d95d017d6b6d0c4c4daabe8a57fbc7005ce24cd7ca616` | `bf00a0597bab053050c097832c9c56ea53129b195de272fceb3e9f7a42cce3b4` |
| `bootstrap/stone_rt_seed_windows.ll.gz` (`x86_64-msvc`) | `708,619 B` (`692.0 KiB`) | `4,851,028 B` (`4.63 MiB`) | `964` / `73` (`67` Win32/UCRT, `0` POSIX) | `6046b320bf7b91226f0b4d50ee1da782b5c7d71527d37afdb8660b4d1021ae9f` | `ddaa76c57c45b39c114a7b65ed0962ec25b6cb943bb5db0856bff52ea42b37b8` |

*(Cross-OS runtime seeds are cross-compiled & OS-import verified via `llvm-as`/`llvm-link`/`opt`/`llc` to native ELF / Mach-O / COFF `.obj` with `0` POSIX leaks on Windows.)*

Both `sh bootstrap/build-standalone.sh` and `bash compiler-stone/bootstrap.sh` verify a **DOUBLE 3-way bit-for-bit LLVM 23 IR fixed point** (`seed.ll == stage2.ll == stage3.ll` AND `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`, `0 B` diff) with zero Rust and zero C files. Stripped `bootstrap/bin/stone` is **`6.58 MiB`** (`6,904,744 B` — **`6.5×` smaller** than `blood 0.0.20` at `42.9 MiB` / `45.0 MB`).

---

## Cryptographic Audit Status & Swappable Zero-C Lexical DI

Stone offers **two complementary cryptographic & TLS 1.3 deployment modes** through its built-in `Crypto` and `Tls` capability offices:

### 1. Swappable Zero-C Audited Host Libraries via Lexical DI (`pkg/openssl` & `pkg/awslc`)

For production deployments that require externally audited or FIPS-validated cryptography today, Stone ships first-party **zero-C** (`0` `.c`/`.h`, `0` extra `--link` flags) lexical dependency-injection stewards loaded dynamically via `dlopen`/`dlsym` (`LoadLibraryA`/`GetProcAddress` on Windows):

- **`pkg/openssl` (`OpenSslCrypto`, `OpenSslTls`):** Routes `Crypto` and `Tls` operations to the host's OpenSSL 3.5+ shared libraries (`libcrypto.so.3`/`libssl.so.3`, `libcrypto.3.dylib`/`libssl.3.dylib`, or `libcrypto-3-x64.dll`/`libssl-3-x64.dll`), including SHA-256/512, HMAC-SHA256, HKDF-SHA256, AES-256-GCM, X25519, bidirectional ML-KEM-768 interop, and TLS 1.3 (`X25519MLKEM768` + strict peer/hostname verification). Unimplemented operations fail closed with `CryptoError` and **never** silently fall back to pure-Stone crypto.
- **`pkg/awslc` (`AwsLcCrypto`, `AwsLcTls`):** Routes `Crypto` and `Tls` operations to AWS-LC (`STONE_AWSLC_LIBCRYPTO` / `STONE_AWSLC_LIBSSL` or system library paths). If AWS-LC is absent on the host, every call fails closed with `CryptoError` / `TlsError` and **never** silently falls back to pure-Stone crypto.
- **Single-entrypoint lexical swap across the entire ecosystem:** Wrapping an entrypoint in `entrust { Host, OpenSslCrypto, OpenSslTls } { ... }` or `entrust { Host, AwsLcCrypto, AwsLcTls } { ... }` automatically routes every downstream library declaring `needs { Crypto }` / `needs { Tls }` — including `pkg/http`, `pkg/grpc`, `pkg/pg`, `pkg/redis`, and `pkg/jwt` — and propagates the active stewards into `Parallel.*` worker threads (`tests/stone/crypto_di_stewards.stone`).

### 2. Built-In Pure-Stone Runtime Stack (`runtime/crypto.stone`, `runtime/zstd.stone`, `pkg/pqc`, `pkg/crypto`)

By default (`entrust { Host }` / `entrust { PqCrypto, PqTls }`), Stone ships a 100% pure-Stone self-contained cryptography, hybrid PQ-TLS 1.3, and Zstandard stack calling OS system libraries directly via `extern "C"` (`libc`/`libm`/`libpthread` on Linux, `libSystem` on macOS, UCRT/Kernel32/Advapi32/Crypt32/Winsock2 on Windows 11) with zero OpenSSL and zero `libzstd` dependencies.

### What Is Verified Today

- **Known Answer Tests (KATs):** NIST ACVP / FIPS 202 (SHA3-256, SHAKE-256), NIST FIPS 203 (ML-KEM-768 keygen, encaps, decaps, and constant-time Fujisaki-Okamoto implicit rejection), NIST SP 800-38D (AES-256-GCM vectors plus ciphertext, tag, and AAD tamper rejection), FIPS 180-4 (SHA-256/SHA-512), RFC 4231 (HMAC-SHA256), RFC 5869 (HKDF-SHA256), and WOTS+/XMSS tamper rejection, verified via `stone test tests/stone/crypto_tls_zstd.stone`, `tests/stone/crypto_di_stewards.stone`, and `pkg/{pqc,crypto,openssl,awslc}`.
- **Pure-Stone Crypto & TLS Hardening (`runtime/crypto.stone`, `pkg/pqc/pqc.stone`):**
  - **Bounded memoized X.509 DFS (`cr_x509_verify_dfs`):** Caps chain depth (`< 8`) and total signature verifications (`< 32`) with `failed_mask` memoization to eliminate `O(n!)` certificate-chain DoS.
  - **Volatile constant-time barriers:** `cr_ct_memeq` and ML-KEM-768 Fujisaki-Okamoto implicit rejection accumulate diffs through volatile memory (`Ptr.mmio_write_u64`/`Ptr.mmio_read_u64` + `cr_ct_barrier_u64`) to block `-O3` short-circuiting.
  - **Strict X.509v3 & TLS 1.3 validation:** RFC 6125 SAN-only hostname/IP matching (no deprecated Subject CN fallback), non-CA leaf enforcement (`BasicConstraints CA=true` rejected on leaf), RSA modulus `>= 2048`-bit and odd public exponent `e <= 33`-bit (`<= 0x100000001`), fail-closed `NameConstraints` rejection, and RFC 8446 §4.1.3 TLS 1.3 downgrade sentinel (`DOWNGRD`) rejection.
  - **Windows CryptoAPI trust-store hardening:** Rejects disallowed certificates (`CERT_DISALLOWED_FILETIME_PROP_ID = 104`) and enforces Windows CTL EKU properties (`CERT_ENHKEY_USAGE_PROP_ID = 9`: `szOID_KP_SERVER_AUTH` / `anyExtendedKeyUsage`).
  - **Secret zeroization & linear key encapsulation:** Volatile `cr_secure_zero` wipes ML-KEM `ct_prime` and ephemeral intermediates on both success and failure paths; `pub linear struct XmssSecretKey` in `pkg/pqc/pqc.stone` keeps all fields private so external callers cannot destructure or extract `sk_seed` and cannot reuse one-time WOTS+ leaves.
- **Hardware AES-NI + PCLMULQDQ Acceleration:** Inline LLVM 23 x86-64 `AES-NI` + 4-way Karatsuba `PCLMULQDQ` intrinsics in `runtime/crypto.stone` with `Ptr.cpu_has_aesni()` runtime `cpuid` dispatch (**`2,695.44 MiB/s`** raw AES-256-GCM encrypt, **`3,246.39 MiB/s`** raw decrypt across 256 MiB; `307.58 MiB/s` high-level hex-string API) and a portable software fallback on architectures without AES-NI/PCLMULQDQ.
- **Live PQ-TLS 1.3 & Zstd Interoperability:** RFC 8446 hybrid Post-Quantum `X25519MLKEM768` (`0x11EC`) + `TLS_AES_256_GCM_SHA384` with X.509v3 chain verification against the OS Root CA trust store and fail-closed hostname/untrusted-CA rejection, tested live over HTTPS against `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301) under both pure-Stone `PqTls` and `OpenSslTls`. Bidirectional RFC 8878 Zstandard interoperability passes `55/55` vectors against the `zstd` CLI across compression levels `-1` through `-19`.
- **Verification, Continuous Fuzzing & Sanitizers:** AddressSanitizer, LeakSanitizer, and UndefinedBehaviorSanitizer (`ASan + LSan + UBSan`) are supported via `--asan`/`--ubsan`/`--tsan` in `compiler-stone/driver.stone` and pass with `0` errors and `0` leaks across the compiler driver, all `16` modules of `ports/stone-kicad/src/`, and all `12/12` `tests/stone/*.stone` regression & fuzz suites (`79/79` tests under real `--asan`+LSan & `--ubsan`, including the `17`-suite pure-Stone continuous mutation fuzzer `tests/stone/fuzz_suite.stone` covering `44` parser/decoder entrypoints, + `3/3` BFS `verify` models), alongside `16/16` compiler unit suites (`75/75` tests), `8/8` multi-arch bare-metal gates (`tests/stone/baremetal_verify.sh`), and `68/68` `canon/` (5) + `pkg/` (63) modules.

### What Is Not Yet Completed

- **Unaudited Pure-Stone Cryptography:** Stone's built-in pure-Stone cryptography and PQ-TLS 1.3 implementations (`runtime/crypto.stone`, `pkg/pqc/`, `pkg/crypto/`, `pkg/tls/`) have **not been independently audited by a third-party human cryptographer**. Teams requiring externally audited or FIPS-validated cryptography should entrust `pkg/openssl` (`OpenSslCrypto`, `OpenSslTls`) or `pkg/awslc` (`AwsLcCrypto`, `AwsLcTls`) at the application entrypoint.
- **Physical Side-Channel Audit:** Hardware AES-NI + PCLMULQDQ applies on x86-64 CPUs exposing those instructions; other targets execute the portable software path. Side-channel resistance has not been externally audited on physical hardware.

---

## Entropy, Randomness, Sandboxing & HashDoS Defenses

- **Live Cryptographic Entropy (`PqCrypto` / `Host`):** Key generation, encapsulation, nonces, and `Crypto.random_bytes`/`Crypto.random_hex` in `runtime/crypto.stone` and `runtime/ffi.stone` read directly from the OS CSPRNG (**`getrandom(2)` primary** with EINTR retry and **`/dev/urandom` `O_CLOEXEC` fallback** on Linux, `arc4random_buf` on macOS, `Advapi32` `SystemFunction036` / `RtlGenRandom` on Windows 11). If OS entropy cannot be obtained, live `PqCrypto` fails closed with `CryptoError` and never falls back to a PRNG.
- **Deterministic Testing (`MockCrypto`):** Deterministic pseudo-random crypto outputs (`Crypto.random_bytes`, `Crypto.random_hex`, keygen) are active only when a test explicitly binds `entrust { MockCrypto(seed) }`. Unwinding or exiting the lexical scope immediately restores the OS CSPRNG, and `MockCrypto(seed)` propagates cleanly into `Parallel.*` worker threads.
- **Virtual-Root `MemFs` Traversal Clamping:** Inside `entrust { MemFs } { ... }`, `stone_ll_memfs_resolve` in `runtime/offices.stone` confines every `Fs` path to a thread-local sandbox root (up to 32 nested scopes). It strips drive prefixes on Windows, collapses `.` segments, rejects embedded NUL bytes, blocks intermediate and final symlinks (`O_NOFOLLOW`), protects the `0700` sandbox root from deletion/rename, and clamps `..` segments at the virtual root so traversal cannot escape outside the sandbox directory.
- **Compiler & MCP Sandboxing (`--sandbox-root`, `tools/stone-mcp.py`):** `--sandbox-root` canonicalizes candidate paths via cross-OS `stone_ll_fs_canonical_cstr` (`realpath` on POSIX, `GetFinalPathNameByHandleA` on Windows) to block symlink and Windows drive-root escapes on entry files, `use` imports, and `@embed_bytes`/`Ptr.embed_bytes`. `tools/stone-mcp.py` enforces fail-closed `--sandbox-root` and disables native execution (`stone_run`/`stone_test`) by default unless explicitly opted in with `--allow-exec` or `STONE_MCP_ALLOW_EXEC=1`.
- **HashDoS-Resistant Maps (`Map` / `Set`):** Default hash maps in `runtime/map.stone` use 128-bit keyed SipHash-1-3 seeded from the OS CSPRNG at process initialization.

---

## Static Verification & Memory Safety Boundaries

- **First-Class `Unsafe` Capability Office (`compiler-stone/typeck.stone`):** Raw-pointer operations (`Ptr.*` memory, MMIO, inline assembly, atomics) and `extern "C"` FFI calls are gated by the `Unsafe` capability office (`needs { Unsafe }` or lexical `entrust { Unsafe } { ... }`) with zero runtime overhead in both hosted and `--no-runtime` bare-metal modes. `Host` does **not** grant `Unsafe`, and `@sanctuary` transitively forbids `Unsafe`. Pure compile-time metadata (`Ptr.{target_os,target_arch,is_baremetal,size_of,align_of,offset_of,cpu_has_aesni,is_null,null,embed_bytes_len}`) remains safe without `Unsafe`.
- **Demonstratio Static Prover, Runtime `ensures` & Checked Overflow (`compiler-stone/{typeck,codegen_llvm,codegen_x64,arm64}.stone`):** Statically verifies division-by-zero, bounds, and `requires`/`ensures` contract obligations with check elision across LLVM 23, direct x86-64, and direct ARM64 backends. Unproven `ensures` postconditions and division obligations retain deterministic runtime traps (`EXIT=101` / `@llvm.trap()`). Debug signed integer overflow checking is ON by default at `-O0` (`stone build`, `stone run`, `stone test`), OFF in `--release` (`0%` overhead), and overridable via `--overflow-checks` / `--no-overflow-checks` (explicit `.wrapping_*` & unsigned `u*` remain wrapping). Dynamic `Vec<i64>` out-of-bounds indexing traps with `EXIT=101` across all 5 zero-LLVM native targets.
- **Ownership, `must_use`, Linearity, Purity & FFI (`compiler-stone/{typeck,ownership}.stone`):** CFG dataflow analysis enforces move, view, partial-move, NLL, and linear-type rules across all exit paths. Unused `Result<...>` and `Option<...>` expression statements are compile-time `must_use` errors (explicitly bind `let _ = ...` to discard). `@sanctuary` purity is checked transitively across the call graph: capability offices (`Fs`, `Net`, `Clock`, `Unsafe`, etc.) and `extern "C"` calls are rejected inside `@sanctuary` functions and `sanctuary { ... }` blocks, while locally discharged pure algebraic effect handlers (`handle ... with`) are permitted.
- **Perceus-Style Deterministic Memory Reclamation (`runtime/{mem,val,obj,str}.stone`):** Native binaries reclaim allocations deterministically via single-threaded non-atomic RC-1 reference counting, lock-free unique-owner (`rc == 1`) release, O(1) `tmp`-steal ownership transfer (`stone_ll_assign_move`/`bind_move`), `rc == 1` in-place string concat reuse (`stone_ll_str_concat_reuse`), and immutable-local non-materialization, backed by a 64 MiB mark-and-sweep cycle fallback (`2.42 MB` peak RSS and measured `0` GC sweeps across 200k churn; acyclic workloads may pass `--no-cycle-gc`, wired natively into `@main` via `stone_ll_set_no_cycle_gc(true)`).
- **Bounded BFS Model Checker (`compiler-stone/verifier.stone`, `stone verify`):** Exhaustively explores reachable states up to `max_states`. If exploration stops at the state cap with unexplored successors remaining, `stone verify` fails closed as `INCONCLUSIVE` (`complete: false`, `passed: false`) with a non-zero exit code.
