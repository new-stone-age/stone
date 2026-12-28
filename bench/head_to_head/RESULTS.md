# Stone Head-to-Head Systems Performance Benchmarks

Reproducible head-to-head benchmark suite comparing **Stone native `-O3` binaries** (with **Demonstratio** compile-time static proof check elision and deterministic ownership drops) directly against real system tools on this machine.

## Machine & Environment

| Property | Value |
|---|---|
| **CPU** | AMD Ryzen 7 2700X Eight-Core Processor (16 logical cores) |
| **OS / Arch** | Linux 7.3.5-ogc3.1.fc45.x86_64 (`x86_64`) |
| **RAM** | 62.7 GiB |
| **Methodology** | 1 warmup + 5 timed runs; median wall-clock ms (unwrapped) & true Peak RSS via `/usr/bin/time -f %M`; 100% verified identical stdout checksums |
| **Timestamp (UTC)** | `2026-12-25T04:16:35Z` |

### Detected Tool Versions

| Tool | Status | Version |
|---|---|---|
| `stone` | Installed | `stone 0.1.0 (Lapis Angularis)` |
| `grep` | Installed | `grep (GNU grep) 3.12` |
| `rg` | Not installed | — |
| `jq` | Installed | `jq-1.8.2` |
| `python3` | Installed | `Python 3.13.11` |
| `node` | Installed | `v26.15.1` |
| `gcc` | Installed | `gcc (GCC) 16.2.1 20261029 (Red Hat 16.2.1-3)` |
| `sqlite3` | Installed | `3.51.0 2025-11-04 19:38:17 fb2c931ae597f8d00a37574ff67aeed3eced4e5547f9120744ae4bfa8e74527b (64-bit)` |

## Stone Native Release Builds & Demonstratio Static Proofs

| Program | Compile Time (`--release`) | Binary Size | Demonstratio Elided Checks | Static Proofs | `det_drops` | `gc_sweeps` |
|---|---:|---:|---:|---:|---:|---:|
| `stone_search.stone` | 981.8 ms | 66.0 KB | **12/12** (100%) | 17 proven, 0 disproven | 7 | **0** |
| `stone_json.stone` | 1014.8 ms | 70.0 KB | **55/55** (100%) | 73 proven, 0 disproven | 7 | **0** |
| `stone_compute.stone` | 854.3 ms | 57.0 KB | **14/14** (100%) | 38 proven, 0 disproven | 13 | **0** |
| `stone_kv.stone` | 923.1 ms | 57.0 KB | **5/6** (83%) | 16 proven, 0 disproven | 50007 | **0** |

## Executive Head-to-Head Summary

| Benchmark | Engine | Median Time (ms) | Stone Speedup | Peak RSS (MB) | Verified Output |
|---|---|---:|---:|---:|---|
| Substring & Line-Count Search (15 MB Corpus) | **Stone -O3 (BMH)** | **4.56** | **1.00× (baseline)** | 16.85 | MATCH |
| Substring & Line-Count Search (15 MB Corpus) | GNU grep -c | 8.87 | **1.95× faster** | 2.89 | MATCH |
| Substring & Line-Count Search (15 MB Corpus) | Python 3 | 86.76 | **19.03× faster** | 9.36 | MATCH |
| Substring & Line-Count Search (15 MB Corpus) | Node.js V8 | 140.33 | **30.77× faster** | 96.10 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | **Stone -O3 (Streaming)** | **10.91** | **1.00× (baseline)** | 8.19 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | Node.js JSON.parse | 90.56 | **8.30× faster** | 67.02 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | Python 3 json | 114.09 | **10.46× faster** | 10.81 | MATCH |
| Structured JSON-Lines Parse & Aggregation (30,000 Records) | jq -r -s | 849.52 | **77.87× faster** | 32.25 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | **Stone -O3 (@sanctuary)** | **14.97** | **1.00× (baseline)** | 2.91 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | C (gcc -O3 -march=native) | 53.31 | **3.56× faster** | 2.37 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | Node.js V8 JIT | 232.02 | **15.50× faster** | 60.91 | MATCH |
| Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36)) | Python 3 | 2250.23 | **150.32× faster** | 10.50 | MATCH |
| Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops) | **Stone -O3 (SipHash-1-3 Map)** | **10.07** | **1.00× (baseline)** | 5.52 | MATCH |
| Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops) | Python 3 dict | 64.14 | **6.37× faster** | 16.68 | MATCH |
| Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops) | Python 3 sqlite3 (:memory:) | 184.71 | **18.34× faster** | 19.65 | MATCH |

