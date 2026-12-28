# Cathedral CLI Developer Suite

> *"Super hanc petram aedificabo Ecclesiam meam."* — Matthew 16:18

A native, memory-safe developer CLI suite written entirely in **Stone** (`allow_ffi: false`), pairing pure `@sanctuary` core engines with explicit `needs { Fs }` capability effects, zero-disk `entrust { MemFs }` unit tests, property-based tests, and compile-time **Demonstratio** static proofs.

## Tools

| Tool | Source | Role | Native Binary (`-O3`) | Static Proofs | Tests |
|---|---|---|---|---|---|
| **Scribe** | [`scribe.stone`](scribe.stone) | High-speed recursive text & code search (`-i`, `-c`, `-n`, `-l`, `--ext`) | ~117 KB | 14 proven (0 disproven) | 6 passing (incl. 64-trial prop) |
| **Cantor** | [`cantor.stone`](cantor.stone) | Structured JSON path query, RFC 4180 CSV summary/filter/aggregation/to-JSON & `.stone` metadata projector | ~336 KB | 58 proven (0 disproven) | 6 passing (incl. 64-trial prop) |
| **Mason** | [`mason.stone`](mason.stone) | Fast recursive project file finder & language-aware LOC architectural mapper (incl. nested `/* /* ... */ */` block comments) | ~196 KB | 51 proven (0 disproven) | 6 passing (incl. 64-trial prop) |

---

## Building, Proving & Testing

From the repository root:

```bash
# 1. Static type, ownership, sanctuary & Demonstratio proof check
./target/release/stone check --prove suites/cathedral-cli/scribe.stone
./target/release/stone check --prove suites/cathedral-cli/cantor.stone
./target/release/stone check --prove suites/cathedral-cli/mason.stone

# 2. Run unit, MemFs, and property tests
./target/release/stone test suites/cathedral-cli/scribe.stone
./target/release/stone test suites/cathedral-cli/cantor.stone
./target/release/stone test suites/cathedral-cli/mason.stone

# 3. Compile native -O3 executables
./target/release/stone build --release suites/cathedral-cli/scribe.stone -o /tmp/stone_scribe
./target/release/stone build --release suites/cathedral-cli/cantor.stone -o /tmp/stone_cantor
./target/release/stone build --release suites/cathedral-cli/mason.stone  -o /tmp/stone_mason
```

---

## Usage Guide

### 1. Scribe — Text & Code Search (`scribe.stone`)

```bash
# Default no-arg usage + in-memory self-demo
scribe

# Count occurrences of @sanctuary across all .stone files in canon/
scribe -c --ext .stone "@sanctuary" canon

# Case-insensitive search with 1-based line numbers
scribe -in "verify" canon/verify.stone

# List matching file paths only
scribe -l "RingBuffer" canon
```

Options: `-i`/`--ignore-case`, `-c`/`--count`, `-n`/`--line-number`, `-l`/`--files-with-matches`, `--ext <suffix>`, `--demo`, `-h`/`--help`.

---

### 2. Cantor — JSON, CSV & Stone Query Engine (`cantor.stone`)

```bash
# Default no-arg usage + built-in JSON & CSV showcase
cantor

# JSON path queries (dot notation, array indices, negative indices, [*] wildcards)
cantor -r ".items[*].name" data.json
cantor --pretty ".config" data.json
cantor --keys "." data.json
cantor --count ".items" data.json

# CSV summary, filtering, projection, aggregation, group-by & JSON conversion
cantor --summary ledger.csv
cantor --where "hours>10" --agg "sum:stones" ledger.csv
cantor --agg "group:guild:stones" ledger.csv
cantor --to-json -r "[*].mason" ledger.csv

# Query structured metadata directly from .stone source files
cantor --pretty "." canon/verify.stone
cantor -r ".verifies[*]" canon/verify.stone
cantor ".sanctuary_count" canon/liturgy.stone
```

Options: `-r`/`--raw`, `--pretty`, `--compact`, `--keys`, `-c`/`--count`, `--csv`, `--json`, `--stone`, `--summary`, `--where <col op val>`, `--select <cols>`, `--agg <fn:col>`, `--to-json`, `--demo`, `-h`/`--help`.

---

### 3. Mason — Project File Finder & LOC Architectural Mapper (`mason.stone`)

```bash
# Map lines of code by extension in the current directory
mason

# Filter to .stone files with per-file breakdown and ASCII file tree
mason canon --ext .stone --files --tree

# Find files matching a substring (case-insensitive)
mason canon --find liturgy --files

# Emit machine-readable JSON summary (can be queried with cantor)
mason canon --json

# Built-in in-memory showcase
mason --demo
```

Options: `--ext <suffix>`, `-f`/`--find <substr>`, `--files`/`--by-file`, `--tree`, `--sort <code|files|total|name>`, `--json`, `--demo`, `-h`/`--help`.

---

## Architecture

Every tool in the suite follows the same Stone architectural pattern:
1. **Pure `@sanctuary` Core**: All parsing, matching, aggregation, line classification, sorting, and rendering logic lives inside `@sanctuary` functions with zero I/O and zero FFI.
2. **Explicit Capabilities (`needs { Fs }`)**: Filesystem traversal (`Fs.exists`, `Fs.is_dir`, `Fs.is_file`, `Fs.list_dir`, `Fs.read_text`) is isolated to thin effectful functions.
3. **Deterministic Zero-Disk Tests (`entrust { MemFs }`)**: Every tool's filesystem workflows are tested end-to-end against Stone's in-memory `MemFs` steward alongside 64-trial `Tape` property tests.
4. **Demonstratio Verification**: Loop invariants, `requires`/`ensures` contracts, division-by-zero checks, and bounds checks are checked statically at compile time with zero disproven obligations.
