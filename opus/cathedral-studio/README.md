# Cathedral Studio — The Stone Magnum Opus

> *"Super hanc petram aedificabo Ecclesiam meam."* — Matthew 16:18
> **Four production systems subsystems unified in one zero-GC `-O3` native Stone binary.**

`opus/cathedral-studio/main.stone` is a flagship, self-contained real-world systems application written **100% in Stone** demonstrating every core capability of the Stone language, compiler, static proof engine (*Demonstratio*), built-in BFS model checker (`verify`), deterministic RC-1 memory management (`gc_sweeps = 0`), and Stone's pure-Stone cryptographic, PQ-TLS 1.3, and RFC 8878 Zstandard runtime offices (`0 OpenSSL`, `0 libzstd`; independent third-party cryptographic audit pending — see [`SECURITY.md`](../../SECURITY.md)).

## Subsystems

1. **Procedural 3D Gothic Cathedral Architect & Z-Buffered Renderer (`render3d`) + 3.2s Acoustic Soundscape (`audio`)**:
   - Constructs a configurable 5-bay **3D Gothic Basilica** (819 triangles): checkered stone courtyard piazza, parvis steps, central nave & side aisles, exterior flying buttresses with pinnacles, cruciform transept, eastern apse, twin West Front bell towers with cornices & belfry lancets, 12-petal illuminated stained-glass rose window, portal & twin torch braziers, crossing lantern tower, central octagonal spire, and gleaming 3D Golden Cross.
   - Renders a **640×400 RGB** twilight architectural frame via full Z-buffered barycentric triangle rasterization with dual directional (warm sunset + cool moonlight) and twin portal torch point lighting, metallic specular highlights, twilight sky gradient, crescent moon, and starfield -> `out/cathedral_opus.ppm` (768,015 bytes).
   - Synthesizes a **3.20-second** European cathedral bronze bell (8 inharmonic partials: D3 Bourdon, A3 Angelus Fifth, D4 Sanctuary Octave) + Gregorian Dorian Mode I choir/organ chord with 4-tap stone-vault reverb -> `out/cathedral_opus.wav` (141,164 bytes, 70,560 samples @ 22,050 Hz 16-bit PCM).

2. **Pure-Stone Cryptographic Vault, SHA-256 Binary Merkle Chain, Live PQ-TLS 1.3 & RFC 8878 Zstandard**:
   - Generates a 256-bit CSPRNG master key (`Crypto.random_hex(32)`) and per-record 96-bit nonces (`Crypto.random_hex(12)`).
   - Seals 8 architectural blueprint & stewardship ledger records using pure-Stone **AES-256-GCM** (`Crypto.aes256_gcm_encrypt` / `decrypt`) with AAD binding, verifies 8/8 decryptions via constant-time `Crypto.ct_eq`, and verifies **3/3 adversarial tamper rejections** (ciphertext, GCM tag, AAD -> `CryptoError`). Note: Stone's pure-Stone cryptography passes NIST KATs and sanitizer checks, and has not yet undergone an independent third-party cryptographic audit (`SECURITY.md`).
   - Builds an 8-leaf **SHA-256 Binary Merkle Tree**, generates and verifies all 8 three-step inclusion proofs via `Crypto.ct_eq`, and seals the root with `Crypto.hmac_sha256`.
   - Executes a **live pure-Stone PQ-TLS 1.3 loopback handshake** (`Tls.loopback_handshake`) transmitting the sealed Merkle Root.
   - Compresses the full serialized vault ledger snapshot via pure-Stone **RFC 8878 Zstandard** (`Zstd.compress_hex` / `Zstd.decompress_hex`), verifying lossless roundtrip and corrupt-frame `CompressionError` rejection (`0 libzstd`).

3. **Anno Domini 2026 Liturgical Observatory + Spec-Compliant `%PDF-1.4` Charter + Interactive HTML5/SVG Studio Dossier**:
   - Pure `@sanctuary` Gregorian Computus (`Easter Sunday 2026-04-05`), 12 principal movable/solemnity feasts, liturgical seasons, vestment colors, and all 7 Canonical Hours with traditional Latin antiphons.
   - Generates a genuine 2-page **`%PDF-1.4` Architectural & Liturgical Charter** (`out/cathedral_charter.pdf`, 11,499 bytes, 8 indirect objects, Helvetica & Helvetica-Bold Type1 fonts, vector borders & golden cross graphic, byte-exact 20-byte `xref` table verified in-process by `verify_pdf_xref`).
   - Generates a self-contained **Interactive HTML5 + Inline SVG Studio Dossier** (`out/studio_dashboard.html`, 26,572 bytes) featuring tabbed views, an inline SVG Gothic elevation, a clickable 15-node Binary Merkle Tree SVG inspector, Crypto/TLS/Zstd verification badges, the AD 2026 liturgical calendar table, and HTTP/1.1 API telemetry.

4. **Embedded HTTP/1.1 Studio API, Prometheus `/metrics`, Native Benchmark & Live TCP Server (`--serve <port>`)**:
   - Pure `@sanctuary` HTTP/1.1 wire parser/serializer and typed router serving:
     - `GET /api/status`
     - `GET /api/liturgy/2026`
     - `GET /api/vault/merkle`
     - `GET /api/vault/audit`
     - `GET /metrics` (Prometheus exposition format)
   - Default run executes a **5,000-request** native HTTP/1.1 dispatch + live SHA-256 Merkle inclusion proof verification benchmark (~**187,946–192,761 req/s**, ~5.2–5.3 µs/req).
   - Supports `--serve <port>` (and optional `--max-requests <N>`, `--bench <N>`, `--out-dir <dir>`) for live POSIX TCP HTTP/1.1 serving.

## Verified Metrics & Quality Gate

| Check | Result |
|---|---|
| `stone check --prove opus/cathedral-studio/main.stone` | **OK** (`48.39 ms`, **222 static proofs**, **169 elidable checks**) |
| `stone test opus/cathedral-studio/main.stone` | **10 passed, 0 failed** (including 64-trial `Tape` property test) |
| `stone verify opus/cathedral-studio/main.stone` | **2 verified, 0 violated** (`cathedral_vault_merkle_tls_safety`: 200 states; `cathedral_studio_pipeline_safety`: 10 states) |
| `stone build --release` | Native `-O3` binary (`0 OpenSSL`, `0 libzstd`, links only `libc` + `libm`) |
| `STONE_MEM_STATS=1` full end-to-end run | **205 ms total**, **`det_drops = 281,373`**, **`gc_sweeps = 0`**, `peak_live_bytes = 23,855,516` |
| HTTP/1.1 + Merkle Verification Benchmark | **5,000 reqs + 5,000 SHA-256 Merkle proofs in 26 ms** (**187,946 req/s**, **5.32 µs/req**) |

## Quickstart

```bash
# Typecheck + Demonstratio static proofs
./bootstrap/bin/stone check --prove opus/cathedral-studio/main.stone

# Run all 10 unit & property tests
./bootstrap/bin/stone test opus/cathedral-studio/main.stone

# Run both exhaustive BFS finite-state formal models
./bootstrap/bin/stone verify opus/cathedral-studio/main.stone

# Build & run native -O3 binary (pure-Stone runtime, zero OpenSSL/libzstd dependencies)
./bootstrap/bin/stone build --release opus/cathedral-studio/main.stone -o /tmp/cathedral_studio
STONE_MEM_STATS=1 /tmp/cathedral_studio

# Optional: start live HTTP/1.1 Studio API server on port 8080
/tmp/cathedral_studio --serve 8080
```