## Detailed Benchmark Breakdowns

### 1. Substring & Line-Count Search (15 MB Corpus)

- **Workload**: 15.0 MB text log (201,743 lines), pattern `CATHEDRAL_FAULT`
- **Verified Output (100% identical across all engines)**: `10618`
- **Stone Runtime Memory (`STONE_MEM_STATS=1`)**: `det_drops=7`, `gc_sweeps=0`, `peak_live_bytes=15,729,239`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone Speedup | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (BMH)** | 4.56 | 4.35 | 6.21 | **1.00×** | 16.85 |
| GNU grep -c | 8.87 | 8.75 | 9.05 | **1.95×** | 2.89 |
| Python 3 | 86.76 | 80.69 | 88.82 | **19.03×** | 9.36 |
| Node.js V8 | 140.33 | 136.66 | 147.77 | **30.77×** | 96.10 |

### 2. Structured JSON-Lines Parse & Aggregation (30,000 Records)

- **Workload**: 30,000 JSONL records (3.07 MB), 5-field filtered aggregation
- **Verified Output (100% identical across all engines)**: `records=30000 active=20000 net_sum=91940500 eu_sum=22989500 checksum=670926380`
- **Stone Runtime Memory (`STONE_MEM_STATS=1`)**: `det_drops=7`, `gc_sweeps=0`, `peak_live_bytes=6,444,180`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone Speedup | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (Streaming)** | 10.91 | 10.24 | 17.87 | **1.00×** | 8.19 |
| Node.js JSON.parse | 90.56 | 89.50 | 96.54 | **8.30×** | 67.02 |
| Python 3 json | 114.09 | 111.66 | 121.49 | **10.46×** | 10.81 |
| jq -r -s | 849.52 | 822.80 | 864.99 | **77.87×** | 32.25 |

### 3. Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36))

- **Workload**: Sieve(1,000,000) + 96x96 dense i64 MatMul + recursive fib(36)
- **Verified Output (100% identical across all engines)**: `primes=78498 prime_sum=37550402023 mat_chk=7472031030 fib=14930352`
- **Stone Runtime Memory (`STONE_MEM_STATS=1`)**: `det_drops=13`, `gc_sweeps=0`, `peak_live_bytes=1,000,582`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone Speedup | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (@sanctuary)** | 14.97 | 10.61 | 17.75 | **1.00×** | 2.91 |
| C (gcc -O3 -march=native) | 53.31 | 53.26 | 60.75 | **3.56×** | 2.37 |
| Node.js V8 JIT | 232.02 | 218.26 | 235.05 | **15.50×** | 60.91 |
| Python 3 | 2250.23 | 2222.38 | 2266.11 | **150.32×** | 10.50 |

### 4. Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops)

- **Workload**: 50,000 inserts + 50,000 random lookups + filtered sum
- **Verified Output (100% identical across all engines)**: `inserted=50000 lookups=50000 total_sum=249975000 filtered_count=8335 filtered_sum=62512500`
- **Stone Runtime Memory (`STONE_MEM_STATS=1`)**: `det_drops=50007`, `gc_sweeps=0`, `peak_live_bytes=4,194,872`

| Engine | Median (ms) | Min (ms) | Max (ms) | Stone Speedup | Peak RSS (MB) |
|---|---:|---:|---:|---:|---:|
| **Stone -O3 (SipHash-1-3 Map)** | 10.07 | 9.75 | 16.75 | **1.00×** | 5.52 |
| Python 3 dict | 64.14 | 63.61 | 73.33 | **6.37×** | 16.68 |
| Python 3 sqlite3 (:memory:) | 184.71 | 174.61 | 188.97 | **18.34×** | 19.65 |

## Reproduce Locally

```bash
python3 bench/head_to_head/run_benchmarks.py
```
