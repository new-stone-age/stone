# Stone Head-to-Head Systems Performance Benchmarks

Reproducible head-to-head benchmark suite comparing **Stone native `-O3` binaries** (with **Demonstratio** compile-time static proof check elision and deterministic ownership drops) directly against real system tools on this machine.

## Machine & Environment

| Property | Value |
|---|---|
| **CPU** | AMD Ryzen 7 2700X Eight-Core Processor (16 logical cores) |
| **OS / Arch** | Linux 7.3.5-ogc3.1.fc45.x86_64 (`x86_64`) |
| **RAM** | 62.7 GiB |
| **Methodology** | 1 warmup + 5 timed runs; median wall-clock ms (unwrapped) & true Peak RSS via `/usr/bin/time -f %M`; 100% verified identical stdout checksums |
| **Timestamp (UTC)** | `2026-12-30T17:33:03Z` |

### Detected Tool Versions

| Tool | Status | Version |
|---|---|---|
| `stone` | Installed | `stone 0.2.0 (self-hosted pure-Stone LLVM 23 compiler)` |
| `grep` | Installed | `grep (GNU grep) 3.12` |
| `rg` | Not installed | — |
| `jq` | Installed | `jq-1.8.2` |
| `python3` | Installed | `Python 3.13.11` |
| `node` | Installed | `v26.15.1` |
| `gcc` | Installed | `gcc (GCC) 16.2.1 20261029 (Red Hat 16.2.1-3)` |
| `clang` | Installed | `Homebrew clang version 23.1.8` |
| `sqlite3` | Installed | `3.51.0 2025-11-04 19:38:17 fb2c931ae597f8d00a37574ff67aeed3eced4e5547f9120744ae4bfa8e74527b (64-bit)` |

## Stone Native Release Builds & Demonstratio Static Proofs

| Program | Compile Time (`--release`) | Binary Size (Unstripped / Stripped) | Demonstratio Elided Checks | Static Proofs |
|---|---:|---:|---:|---:|
| `stone_search.stone` | 9317.0 ms | 431.7 KiB / 395.5 KiB | **0/2** (0%) | 0 proven, 2 guarded, 0 disproven |
| `stone_json.stone` | 9549.8 ms | 435.8 KiB / 399.7 KiB | **3/3** (100%) | 3 proven, 0 guarded, 0 disproven |
| `stone_compute.stone` | 9205.8 ms | 431.5 KiB / 395.5 KiB | **6/6** (100%) | 6 proven, 0 guarded, 0 disproven |
| `stone_kv.stone` | 9144.0 ms | 431.5 KiB / 395.5 KiB | **5/5** (100%) | 5 proven, 0 guarded, 0 disproven |

## Executive Head-to-Head Summary

| Benchmark | Engine | Median Time (ms) | Stone vs Rival | Peak RSS (MB) | Verified Output |
|---|---|---:|---:|---:|---|
| Substring & Line-Count Search (15 MB Corpus) | **Stone -O3 (SIMD)** | **6.34** | **1.00× (baseline)** | 2.41 | MATCH |
| Substring & Line-Count Search (15 MB Corpus) | GNU grep -c | 9.90 | **Stone 1.56× faster** | 2.89 | MATCH |
| Substring & Line-Count Search (15 MB Corpus) | Python 3 | 94.38 | **Stone 14.89× faster** | 9.59 | MATCH |
| Substring & Line-Count Search (15 MB Corpus) | Node.js V8 | 138.25 | **Stone 21.81× faster** | 93.24 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | **Stone -O3 (Streaming)** | **14.95** | **1.00× (baseline)** | 8.22 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | Node.js JSON.parse | 100.19 | **Stone 6.70× faster** | 67.39 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | Python 3 json | 121.10 | **Stone 8.10× faster** | 10.89 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | jq -r -s | 880.08 | **Stone 58.87× faster** | 32.19 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | **Stone -O3 (@sanctuary)** | **64.07** | **1.00× (baseline)** | 2.97 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | C (gcc -O3 -march=native) | 31.31 | Rival **2.05× faster** (Stone 0.49×) | 2.54 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | C (clang -O3 -march=native) | 57.20 | Rival **1.12× faster** (Stone 0.89×) | 2.41 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | Node.js V8 JIT | 239.03 | **Stone 3.73× faster** | 60.70 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | Python 3 | 2407.89 | **Stone 37.58× faster** | 10.44 | MATCH |
| Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops) | **Stone -O3 (SipHash-1-3 Map)** | **16.94** | **1.00× (baseline)** | 5.49 | MATCH |
| Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops) | Python 3 dict | 69.27 | **Stone 4.09× faster** | 16.43 | MATCH |
| Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops) | Python 3 sqlite3 (:memory:) | 191.86 | **Stone 11.33× faster** | 19.68 | MATCH |

