# Scriptorium — Monastic Knowledge, Liturgy & Publishing Suite

> *"Ora et Labora."* — Rule of St. Benedict
> Written in **Stone** (`suites/scriptorium`), compiled to native machine code with zero garbage collector and zero FFI (`allow_ffi: false`).

The **Scriptorium Suite** comprises three self-contained, statically verified native tools built on the Stone Standard Canon (`canon.liturgy`, `canon.text`), typed capability effects (`Fs`, `Stdio`, `Env`), pure `@sanctuary` cores, **Demonstratio** static proofs, virtual `entrust { MemFs }` tests, and built-in BFS `verify` model checks.

---

## Tools in This Suite

### 1. `breviary.stone` — Catholic Liturgical Calendar & Divine Office CLI
Built on `@sanctuary` Gregorian Computus (`canon.liturgy`):
- Computes all major movable feasts for any Gregorian year (`1583..9999`): Baptism of the Lord, Ash Wednesday, Palm Sunday, Holy Thursday, Good Friday, Holy Saturday, Easter Sunday, Ascension Thursday, Pentecost Sunday, Trinity Sunday, Corpus Christi, and the First Sunday of Advent.
- Determines liturgical season (English & Latin), vestment color (including solemnity overrides for Palm Sunday, Holy Thursday, Good Friday, Holy Saturday, Pentecost, Trinity Sunday, and Corpus Christi), Sunday/weekday lectionary cycles, and Paschal offset.
- Displays all seven Canonical Hours (Office of Readings through Compline) with Latin antiphons and highlights the active hour.
- Includes a 64-trial property test verifying canonical day offsets across Gregorian years `1583..3000` and a `verify` BFS finite-state model check (`divine_office_daily_cycle`) proving strict sequential progression and Lauds/Vespers hinge invariants across a 3-day vigil.

**Usage:**
```bash
./breviary                       # Default showcase: Easter Sunday 2026 at Lauds (06:00)
./breviary 2027                  # Easter Sunday 2027 at Lauds (06:00)
./breviary 2026 4 3 15           # Good Friday 2026 at None (15:00)
```

---

### 2. `codex.stone` — Monastic Markdown-to-HTML Codex & Static Site Publisher
Built on pure `@sanctuary` inline & block parsers (`canon.text`) and capability-safe `Fs` publishing:
- Parses headings (`#`, `##`, `###`), paragraphs, blockquotes (`>`), unordered lists (`-`, `*`), horizontal rules (`---`, `***`, `___`), inline code (`` `...` ``), bold (`**...**`), italic (`*...*`), and inline links (`[label](href)`).
- Automatically generates deterministic heading slugs (with collision suffixing), a structured HTML Table of Contents (`Tabula Materiarum`), and a full link audit detecting broken `#anchor` references, empty targets, malformed links, and unsafe URI schemes (`javascript:`, `vbscript:`, `data:`).
- Embeds classical monastic rubrication CSS (warm stone parchment `#faf7f0`, deep crimson `#8b1e3f`, Palatino/Georgia serif typography).
- File I/O (`publish_markdown_file`, `publish_markdown_text`) is capability-scoped with `needs { Fs } fails { IoError }` and tested without touching disk via `entrust { MemFs }`.

**Usage:**
```bash
./codex                              # Compile built-in Charter & print summary + HTML body preview
./codex --demo charter.html          # Publish built-in monastic Charter to standalone HTML5
./codex input.md output.html         # Compile Markdown manuscript to rubricated HTML5
```

---

### 3. `vellum.stone` — Embedded Transactional KV & Relational Table Ledger Engine
Built on Stone's keyed SipHash-1-3 `Map` and framed Write-Ahead Log (WAL) persistence (`Fs.read_text` / `Fs.write_text` / `Fs.append_text`):
- **ACID Staged Transactions**: `BEGIN`, `SET`, `INSERT`, `DELETE`, `COMMIT`, and `ROLLBACK` with staged write-set isolation (read-your-own-writes inside an active transaction while the committed snapshot remains isolated until `COMMIT`).
- **Relational Tables & Aggregations**: Structured `table:row_id` rows (`col=val|col2=val2`), deterministic lexicographically sorted `SCAN` / table scans (shielded from SipHash bucket order), and `COUNT` / `SUM` aggregations over prefixes and numeric table columns.
- **Crash-Safe WAL Replay & Compaction**: Tab-delimited, escape-safe framed transactions (`TX_BEGIN`, `PUT`, `DEL`, `TX_COMMIT`). Uncommitted or torn frames at EOF from a mid-transaction crash are cleanly discarded on replay; `CHECKPOINT` compacts live committed state into a minimal snapshot WAL via `Fs.write_text`.
- **Verification**: Unit & 64-trial property tests (including `entrust { MemFs }` WAL crash recovery & script execution) plus a `verify` BFS finite-state model check (`vellum_tx_rollback_conservation`) proving rollback conservation, zero staged residue when idle, and WAL-to-committed-state lockstep across commits, rollbacks, and mid-transaction crashes.

**Usage:**
```bash
./vellum                                 # Default native ACID + WAL crash-recovery showcase
./vellum --wal ledger.wal commands.txt   # Replay WAL, execute batch script, persist commits
./vellum --inspect ledger.wal            # Replay WAL and print full ledger audit report
./vellum --checkpoint ledger.wal         # Compact WAL file into a clean snapshot frame
```

**Supported Script Commands:**
`BEGIN`, `SET <key> <value>`, `INSERT <table> <id> <col=val>...`, `GET <key>`, `DELETE <key>`, `DELETE <table> <id>`, `COMMIT`, `ROLLBACK`, `SCAN [prefix]`, `COUNT [prefix]`, `SUM <prefix>`, `SUM <table> <column>`, `CHECKPOINT`, `STATS`.

---

## Verification, Testing & Native Release Builds

Run from the Stone repository root:

```bash
# Static type, ownership, effect, and Demonstratio proof checks
./target/release/stone check --prove suites/scriptorium/breviary.stone
./target/release/stone check --prove suites/scriptorium/codex.stone
./target/release/stone check --prove suites/scriptorium/vellum.stone

# Unit, MemFs, and property-based tests
./target/release/stone test suites/scriptorium/breviary.stone
./target/release/stone test suites/scriptorium/codex.stone
./target/release/stone test suites/scriptorium/vellum.stone

# Finite-state BFS model checking
./target/release/stone verify suites/scriptorium/breviary.stone
./target/release/stone verify suites/scriptorium/vellum.stone

# Native -O3 release binaries
./target/release/stone build --release suites/scriptorium/breviary.stone -o /tmp/stone_breviary
./target/release/stone build --release suites/scriptorium/codex.stone    -o /tmp/stone_codex
./target/release/stone build --release suites/scriptorium/vellum.stone   -o /tmp/stone_vellum
```

### Verified Gate Summary

| Tool | Demonstratio Proofs | Tests Passed | BFS `verify` | Release Binary Size |
|---|---:|---:|---|---:|
| `breviary.stone` | 165 proven, 0 disproven (114 elidable) | 5 / 5 (incl. 64-trial prop) | `divine_office_daily_cycle` (28 states) | 137,344 bytes |
| `codex.stone` | 42 proven, 0 disproven (25 elidable) | 5 / 5 (incl. `MemFs`) | — | 178,592 bytes |
| `vellum.stone` | 22 proven, 0 disproven (15 elidable) | 6 / 6 (incl. `MemFs` + 64-trial prop) | `vellum_tx_rollback_conservation` (69 states) | 241,528 bytes |
