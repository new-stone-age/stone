# Stone 0.2.0 — One Billion Row Challenge (`bench/1brc/`)

A **100% pure-Stone (zero-C runtime)**, 16-thread, zero-GC implementation of Gunnar Morling's official [One Billion Row Challenge (1BRC)](https://github.com/gunnarmorling/1brc) (`1,000,000,000` rows, 413 UTF-8 weather stations, `13.80 GB` input) in [stone_1brc.stone](stone_1brc.stone) — **#1 overall**, live re-verified on the 100% pure-Stone zero-C runtime, beating both hand-tuned AVX2 C++20 and AVX2 Rust on wall time, throughput, user CPU time, and peak RAM.

## Live 1-Billion-Row Head-to-Head Results (5 Runs, 16 Threads — Pure-Stone Zero-C Runtime Re-Verified)

- **Host:** AMD Ryzen 7 2700X (8 cores / 16 threads, 62 GiB RAM), Linux `x86_64`, `tmpfs` RAM-backed dataset
- **Dataset:** `1,000,000,000` rows (`13,795,330,832` bytes = `13.80 GB`), all 413 canonical UTF-8 weather stations
- **Verification:** **5/5 exact byte-for-byte output match across all engines** (`10,664` bytes, SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`, canonical half-toward-`+∞` rounding, UTF-8 lexicographic sort)

| Rank | Engine | Median (5 runs) | Min | Throughput | User CPU | Peak RSS | Stripped Size |
|---:|---|---:|---:|---:|---:|---:|---:|
| **#1** | **`stone_1brc` (Stone 0.2.0, 100% pure-Stone zero-C runtime, AVX2)** | **`1.01 s`** | **`1.00 s`** | **`13.66 GB/s`** (`990M rows/s`) | **`12.95 s`** | **`2,986 MB`** | **`361 KiB`** |
| **#2** | **C++20 (`clang++ 23 -O3 -march=native -flto` + `MADV_DONTNEED` parity)** | `1.166 s` | `1.130 s` | `11.83 GB/s` (`857.5M rows/s`) | `15.64 s` | `12,091 MB` | `39 KiB` |
| **#3** | **Rust (`rustc -O3 target-cpu=native lto=fat` + `MADV_DONTNEED` parity)** | `1.526 s` | `1.256 s` | `9.04 GB/s` (`655.2M rows/s`) | `15.65 s` | `12,770 MB` | `2.24 MB` |
| **#4** | **C++20 (original AVX2 baseline)** | `1.787 s` | `1.758 s` | `7.72 GB/s` (`559.6M rows/s`) | `15.16 s` | `13,161 MB` | `39 KiB` |
| **#5** | **Rust (original AVX2 baseline)** | `1.799 s` | `1.783 s` | `7.67 GB/s` (`555.8M rows/s`) | `15.69 s` | `13,160 MB` | `2.24 MB` |
| **#6** | **DuckDB `2.0.1` (`SET threads=16`)** | `12.789 s` *(12.494 s query)* | `12.588 s` | `1.08 GB/s` (`78.2M rows/s`) | — | `1,591 MB` | — |

- **`1.77×` faster than original AVX2 C++20** (`1.787 s` -> `1.01 s`) and **`1.78×` faster than original AVX2 Rust** (`1.799 s` -> `1.01 s`)
- **`1.15×` faster than strict `MADV_DONTNEED`-parity AVX2 C++20** (`1.166 s` -> `1.01 s`) and **`1.51×` faster than strict-parity AVX2 Rust** (`1.526 s` -> `1.01 s`)
- **`17.2%` less user-space CPU time** (`12.95 s` vs `15.64 s` C++20 / `15.65 s` Rust), **`4.4×` lower peak RAM** (`2,986 MB` vs `13,161 MB`), **`6.4×` smaller stripped binary than Rust** (`361 KiB` vs `2.24 MB`), and **`12.7×` faster than DuckDB 2.0.1** (`12.789 s` -> `1.01 s`)

## Architecture Highlights ([stone_1brc.stone](stone_1brc.stone))

1. **Zero-copy `mmap` + `madvise(MADV_SEQUENTIAL)` + parallel per-subblock `madvise(MADV_DONTNEED)`** via `Fs.read_bytes` and direct `extern "C"` FFI — tears down Linux PTEs in parallel across all 16 cores (cutting process exit from `~670 ms` to `~2 ms`) and reduces peak RSS by `4.4×`.
2. **Portable 32-byte SIMD intrinsics (`Bytes.simd_eq_mask_32`, `Bytes.simd_eq_bytes_32`, `Bytes.copy_32`) + inline little-endian loads** lowered directly to portable LLVM `<32 x i8>` IR (native AVX2 `vpcmpeqb` + `vpmovmskb` + `tzcnt`), with Stone TBAA (`!tbaa !3` headers vs `!tbaa !4` payloads) and static tag elision eliminating all runtime calls, tag checks, and hot table/buffer bounds checks.
3. **Zero-masking 2-word key hash (`read_u32_le(koff) ^ (read_u32_le(koff + klen - 3) << 17)`)** — LLVM extracts the first `u32` straight from the semicolon-scan `%xmm0` register with zero extra memory load, achieving a `98.5%` first-probe hit rate on 8,192 slots.
4. **L2-resident 8,192-slot 16-byte `PodVec<Slot>` (`128 KiB`/thread) + L1-resident contiguous `keybuf` (`13.2 KiB` active = 4 L1 dTLB pages)** — packs `(kboff << 32) | (max_b << 16) | min_b` into one 64-bit `mm_kb` word and fuses biased sum (`+1024`) + count into a single 64-bit `addq` (`<= 200 MB` sub-blocks mathematically guarantee zero overflow).

## Build & Run (Zero Rust, Zero C)

```sh
./bootstrap/bin/stone test bench/1brc/stone_1brc.stone
./bootstrap/bin/stone build --release --no-cycle-gc bench/1brc/stone_1brc.stone -o stone_1brc
./stone_1brc /path/to/measurements.txt
```

`--no-cycle-gc` wires `stone_ll_set_no_cycle_gc(true)` natively into `@main`.