## Detailed Benchmark Breakdowns

### 1. Substring & Line-Count Search (15 MB Corpus)

- **Workload**: 15.0 MB text log (201,743 lines), pattern `CATHEDRAL_FAULT`
- **Verified Output (100% identical across all engines)**: `10618`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone vs Rival | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (SIMD)** | 6.34 | 5.07 | 7.64 | **1.00×** | 2.41 |
| GNU grep -c | 9.90 | 9.19 | 14.20 | **Stone 1.56×** | 2.89 |
| Python 3 | 94.38 | 92.32 | 98.54 | **Stone 14.89×** | 9.59 |
| Node.js V8 | 138.25 | 133.52 | 152.65 | **Stone 21.81×** | 93.24 |

### 2. Structured JSON-Lines Parse & Aggregation (30,000 Records)

- **Workload**: 30,000 JSONL records (3.07 MB), 5-field filtered aggregation
- **Verified Output (100% identical across all engines)**: `records=30000 active=20000 net_sum=91940500 eu_sum=22989500 checksum=670926380`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone vs Rival | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (Streaming)** | 14.95 | 13.65 | 18.73 | **1.00×** | 8.22 |
| Node.js JSON.parse | 100.19 | 87.41 | 104.28 | **Stone 6.70×** | 67.39 |
| Python 3 json | 121.10 | 118.51 | 124.05 | **Stone 8.10×** | 10.89 |
| jq -r -s | 880.08 | 858.32 | 926.19 | **Stone 58.87×** | 32.19 |

### 3. Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36))

- **Workload**: Sieve(1,000,000) + 96x96 dense i64 MatMul + recursive fib(36)
- **Verified Output (100% identical across all engines)**: `primes=78498 prime_sum=37550402023 mat_chk=7472031030 fib=14930352`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone vs Rival | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (@sanctuary)** | 64.07 | 60.07 | 64.99 | **1.00×** | 2.97 |
| C (gcc -O3 -march=native) | 31.31 | 27.63 | 39.61 | Rival **2.05×** (0.49×) | 2.54 |
| C (clang -O3 -march=native) | 57.20 | 55.50 | 70.70 | Rival **1.12×** (0.89×) | 2.41 |
| Node.js V8 JIT | 239.03 | 226.80 | 295.50 | **Stone 3.73×** | 60.70 |
| Python 3 | 2407.89 | 2347.22 | 2478.95 | **Stone 37.58×** | 10.44 |

### 4. Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops)

- **Workload**: 50,000 inserts + 50,000 random lookups + filtered sum
- **Verified Output (100% identical across all engines)**: `inserted=50000 lookups=50000 total_sum=249975000 filtered_count=8335 filtered_sum=62512500`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone vs Rival | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (SipHash-1-3 Map)** | 16.94 | 15.77 | 22.16 | **1.00×** | 5.49 |
| Python 3 dict | 69.27 | 67.39 | 73.90 | **Stone 4.09×** | 16.43 |
| Python 3 sqlite3 (:memory:) | 191.86 | 187.81 | 210.92 | **Stone 11.33×** | 19.68 |

## Fairness & Methodology Notes

- **No C handicaps:** The C compute kernel (`c_compute.c`) uses plain `static int64_t fib(int64_t n)` with zero `__attribute__((noinline))` or artificial compiler barriers, compiled at both `gcc -O3 -march=native` and `clang -O3 -march=native` against `./bootstrap/bin/stone build --release` (LLVM 23 `-O3`).
- **Workload nuance (Benchmark 2 — JSON-Lines):** `stone_json.stone` implements a schema-specialized single-pass streaming byte scanner that extracts the 6 target fields without materializing full DOM objects, whereas `Node.js JSON.parse`, `Python 3 json`, and `jq` construct full dynamic JSON values per record.
- **Workload nuance (Benchmark 1 — Substring Search):** `stone_search.stone` streams the 15 MB file in L2-resident 128 KiB chunks and runs a pure-Stone `@sanctuary` 32-byte SIMD two-byte pre-filter (`Bytes.simd_eq_mask_32` + `trailing_zeros`), matching `GNU grep -c`'s single-threaded streaming architecture and low memory footprint.
- **Honest reporting:** Every result above is measured live by `run_benchmarks.py` with identical verified stdout checksums across all engines; where a rival outperforms Stone, the ratio is reported directly.

## Reproduce Locally

```bash
python3 bench/head_to_head/run_benchmarks.py
```
