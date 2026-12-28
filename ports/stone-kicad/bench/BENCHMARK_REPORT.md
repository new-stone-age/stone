# Stone-KiCad 3-Way Benchmark & Oracle Parity Scorecard

**Host:** `16` cores · `Linux x86_64` · `Homebrew clang version 23.1.8` · **Corpus:** KiCad 10 (`T1` 500 segs, `T2` 15k segs, `T3` 100k segs / 13.36 MB, `T4` 20 sheets / 1316 pins)
**External Engines:** `kicad-cli`: `/home/bazzite/.t3/userdata/providers/antigravity/ac0a3dfd6dddb20962cecff6ee5fe65e19d3923be20e52c5ab52ff877f7e4c32/antigravity-acp/brain/f20c28cd-6b5b-495e-a981-c73772180501/scratch/ext-bench/kicad-cli-wrapper.sh` · `kicad-blood`: `/home/bazzite/.t3/userdata/providers/antigravity/ac0a3dfd6dddb20962cecff6ee5fe65e19d3923be20e52c5ab52ff877f7e4c32/antigravity-acp/brain/f20c28cd-6b5b-495e-a981-c73772180501/scratch/ext-bench/kicad-blood/build/blood-kicad-cli`

## 1. Cold CLI Wall-Clock (ms, median of 7 runs after 2 warmups)

| Workload | `stone-kicad` (1T) | `stone-kicad` (16T) | `stone-kicad` (`--no-cycle-gc` 16T) | `cpp-kicad-ref` (1T) | `cpp-kicad-ref` (16T) | `kicad-cli` | `kicad-blood` |
|---|---:|---:|---:|---:|---:|---:|---:|
| **VERSION_STARTUP** | 1.39 ms | 1.39 ms | 1.31 ms | ERR | ERR | 263.06 ms | 2.18 ms |
| **T1_DRC** | 2.63 ms | 4.05 ms | 3.96 ms | 4.12 ms | 5.27 ms | 888.19 ms | 10.75 ms |
| **T2_DRC** | 27.32 ms | 24.94 ms | 23.91 ms | 35.44 ms | 30.19 ms | 1699.97 ms | 94.52 ms |
| **T3_DRC** | 174.88 ms | 131.71 ms | 122.39 ms | 192.22 ms | 165.43 ms | 5896.46 ms | 567.06 ms |
| **T4_ERC** | 75.76 ms | 75.76 ms | 71.86 ms | 15.38 ms | 15.38 ms | 1192.81 ms | 67.78 ms |

## 2. Warm Engine Throughput (T3 100k Segments + T4 ERC + T2 Exports)

| Metric | `stone-kicad` | `stone-kicad` (`--no-cycle-gc`) | `cpp-kicad-ref` (`-O3`) |
|---|---:|---:|---:|
| **T3 Parse Throughput (MB/s)** | 136.80 MB/s | 141.40 MB/s | 106.69 MB/s |
| **T3 Parse Latency (ms)** | 97.62 ms | 94.50 ms | 125.20 ms |
| **T3 DRC 1-Thread (ms)** | 57.91 ms | 54.46 ms | 50.72 ms |
| **T3 DRC 16-Thread (ms)** | 17.12 ms | 18.55 ms | 20.37 ms |

### T2 Manufacturing Exports (15,000 Segments — median of 5 runs)

| Export | `stone-kicad` | `stone-kicad` (`--no-cycle-gc`) | `cpp-kicad-ref` (`-O3`) | `kicad-cli` | `kicad-blood` |
|---|---:|---:|---:|---:|---:|
| **T2 Gerber Export (ms)** | 31.03 ms | 27.18 ms | 30.38 ms | 972.04 ms | 183.16 ms |
| **T2 Excellon Drill Export (ms)** | 20.50 ms | 18.88 ms | 25.69 ms | 758.55 ms | 56.29 ms |
| **T2 SVG 1.1 Export (ms)** | 54.49 ms | 51.27 ms | 49.26 ms | 874.13 ms | 39.55 ms |

## 3. Interactive Tail Latency (1,000 Incremental Edits — µs)

| Engine / Mode | Parse (ms) | P50 (µs) | P99 (µs) | P99.9 (µs) | Max (µs) |
|---|---:|---:|---:|---:|---:|
| **`stone-kicad` CLI `bench-edits` (T3)** | 98.42 | 1342.764 | 1772.141 | 7968.927 | 8959.872 |
| **`stone-kicad --no-cycle-gc` CLI `bench-edits` (T3)** | 116.92 | 1415.352 | 1923.739 | 8179.869 | 9611.562 |
| **`cpp-kicad-ref` CLI `bench-edits` (T3)** | 116.72 | 1317.025 | 1873.033 | 7533.610 | 8292.393 |
| **`libstone_kicad.so` `dlopen` C-ABI host (16-neighbor)** | — | 0.151 | 0.220 | 0.291 | 0.401 |

