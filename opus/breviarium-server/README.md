# Breviarium & Scriptorium (`opus/breviarium-server`)

> *"Super hanc petram aedificabo Ecclesiam meam."* — Matthew 16:18
> **A single-binary, self-hosted Catholic web application written 100% in Stone — zero GC sweeps, pure-Stone AES-256-GCM + PQ-TLS 1.3, SHA-256 Merkle WAL, and byte-exact `%PDF-1.4` devotional booklet generation.**

## Features

1. **Monastic Parchment & Cathedral Indigo/Gold Web Application (`GET /`)**:
   - Self-hosted single-page web UI styled in cathedral indigo (`#0f1229`), monastic parchment (`#faf7f0`), rubric crimson (`#8b1e3f`), and illuminated gold (`#d4af37`) with 4 interactive tabs backed by live Stone JSON & binary endpoints.
2. **Divine Office & Roman Liturgical Calendar (`GET /api/liturgy?year=2026&month=12&day=24[&hour=18]`)**:
   - Pure `@sanctuary` Anonymous Gregorian Computus (`1583..=4099`) for Easter Sunday, liturgical season (English & Latin), vestment color (including feast overrides), Sunday/weekday lectionary cycles, all **12 movable feasts**, and all **7 Canonical Hours** (*Office of Readings, Lauds, Terce, Sext, None, Vespers, Compline*) with time windows, Latin hymns, Latin antiphons, and Psalm selections.
3. **Catholic Classics & Church Fathers Codex Search (`GET /api/search?q=<term>`)**:
   - Pure `@sanctuary` full-text, multi-term, and `*` wildcard search across **16 bundled public-domain Catholic texts**: Psalms 23, 51, 91, 118; St. Augustine (*Confessions*); St. Thomas Aquinas (*Summa Theologiae* & *Adoro Te Devote*); Rule of St. Benedict; Nicene-Constantinopolitan Creed; *Magnificat*; *Benedictus*; *Nunc Dimittis*; *Salve Regina*; *The Angelus*; *Te Deum Laudamus*; and *Veni Creator Spiritus*.
4. **Encrypted Private Notes & Parish Stewardship Vault (`GET /api/notes`, `POST /api/notes`, `GET /api/audit`)**:
   - Every note is encrypted at rest with **pure-Stone AES-256-GCM** (`Crypto.aes256_gcm_encrypt` / `decrypt`, zero OpenSSL dependency; independent third-party cryptographic audit pending — see [`SECURITY.md`](../../SECURITY.md)) using a fresh 96-bit CSPRNG nonce (`Crypto.random_hex(12)`), bound AAD, and a 256-bit master key loaded from `BREVIARIUM_MASTER_KEY` (or `--ephemeral-key` for local development).
   - Authenticated **Write-Ahead Log (WAL)** persistence (`Fs.append_text` / `Fs.read_text`) written before in-memory commit, with crash-safe recovery that validates every record's GCM tag & leaf hash and discards torn trailing writes.
   - Domain-separated **SHA-256 Binary Merkle Tree** commitment verified in constant time (`Crypto.ct_eq`).
   - `GET /api/audit` runs live decryption across all records, Merkle root `Crypto.ct_eq` verification, an active ciphertext tamper-rejection probe, WAL inspection, and a live **pure-Stone PQ-TLS 1.3 loopback handshake** (`Tls.loopback_handshake`).
5. **One-Click `%PDF-1.4` Devotional & Liturgical Booklet (`GET /api/export/pdf?year=2026`)**:
   - Dynamically generates and serves a genuine 3-page binary `Content-Type: application/pdf` **`%PDF-1.4`** booklet with exact 20-byte `xref` offsets containing all 12 movable feasts, all 7 Canonical Hours, selected Psalms/Canticles, and the vault's SHA-256 Merkle audit seal, independently checked by `verify_pdf_xref`.
6. **Observability (`GET /api/health`, `GET /metrics`)**:
   - JSON health/vault report and Prometheus `0.0.4` text exposition metrics.

## Build, Verify & Run

```bash
# 1. Static type, ownership, effect & Demonstratio proof check
./bootstrap/bin/stone check --prove opus/breviarium-server/main.stone

# 2. Run all unit & property-based tests
./bootstrap/bin/stone test opus/breviarium-server/main.stone

# 3. Run both exhaustive BFS finite-state model checks
./bootstrap/bin/stone verify opus/breviarium-server/main.stone

# 4. Compile native -O3 release binary
./bootstrap/bin/stone build --release opus/breviarium-server/main.stone -o /tmp/breviarium_server

# 5. Automated end-to-end self-check (with memory stats proving gc_sweeps=0)
STONE_MEM_STATS=1 /tmp/breviarium_server --self-check

# 6. Run live self-hosted server on http://127.0.0.1:8080 (with 256-bit hex master key)
BREVIARIUM_MASTER_KEY=$(openssl rand -hex 32) /tmp/breviarium_server --port 8080 --wal ./breviarium_vault.wal
```

### CLI Options
- `--port <1..65535>`: TCP listen port (default `8080`)
- `--host <addr>`: Bind address (default `127.0.0.1`)
- `--max-requests <N>`: Stop cleanly after serving `N` requests (`0` = run continuously)
- `--wal <path>`: Persistent encrypted WAL file path (default `/tmp/breviarium_vault.wal`)
- `--ephemeral-key`: Generate a fresh random 256-bit key in memory for disposable local testing when `BREVIARIUM_MASTER_KEY` is unset
- `--self-check`: Run end-to-end verification across all 7 subsystems and exit

## Verification Results

| Gate | Result |
|---|---|
| `stone check --prove` | **307 proven**, 364 runtime-guarded, **0 disproven** (183 checks elidable) |
| `stone test` | **10 passed, 0 failed** (including 2 property tests x 64 trials) |
| `stone verify` | **2 verified, 0 violated** (`breviarium_vault_integrity`: 272 states; `breviarium_http_session_safety`: 497 states) |
| `stone build --release` | **925,896 bytes** (~905 KB native `-O3`, 55/121 runtime checks elided by Demonstratio) |
| `STONE_MEM_STATS=1 --self-check` | **7/7 PASS** in ~10 ms (`det_drops=20422`, **`gc_sweeps=0`**, `peak_live_bytes=348021`) |
| Live TCP `curl` Suite | **9/9 endpoints verified** (`200`/`201`, valid JSON, TLS 1.3 verified, `%PDF-1.4` 12,757 bytes, WAL restart recovery) |
