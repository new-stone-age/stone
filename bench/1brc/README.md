# Stone 0.2.0 — One Billion Row Challenge (`bench/1brc/`)

A **100% pure-Stone (zero-C runtime)**, 16-thread, zero-GC implementation of Gunnar Morling's official [One Billion Row Challenge (1BRC)](https://github.com/gunnarmorling/1brc) (`1,000,000,000` rows, 413 UTF-8 weather stations, `13.80 GB` input) in [stone_1brc.stone](stone_1brc.stone).

## Live Build & Binary Verification (Current Stone 0.2.0 Tree)

Verified directly on the current Stone 0.2.0 self-hosted compiler (`./bootstrap/bin/stone`, Linux `x86_64`):

| Check | Command | Live Result |
|---|---|---|
| Static check & proofs | `./bootstrap/bin/stone --json check --no-cache --prove bench/1brc/stone_1brc.stone` | `ok: true` (`6` proven / `6` elidable, `3` guarded, `0` disproven) |
| Unit & SIMD tests | `./bootstrap/bin/stone test bench/1brc/stone_1brc.stone` | **`4/4` passed** (`0` failed) |
| Release binary (`--release`) | `./bootstrap/bin/stone build --release bench/1brc/stone_1brc.stone -o /tmp/stone_1brc` | **`466,784` bytes** unstripped (`455.8 KiB`) · **`430,144` bytes** stripped (`420.1 KiB`) |
| Release binary (`--release --no-cycle-gc`) | `./bootstrap/bin/stone build --release --no-cycle-gc bench/1brc/stone_1brc.stone -o /tmp/stone_1brc` | **`466,784` bytes** unstripped (`455.8 KiB`) · **`430,144` bytes** stripped (`420.1 KiB`) |

> **Binary size note:** Earlier Stone 0.2.0 notes reported a `361 KiB` stripped binary before subsequent pure-Stone runtime hardening (strict RFC 8259 JSON, UTF-8 validation, crypto/TLS checks, and sanitizer/driver updates) expanded the statically linked pure-Stone runtime; the current live stripped size is **`430,144` bytes (`420.1 KiB`)**.

## 1-Billion-Row Head-to-Head Benchmark Log (5 Runs, 16 Threads)

The table below records the 5-run head-to-head benchmark session conducted on the pure-Stone zero-C runtime against locally compiled C++20, Rust, and DuckDB baselines on the same host and `tmpfs` dataset.