## 4 & 5. Peak Memory RSS (T3 100k Segs) & Artifact Footprint

| Binary / Library | T3 Peak RSS (1T) | T3 Peak RSS (16T) | Stripped Size | `ldd` Shared Libs |
|---|---:|---:|---:|---:|
| **`stone-kicad`** | 46.07 MB | 46.62 MB | 1219.4 KB (1,248,640 B) | 3 |
| **`stone-kicad` (`--no-cycle-gc`)** | 46.59 MB | 46.74 MB | 1211.4 KB (1,240,440 B) | 3 |
| **`libstone_kicad.so`** | — | — | 344.2 KB (352,440 B) | 3 |
| **`cpp-kicad-ref` (`-O3`)** | 141.98 MB | 142.00 MB | 263.3 KB (269,584 B) | 5 |
| **`blood-kicad-cli` (KiCad Blood)** | 285.97 MB | 285.97 MB | 30770.1 KB (31,508,632 B) | 3 |
| **`libkicad_blood.so` (KiCad Blood FFI)** | — | — | 45960.6 KB (47,063,680 B) | 3 |
| **`kicad-cli` (Upstream KiCad 10)** | 784.64 MB | 784.64 MB | Flatpak bundle | — |

## 6. Build Ergonomics

| Build Task | Wall-Clock (s) | Status |
|---|---:|---|
| **`stone build --release` (clean)** | 22.65 s | OK |
| **`stone build --release --incremental` (1-file edit)** | 19.58 s | OK |
| **`stone build --release --emit shared` (`libstone_kicad.so`)** | 6.47 s | OK |
| **`clang++ -std=c++20 -O3 -march=native` (`cpp_kicad_ref`)** | 9.93 s | OK |

## 7. Formal Safety & Fuzzing Ledger (Stone-Unique Differentiator)

| Guarantee | `stone-kicad` | `cpp-kicad-ref` |
|---|---|---|
| **`Demonstratio` Static Proofs / Elidable Checks** | 33 proven / 21 elidable (0 disproven) | N/A (unchecked C++) |
| **`@sanctuary` Pure Effect-Isolated Functions** | 118 / 136 (86.8%) | N/A (ambient IO/UB) |
| **`verify --all` Exhaustive BFS Models** | 4 verified (0 violated), 872 states | N/A |
| **Malformed `.kicad_pcb` Fuzz Survival (100 inputs)** | 100/100 survived (0 crashes) | 100/100 survived (0 crashes) |

## Oracle Parity Verification Ledger

| Check | Status | Details |
|---|---|---|
| **drc_t1_small** | **PASS** | expected=7, stone(1T/16T)=7/7 (rc=5/5), cpp(1T/16T)=7/7 (rc=5/5) |
| **drc_t2_medium** | **PASS** | expected=16, stone(1T/16T)=16/16 (rc=5/5), cpp(1T/16T)=16/16 (rc=5/5) |
| **drc_t3_large** | **PASS** | expected=25, stone(1T/16T)=25/25 (rc=5/5), cpp(1T/16T)=25/25 (rc=5/5) |
| **erc_t4_hierarchical** | **PASS** | expected=8, stone=8 (rc=5), cpp=8 (rc=5) |
| **pcb_fmt_cpp** | **PASS** | byte-identical unmodified roundtrip |
| **pcb_save_edit_cpp** | **PASS** | selective span diff: -1/+1 line(s) |
| **export_gerbers_cpp** | **PASS** | 3 valid RS-274X .gbr files |
| **export_drill_cpp** | **PASS** | valid Excellon drill (548 bytes) |
| **export_svg_cpp** | **PASS** | valid SVG 1.1 (609 elements, 53517 bytes) |
| **pcb_fmt_stone** | **PASS** | byte-identical unmodified roundtrip |
| **pcb_save_edit_stone** | **PASS** | selective span diff: -1/+1 line(s) |
| **export_gerbers_stone** | **PASS** | 2 valid RS-274X .gbr files |
| **export_drill_stone** | **PASS** | valid Excellon drill (469 bytes) |
| **export_svg_stone** | **PASS** | valid SVG 1.1 (622 elements, 51633 bytes) |
| **fuzz_100_cpp** | **PASS** | 100/100 survived, 0 crashes |
| **fuzz_100_stone** | **PASS** | 100/100 survived, 0 crashes |

**Overall Oracle Parity:** `PASS (100%)`
