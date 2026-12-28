# `pkg.pqc` — Pure-Stone Post-Quantum Cryptography

A 100% pure `@sanctuary` Stone post-quantum cryptography library implementing NIST FIPS 202 (SHA-3 / SHAKE), NIST FIPS 203 (ML-KEM-768 / Kyber), RFC 8391-style WOTS+ & 4-leaf Merkle XMSS hash-based signatures, and a built-in BFS `verify` formal model check for Fujisaki-Okamoto implicit rejection and PQ-TLS transcript binding.

> **Security Notice (Honest Disclosure):** While every algorithm is verified against official NIST FIPS 202 / FIPS 203 test vectors and compiles to native `-O3` machine code, this package is an **unaudited pure-Stone reference implementation** and does not provide hardware side-channel or compiler optimization-barrier guarantees against timing/cache attacks.

## Modules & Primitives

### 1. NIST FIPS 202 — Keccak-f[1600], SHA3-256, SHA3-512, SHAKE-128 & SHAKE-256
- `keccak_f1600(state: Vec<i64>) -> Vec<i64>` — Full 24-round Keccak-f[1600] permutation with portable logical right shifts.
- `keccak_sponge(data: Bytes, rate: i64, domain_sep: i64, out_len: i64) -> Bytes` — Generic sponge supporting multi-block absorb and arbitrary-length XOF squeeze.
- `sha3_256`, `sha3_256_str_hex`, `sha3_512`, `shake128`, `shake256`, `shake256_str_hex`.

Verified official NIST FIPS 202 vectors:
- `SHA3-256("")` = `a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a`
- `SHA3-256("abc")` = `3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532`
- `SHAKE-256("", 32)` = `46b9dd2b0ba88d13233b3feb743eeb243fcd52ea62b81b82b50c27646ed5762f`
- `SHAKE-128("", 32)` = `7f9c2ba4e88f827d616045507605853ed73b8093f6efbc88eb1a6eacfa66ef26`

### 2. NIST FIPS 203 — ML-KEM-768 (`q = 3329`, `n = 256`, `k = 3`)
- Ring & NTT primitives: `mod_q`, `barrett_reduce`, `pow_mod_q`, `bitrev7`, `ntt`, `inv_ntt`, `ntt_mul`, `poly_mul_schoolbook`, `compress_d`, `decompress_d`, `byte_encode_d`, `byte_decode_d`, `sample_poly_cbd2` (`η = 2`), `sample_ntt`.
- Full Module-LWE KEM (`ek = 1184 B`, `dk = 2400 B`, `ct = 1088 B`, `ss = 32 B`):
  - `mlkem768_validate_ek(ek)` — FIPS 203 §7.2 modulus validation (`coeff < 3329`).
  - `mlkem768_keygen(d32, z32) -> Result<MlKemKeyPair, str>`
  - `mlkem768_encaps(ek, m32) -> Result<MlKemEncapsResult, str>`
  - `mlkem768_decaps(dk, ct) -> Result<Bytes, str>` — Constant-time re-encryption check with Fujisaki-Okamoto implicit rejection (`K_bar = SHAKE-256(z || ct, 32)`), never exposing a decryption oracle.

### 3. Hash-Based Signatures — WOTS+ (`w = 16`) & 4-Leaf Merkle XMSS
- `wots_keygen`, `wots_sign`, `wots_verify`, `wots_recover_pk` (default 256-bit SHA3-256: `64` message chains + `3` checksum chains = `67` chains; plus parameterized `wots_keygen_n` / `wots_sign_n`).
- `xmss_keygen`, `xmss_sign`, `xmss_verify` (4-leaf height-2 Merkle authentication tree with domain-separated internal node hashing and tamper rejection on message, leaf index, and authentication path).

### 4. Formal Verification (`verify`)
- `verify "pqc_kem_fo_transcript_safety"` — Exhaustive BFS state-space check proving:
  - Tampered ML-KEM ciphertexts trigger Fujisaki-Okamoto implicit rejection without leaking a decryption oracle (`oracle_leaked == 0`).
  - PQ-TLS session key establishment requires valid ML-KEM decapsulation, valid PQ signature verification, and handshake transcript binding.
  - One-time WOTS+/XMSS signing leaves are never reused.

## Companion PQ-TLS 1.3 Upgrade (`pkg/tls/tls.stone`)
`pkg/tls/tls.stone` includes Post-Quantum `NamedGroup` constants (`ML_KEM_768 = 0x0200`, `ML_KEM_1024 = 0x0201`, `X25519_MLKEM768 = 0x11EC`), RFC 8446 §4.2.8 `KeyShareEntry` wire framing (`0x0033`), `validate_pq_tls13_policy` with `require_post_quantum`, and the `pq_tls13_handshake_verification` BFS model check.

## Verification Commands

```bash
./target/release/stone check --prove pkg/pqc/pqc.stone
./target/release/stone test pkg/pqc/pqc.stone
./target/release/stone verify pkg/pqc/pqc.stone
./target/release/stone build --release pkg/pqc/pqc.stone -o /tmp/stone_pqc && /tmp/stone_pqc && rm -f /tmp/stone_pqc

./target/release/stone check --prove pkg/tls/tls.stone
./target/release/stone test pkg/tls/tls.stone
./target/release/stone verify pkg/tls/tls.stone
```