- **Host:** AMD Ryzen 7 2700X (8 cores / 16 threads, 62.7 GiB RAM), Linux `x86_64`, `tmpfs` RAM-backed dataset
- **Dataset:** `1,000,000,000` rows (`13,795,330,832` bytes = `13.80 GB`), all 413 canonical UTF-8 weather stations (generated via the upstream 1BRC generator; not checked into git)
- **Stone flags:** `./bootstrap/bin/stone build --release --no-cycle-gc bench/1brc/stone_1brc.stone -o stone_1brc` (LLVM 23 `-O3`, full LTO; runtime cycle-GC disabled natively in `@main`)
- **Rival baseline provenance (transparency note):** This repository intentionally ships **only** the pure-Stone implementation (`stone_1brc.stone`) and contains **no** C++, Rust, or DuckDB rival source/harness files. The C++20 (`clang++ 23 -O3 -march=native -flto`), Rust (`rustc -O3 -C target-cpu=native -C lto=fat`), and DuckDB `2.0.1` (`SET threads=16`) numbers below come from out-of-tree local comparison harnesses executed on the exact same machine and `tmpfs` file during the evaluation run.
- **Output verification:** Exact byte-for-byte match across all 5 runs and all engines (`10,664` bytes, SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`, canonical half-toward-`+∞` rounding, UTF-8 lexicographic sort).

| Rank | Engine | Median (5 runs) | Min | Throughput | User CPU | Peak RSS | Stripped Binary Size |
|---:|---|---:|---:|---:|---:|---:|---:|
| **#1** | **`stone_1brc` (Stone 0.2.0, pure-Stone zero-C runtime, AVX2)** | **`1.01 s`** | **`1.00 s`** | **`13.66 GB/s`** (`990M rows/s`) | **`12.95 s`** | **`2,986 MB`** | **`420.1 KiB`** *(live: `430,144 B`; session build was `361 KiB`)* |
| **#2** | **C++20 (`clang++ 23 -O3 -march=native -flto` + `MADV_DONTNEED` parity)** | `1.166 s` | `1.130 s` | `11.83 GB/s` (`857.5M rows/s`) | `15.64 s` | `12,091 MB` | `39 KiB` |
| **#3** | **Rust (`rustc -O3 target-cpu=native lto=fat` + `MADV_DONTNEED` parity)** | `1.526 s` | `1.256 s` | `9.04 GB/s` (`655.2M rows/s`) | `15.65 s` | `12,770 MB` | `2.24 MB` |
| **#4** | **C++20 (original AVX2 baseline, no `MADV_DONTNEED`)** | `1.787 s` | `1.758 s` | `7.72 GB/s` (`559.6M rows/s`) | `15.16 s` | `13,161 MB` | `39 KiB` |
| **#5** | **Rust (original AVX2 baseline, no `MADV_DONTNEED`)** | `1.799 s` | `1.783 s` | `7.67 GB/s` (`555.8M rows/s`) | `15.69 s` | `13,160 MB` | `2.24 MB` |
| **#6** | **DuckDB `2.0.1` (`SET threads=16`, streaming reader)** | `12.789 s` *(12.494 s query)* | `12.588 s` | `1.08 GB/s` (`78.2M rows/s`) | — | `1,591 MB` | — |

### Key Comparisons & Peak RSS Methodology Note

- **Wall-clock ratios (evaluation session):** `1.77×` faster than original AVX2 C++20 (`1.787 s` -> `1.01 s`), `1.78×` faster than original AVX2 Rust (`1.799 s` -> `1.01 s`), `1.15×` faster than `MADV_DONTNEED`-parity C++20 (`1.166 s` -> `1.01 s`), `1.51×` faster than parity Rust (`1.526 s` -> `1.01 s`), and `12.7×` faster than DuckDB `2.0.1` (`12.789 s` -> `1.01 s`).
- **Peak RSS explanation (`2,986 MB` vs `~12–13 GB` vs DuckDB `1,591 MB`):** `stone_1brc` divides each worker's mmap slice into `<= 200 MB` sub-blocks and calls `madvise(MADV_DONTNEED)` immediately after each sub-block (`16 threads × ~200 MB ≈ 3.2 GB` peak resident working set -> `2,986 MB` median Peak RSS, `4.4×` lower than un-advised `mmap` at `13,161 MB`). The C++20 and Rust `MADV_DONTNEED`-parity baselines released pages at coarse per-thread / end-of-chunk granularity (eliminating single-threaded exit PTE teardown while keeping Peak RSS at `12,091 MB` / `12,770 MB`). DuckDB streams from disk/page cache without `mmap`-ing the full 13.8 GB file (`1,591 MB` Peak RSS).
- **Binary size comparison:** Current stripped `stone_1brc` (`420.1 KiB` / `430,144 B`) is `~5.5×` smaller than the stripped Rust binary (`2.24 MB`), and larger than the minimal C++20 binary (`39 KiB`) because Stone statically links its pure-Stone runtime.

## Architecture Highlights ([stone_1brc.stone](stone_1brc.stone))

1. **Zero-copy `mmap` + `madvise(MADV_SEQUENTIAL)` + parallel per-subblock `madvise(MADV_DONTNEED)`** via `Fs.read_bytes` and direct `extern "C"` FFI — tears down Linux PTEs in parallel across all 16 cores (cutting process exit from `~670 ms` to `~2 ms`) and reduces peak RSS by `4.4×` compared to un-advised `mmap` (`2,986 MB` vs `13,161 MB`).
2. **Portable 32-byte SIMD intrinsics (`Bytes.simd_eq_mask_32`, `Bytes.simd_eq_bytes_32`, `Bytes.copy_32`) + inline little-endian loads** lowered directly to portable LLVM `<32 x i8>` IR (native AVX2 `vpcmpeqb` + `vpmovmskb` + `tzcnt`), with Stone TBAA (`!tbaa !3` headers vs `!tbaa !4` payloads) and static tag elision eliminating runtime calls, tag checks, and hot table/buffer bounds checks.
3. **Zero-masking 2-word key hash (`read_u32_le(koff) ^ (read_u32_le(koff + klen - 3) << 17)`)** — LLVM extracts the first `u32` straight from the semicolon-scan `%xmm0` register with zero extra memory load, achieving a `98.5%` first-probe hit rate on 8,192 slots.
4. **L2-resident 8,192-slot 16-byte `PodVec<Slot>` (`128 KiB`/thread) + L1-resident contiguous `keybuf` (`13.2 KiB` active = 4 L1 dTLB pages)** — packs `(kboff << 32) | (max_b << 16) | min_b` into one 64-bit `mm_kb` word and fuses biased sum (`+1024`) + count into a single 64-bit `addq` (`<= 200 MB` sub-blocks mathematically guarantee zero overflow).

## Reproduce Locally (Zero Rust, Zero C)

```sh
# 1. Run built-in rounding, UTF-8, dual-cursor AVX2, and overflow tests
./bootstrap/bin/stone test bench/1brc/stone_1brc.stone

# 2. Build the native release binary (430,144 B stripped)
./bootstrap/bin/stone build --release --no-cycle-gc bench/1brc/stone_1brc.stone -o /tmp/stone_1brc
strip /tmp/stone_1brc

# 3. Generate the official 1B-row dataset (via https://github.com/gunnarmorling/1brc)
#    ideally on tmpfs (/dev/shm/measurements.txt), then run:
/usr/bin/time -v /tmp/stone_1brc /dev/shm/measurements.txt > /tmp/stone_1brc.out
sha256sum /tmp/stone_1brc.out
```

`--no-cycle-gc` wires `stone_ll_set_no_cycle_gc(true)` natively into `@main`.
