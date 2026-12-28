# Stone 0.2 Real-World Open-Source Porting Readiness & 3-Way KiCad Benchmark Blueprint

**Date:** 26 December 2026 · **Target:** Stone `0.2.0` (`target/release/stone`)  
**Objective:** Determine whether Stone 0.2 can port a flagship 20k–50k LOC open-source C++ application — specifically **KiCad 10** (following the **KiCad Blood** port) — and define a fair, reproducible **3-Way Benchmark Protocol (Native C++ KiCad 10 vs. KiCad Blood vs. Stone-KiCad)**.

> [!NOTE]
> **Companion Audit:** Compiler soundness, security, and runtime correctness findings across all 6 subsystems are documented in [STONE_SELF_AUDIT.md](STONE_SELF_AUDIT.md). This document focuses specifically on **scale, performance, FFI, ecosystem readiness, candidate selection, and the 3-way benchmark design**.

---

## 1. Landscape Context: Native C++ KiCad 10 vs. KiCad Blood vs. Stone-KiCad

Recent language showcases have moved beyond synthetic micro-benchmarks toward porting substantial real-world C++ engines and benchmarking them head-to-head against upstream:
- **Native C++ KiCad 10** (upstream): Mature, battle-tested C++/wxWidgets EDA suite (`kicad-cli`, `pcbnew`, `eeschema`). Heavy cold-start/shared-library overhead and large memory footprint, with decades of C++ geometry and rule-engine optimization.
- **KiCad Blood**: Experimental port of KiCad's board (**Pcbnew**) and schematic (**Eeschema**) engines from C++ into Blood, capable of opening/saving KiCad 10 `.kicad_pcb` / `.kicad_sch` files and running ERC + DRC, paired with a **Rust/GPUI** desktop editor frontend over C-ABI.
- **Stone-KiCad (`stone-kicad`, planned)**: A clean-room Stone port of the KiCad 10 PCB & schematic engine (`kicad-cli` drop-in CLI + C-ABI `.so` library for a desktop frontend and/or zero-dependency WASM32 WebGL viewer) showcasing not just raw speed and memory efficiency, but **Stone-unique formal guarantees** (`Demonstratio` proven geometry/clearance bounds, `@sanctuary` effect-isolated parsers & DRC/ERC engines, and `verify` BFS model-checked undo/redo & netlist state machines).

### Executive Verdict on Readiness

**Stone 0.2 is NOT yet ready to port a 20k–50k LOC C++ EDA engine and beat Native C++ KiCad 10 / KiCad Blood — but the exact blockers are surgical and well-localized.**

- **What already shines:** Fast frontend (`0.61s` on 9,206 LOC), recursive algebraic enums (`enum SExpr`) in both VM & Native, iterative RC-1 deep AST drop (`50,000` depth with 0 stack overflow), **`793 MB/s`** `Bytes` scanning over auto-`mmap`'d files, keyed O(1) SipHash-1-3 `Map`/`Set`, and working `Demonstratio` + `verify` proofs on a prototype DRC clearance/undo model (`8/8` obligations proven, `2/2` checks elided, `15/15` states verified).
- **What blocks KiCad right now:** **10 P0 blockers** (flat module hijacking, broken `u32`/`u64` unsigned semantics, `str.slice` O(N²) cliff, 3-malloc `StoneStruct` boxing + `stone_copy_place` **39.7× slowdown**, broken `extern fn`/`@export`/`.so`, scalar-only WASM32, covenant-bounded generic C11 crash, recursive `clone`/`==` SIGSEGV, `Bytes.zeros` `Unknown` hole) and **9 P1 scale/performance gaps** (monolithic `31.1s` rebuild, O(N²) `for`-in-`Set`/`Map`, `StoneMap` `43.85 MB` tombstone leak, O(N²) `Vec.sort_by`, missing `atan2`/`asin`/`acos`/`hypot` in `typeck.rs`, and a **23.59 ms** STW GC pause at 64 MB).

---

## 2. Live Stone 0.2 Micro-Benchmarks (Measured on Release `-O3`)

All measurements below were executed live on `/home/bazzite/.t3/projects/stone/target/release/stone` (Linux x86-64, Clang 23.1.8 `-O3`).

### 2.1 S-Expression Scanning: `Bytes` (`793 MB/s`) vs. `str.slice` O(N²) Cliff

| Synthetic `.kicad_pcb` Size | 200 × 7-byte `s.slice(p, p+7)` | Full-File `Bytes` Tokenizer (`b[p]`) | Atoms Tokenized |
|---:|---:|---:|---:|
| 41 KB | 25.85 ms | **0.064 ms** | 12,503 |
| 164 KB | 119.68 ms | **0.223 ms** | 50,003 |
| 656 KB | **554.60 ms** (`2.77 ms/slice`!) | **0.827 ms** (**793 MB/s**) | 200,003 |

- **Why:** `stone_slice` ([src/codegen_c.rs:10664-10689](../src/codegen_c.rs#L10664-L10689)) allocates `stone_str_with_cap(s->len + 1)` and decodes *every UTF-8 codepoint of the entire parent string* into a temporary `StoneVec` on every slice. Tokenizing 200k atoms via `str.slice` would take **~555 seconds**, whereas `Bytes` indexing over `Fs.read_bytes` (`mmap` for ≥64 KB) runs at **793 MB/s**.

### 2.2 PCB Geometry Kernel: 100,000 `Segment` Scan (`sqrt(dx² + dy²)`)

`struct Segment { x1: f64, y1: f64, x2: f64, y2: f64, width: f64, layer: i64, net: i64 }` (56 bytes flat in C11).

| Representation | Alloc 100k | Scan 100k | Peak RSS | `det_drops` / `peak_live_bytes` |
|---|---:|---:|---:|---:|
| **C11 flat `Segment[100000]`** | **4.60 ms** | **0.412 ms** (1.0×) | **7.6 MB** (1.0×) | — |
| **Stone SoA (`Vec<f64>` × 5 + `Vec<i64>` × 2)** | 13.40 ms (2.9×) | 3.44 ms (**8.3×**) | 13.1 MB (1.7×) | 11 / 11.2 MB |
| **Stone AoS `Vec<Segment>` direct `segs[k].x1`** | 22.93 ms (5.0×) | 4.38 ms (**10.6×**) | 30.3 MB (**4.0×**) | 200,006 / 24.8 MB |
| **Stone AoS `Vec<Segment>` via `let seg = segs[j]`** | 22.93 ms (5.0×) | **16.35 ms (39.7×!!)** | 30.3 MB (4.0×) | 200,006 (100k hidden deep-clones!) |

- **Why:** (1) Every `StoneStruct` does **3 `malloc`s** (`StoneStruct`, `field_names*`, `StoneVal*` at 16 B/field -> ~248 B vs 56 B C11); (2) `let seg = segs[j]` emits `stone_copy_place` -> `stone_struct_clone` ([src/codegen_c.rs:1652, 6660-6668, 10659](../src/codegen_c.rs#L6660-L6668)) deep-cloning every struct on read-only local binding; (3) `Vec<f64>` stores 16-byte tagged `StoneVal` instead of packed `double*`, blocking AVX2 auto-vectorization.

### 2.3 Collections, GC Tail Latency & Build Scale

| Benchmark | Measured Result | Root Cause & Location |
|---|---|---|
| `for k in my_set` (`N = 16,000`) | **96.10 ms** vs `0.240 ms` (`to_vec()` + `while`) = **400× O(N²)** | `stone_iter_get` linearly counts alive slots from 0 on every step ([src/codegen_c.rs:10729-10764](../src/codegen_c.rs#L10729-L10764)) |
| `Map<i64, i64>` 100k inserts / 100k `get` | `20.05 ms` / `6.47 ms` (`65 ns/lookup`) | Real O(1) SipHash-1-3, though `Option.Some` boxes on every `get` (`1.45M` drops) |
| `Map<(i64, i64), i64>` 50k inserts | `22.34 ms` (2.2× slower/op than `i64`) | `stone_val_hash` stringifies tuples/structs via `stone_val_to_str` + `malloc` ([src/codegen_c.rs:9822-9854](../src/codegen_c.rs#L9822-L9854)) |
| `StoneMap` 500k insert+remove churn (logical `len = 0..=1`) | **43.85 MB `peak_live_bytes`**, `44.4 MB` RSS | `stone_map_rehash` doubles `bucket_cap` without compacting dead `items[]` ([src/codegen_c.rs:9923-10026](../src/codegen_c.rs#L9923-L10026)) |
| 350k live `Segment`s (`86.8 MB` heap) | **23.59 ms STW GC pause** at `i = 265,125` (`64 MB` threshold) | Single-threaded stop-the-world mark-sweep breaks 16.6 ms (60 FPS) budget ([src/codegen_c.rs:7804-7895](../src/codegen_c.rs#L7804-L7895)) |
| `compiler-stone/main.stone` (9,206 LOC) build | `check`: **0.61s**; `emit-c`: **0.64s** (`2.16 MB`, 40,208 L); `-O1`: `21.14s`; `-O3`: **31.07s** (`279 MB` RSS) | Monolithic single-TU C11 emission (~90–180s projected per edit on 30k–50k LOC without `.o` cache) |

---

## 3. Prioritized Blocker & Enabler Matrix

| Pri | Blocker / Enabler | Why Required for KiCad Port | Files | Est. Effort |
|---|---|---|---|---|
| **P0-1** | **Per-module namespaces + `pub`/`priv` enforcement + `use` aliases** | Prevents silent function hijacking across 20–50 modules (`pcb`, `sch`, `geom`, `sexpr`, `drc`, `erc`, `gerber`). | [src/module.rs](../src/module.rs), [src/lib.rs](../src/lib.rs), [src/typeck.rs](../src/typeck.rs), [src/codegen_c.rs](../src/codegen_c.rs) | 3–5 days |
| **P0-2** | **True unsigned `u32`/`u64` semantics & width masking** | Required for KiCad 64-bit `LSET` copper/tech layer masks, Morton Z-order spatial codes, CRC32, and binary outputs. | [src/codegen_c.rs](../src/codegen_c.rs), [src/vm.rs](../src/vm.rs) | 2–3 days |
| **P0-3** | **O(1) / O(len) `str.slice_bytes` & zero-copy `BytesView`** | Eliminates the 670,000× `str.slice` O(N²) cliff when parsing multi-MB `.kicad_pcb` / `.kicad_sch` files. | [src/codegen_c.rs](../src/codegen_c.rs), [src/typeck.rs](../src/typeck.rs), [src/vm.rs](../src/vm.rs) | 1–2 days |
| **P0-4** | **`@export` + `--emit shared\|staticlib` + `extern fn` + `-l<lib>`** | Unblocks calling Stone engine `.so` from Rust/GPUI or C/SDL3 frontend (and calling native C libs from Stone). | [src/codegen_c.rs](../src/codegen_c.rs), [src/cli.rs](../src/cli.rs), [src/module.rs](../src/module.rs) | 3–4 days |
| **P0-5** | **Complete `f64` math & stdlib parity in `typeck.rs`** (`atan2`, `asin`, `acos`, `hypot`, `log2`, `log10`, `trunc`, `str.byte`, `Vec.sort_by`, `Bytes.set`, `Fs.rename`, `Path.*`, `Clock.monotonic_ns`, fix `Bytes.zeros` `Unknown` hole) | Already implemented in `codegen_c.rs` for math/containers; required for PCB arcs, Gerber `G02`/`G03`, atomic saves, and fast lexing. | [src/typeck.rs](../src/typeck.rs), [src/types.rs](../src/types.rs), [src/vm.rs](../src/vm.rs), [src/codegen_c.rs](../src/codegen_c.rs) | 2 days |
| **P0-6** | **Iterative `stone_clone`/`stone_val_eq` + fix `Box.deref`/`get`** | Prevents SIGSEGV on deeply nested S-expr ASTs and fixes `Box<T>` runtime. | [src/codegen_c.rs](../src/codegen_c.rs), [src/vm.rs](../src/vm.rs) | 1 day |
| **P1-1** | **Unboxed C structs (`@derive(Copy)`/POD) + typed `Vec<T>` (`double*`, `Segment*`) + elide read-only `stone_copy_place`** | **10×–40× speedup & 4× lower RSS** on PCB geometry & DRC — the #1 enabler to **beat Native C++ KiCad 10 and KiCad Blood**. | [src/codegen_c.rs](../src/codegen_c.rs), [src/ownership.rs](../src/ownership.rs) | 1–2 weeks |
| **P1-2** | **O(N log N) `Vec.sort_by` + O(1) `for`-in-`Map`/`Set`/`str` cursor + `StoneMap` compaction + structural tuple hashing** | Eliminates O(N²) sweep-line DRC cliffs and active-set memory leaks. | [src/codegen_c.rs](../src/codegen_c.rs) | 2–3 days |
| **P1-3** | **Monomorphize generics / covenant dispatch** | Enables zero-cost `RTree<T>`, `SpatialGrid<T>`, and typed `Arena<T>` without `StoneVal` boxing. | [src/codegen_c.rs](../src/codegen_c.rs) | 1 week |
| **P1-4** | **Per-module separate C compilation (`.stone/cache/*.o`)** | Cuts 30k–50k LOC incremental edit rebuild from ~120s down to **<2s**; also preserve imported `test`/`verify` blocks in `stone test`/`verify`. | [src/codegen_c.rs](../src/codegen_c.rs), [src/cli.rs](../src/cli.rs), [src/module.rs](../src/module.rs) | 3–4 days |
| **P1-5** | **Thread-local `StoneCtx` + `@sanctuary` `Threads.parallel_for` + opt-out cycle GC (`@acyclic`)** | Eliminates 23.6 ms STW GC pauses (0 ms deterministic RC-1!) and unlocks 8–16 core parallel DRC over pure `@sanctuary` rules. | [src/codegen_c.rs](../src/codegen_c.rs) | 1 week |
| **P1-6** | **WASM32 C-runtime (`#ifdef __wasm__` + WASI/browser host)** | Unlocks a **zero-dependency pure-Stone browser WebGL/Canvas KiCad viewer** using full Stone (`struct`/`Vec`/`str`), bypassing scalar-only `codegen_llvm.rs`. | [src/codegen_c.rs](../src/codegen_c.rs), [src/cli.rs](../src/cli.rs) | 3–4 days |

---

## 4. Stone-KiCad Frontend & Packaging Architecture Options

1. **Drop-in CLI (`stone-kicad`) — Ship First (Zero UI Dependencies):**
   - Single static ~1–2 MB binary implementing `stone-kicad sch erc`, `stone-kicad pcb drc`, `stone-kicad pcb export gerbers|drill|svg|pdf`, and `stone-kicad pcb fmt --check`.
   - Immediately benchmarkable 3-way against `kicad-cli` and KiCad Blood's CLI with zero GUI noise.
2. **Desktop Interactive Editor (Apples-to-Apples vs. KiCad Blood):**
   - After **P0-4** (`@export` + `--emit shared`), export a flat C-ABI (`stone_board_open`, `stone_board_move_track`, `stone_board_run_drc`, `stone_board_render_cmds`) and attach either the **same Rust/GPUI frontend architecture** (direct apples-to-apples engine comparison against KiCad Blood) or a **thin C/SDL3+OpenGL frontend**.
3. **Zero-Dependency Offline Browser Studio (Stone-Unique Differentiator):**
   - After **P1-6** (`--emit wasm-c`), compile the exact same `@sanctuary` Stone PCB engine to WASM32 so anyone can drag-and-drop a `.kicad_pcb` into an offline HTML5/WebGL canvas with live DRC — matching the proven pattern of Stone's existing `opus/` studios.

---

## 5. High-Impact Open-Source Port Candidates Comparison

| Project | Est. Port LOC | Readiness on Stone 0.2 **Today** | Readiness **Post-P0** | Strategic Benchmark Value | Stone-Unique Showcase |
|---|---:|---|---|---|---|
| **1. KiCad 10 Engine (`stone-kicad`)** | 25k–45k | Blocked (`P0-1..5`) | **High (Flagship)** | **Direct 3-Way vs. Native C++ KiCad 10 & KiCad Blood**; with `P1-1` + `P1-5`, beats C++ on cold CLI startup, parse, & parallel DRC. | `@sanctuary` pure DRC/ERC/parser, `Demonstratio` proven grid/clearance math, `verify` BFS undo/netlist invariants, 0 ms RC-1 pauses |
| **2. `ripgrep` (`stone-rg`)** | 4k–8k | **Nearly Ready** (`793 MB/s` `Bytes` `mmap` scan works today!) | **Immediate** | Fast proof-of-life benchmark vs. Rust `rg` & GNU `grep` (needs `Threads` + regex DFA + recursive `Fs` walk). | Proven bounds-free inner scan loops + `@sanctuary` regex compiler |
| **3. `jq` (`stone-jq`)** | 6k–12k | **Mostly Ready** (recursive enums + `Json` work; needs `P0-1`, `P0-3`) | **Immediate** | Easily beats C `jq` (notoriously slow bytecode VM) under `-O3` + RC-1. | Zero memory leaks on malformed JSON + `Demonstratio` bounds proofs |
| **4. `TinyCC` (`stone-cc`)** | 15k–25k | Blocked (`P0-1..3`) | High | Plays directly to Stone's self-hosting x64 ELF/PE/Mach-O DNA. | `verify` register-allocator & instruction-encoder invariants |
| **5. `Redis` (`stone-redis`)** | 12k–20k | Blocked (needs non-blocking `epoll`/`kqueue` + `P0-1`, `P1-2`) | Medium | Hard to beat C Redis while `Net` is blocking-only. | `verify` Raft/replication & AOF persistence models |
| **6. `SQLite` (`stone-sqlite`)** | 40k–70k | Blocked (`P0-2`, `P0-4`, `pread`/`pwrite`/`fsync`, unboxed pages) | Medium–High | Huge engineering prestige; high scope (40k–70k LOC). | `verify` WAL crash-recovery & B-tree split invariants |
| **7. `Git` (`stone-git`)** | 20k–35k | Blocked (needs zlib + SHA-1 + `Fs` symlinks/modes) | Medium | Solid CLI benchmark, less direct 3-way buzz than KiCad Blood. | `verify` DAG/packfile/reflog invariants |

**Recommended Execution Order:**
1. Land **Wave 1 + Wave 2** safety/soundness fixes from [STONE_SELF_AUDIT.md](STONE_SELF_AUDIT.md) + **P0-1..6** from §3 above.
2. Build a **KiCad 10 S-expr + ERC/DRC vertical slice** (first ~3k–5k LOC) on real KiCad 10 boards to validate every P0 fix and guide `P1-1` (unboxed structs + typed `Vec<T>`) with live profiles.
3. Land **P1-1..5** (unboxed structs, O(N log N) sweep-line, monomorphization, `.o` incremental cache, parallel `@sanctuary` DRC) and execute the full **3-Way KiCad Benchmark** below.

---

## 6. Fair 3-Way Benchmark Protocol: Native C++ KiCad 10 vs. KiCad Blood vs. Stone-KiCad

### 6.1 Pinned Open-Source KiCad 10 Test Corpus

Pin exact git commit hashes of 4 publicly reproducible open-source boards (converted once with upstream KiCad 10 and checked into a benchmark manifest with SHA-256 digests) spanning 3 orders of magnitude:

| Tier | Representative Open-Source Board | Approx. Size | Stress Profile |
|---|---|---:|---|
| **T1 (Small)** | KiCad official `demos/kit-dev-coldfire-xilinx_5213` or `demos/pic_programmer` | ~50 KB `.kicad_pcb` (~500 segs) | Cold CLI startup overhead dominated |
| **T2 (Medium)** | Open-source 4-layer MCU/FPGA board (e.g., HackRF One / RP2040 carrier) | ~1.5 MB `.kicad_pcb` (~15k segs) | Balanced parse + DRC + Gerber |
| **T3 (Large)** | 6–8 layer motherboard (e.g., Olimex A64-OLinuXino / MNT Reform Motherboard) | ~10–25 MB `.kicad_pcb` (100k+ segs, copper zones) | Spatial index, polygon clip, memory RSS, GC tail latency |
| **T4 (Schematic)** | Hierarchical multi-sheet schematic (10–20 sheets, 1,000+ pins, buses & global labels) | `.kicad_sch` + `.kicad_sym` | Sheet hierarchy resolution, netlist extraction, ERC pin-matrix |

### 6.2 Six Parity Workloads & Correctness Oracles

Run every CLI workload with **`hyperfine --warmup 3 --runs 15`** (cold-start) AND measure **warm in-process engine latency** via a shared C/Rust harness. Pin single-thread runs with `taskset -c 0` for apples-to-apples algorithmic fairness, AND publish an unconstrained all-core run for parallel DRC.

| Workload | Native C++ KiCad 10 Reference | KiCad Blood / Stone-KiCad Parity Command | Mandatory Correctness Oracle |
|---|---|---|---|
| **W1: Parse + Incremental Save** | `kicad-cli` / `pcbnew` load & save | `stone-kicad pcb fmt --check` / `save` | Semantic AST equivalence + minimal line diff on a 1-track edit (preserves formatting/UUIDs) |
| **W2: Schematic ERC** | `kicad-cli sch erc --format json --exit-code-violations -o out.json board.kicad_sch` | `stone-kicad sch erc --format json --exit-code-violations -o out.json board.kicad_sch` | Exact violation set equality (rule code, sheet, coordinates, exit code `5` on violations) |
| **W3: PCB DRC** | `kicad-cli pcb drc --format json --schematic-parity --exit-code-violations -o out.json board.kicad_pcb` | `stone-kicad pcb drc --format json --schematic-parity --exit-code-violations -o out.json board.kicad_pcb` | Exact violation set equality (clearance, unconnected nets, drill/annular ring, courtyard, silk) |
| **W4: Gerber + Excellon Drill** | `kicad-cli pcb export gerbers` + `export drill` | `stone-kicad pcb export gerbers` + `export drill` | Geometric raster diff `<= 0.001 mm` tolerance via `gerbv`/reference rasterizer |
| **W5: SVG / PDF Vector Export** | `kicad-cli pcb export svg` / `pdf` | `stone-kicad pcb export svg` / `pdf` | Layer geometry parity + valid SVG 1.1 / PDF 1.4 |
| **W6: Interactive Edit Tail Latency** | C++ engine harness | Blood `.so` vs. Stone `.so` from identical Rust/C harness | 1,000 incremental track drags + live ratsnest/local DRC -> report **P50 / P99 / P99.9 ms** |

### 6.3 Seven-Dimension Fair Scorecard

Every published 3-way comparison MUST report all 7 dimensions side-by-side (never cherry-pick a single favorable metric):

| # | Dimension | Measurement Tool / Method | Where Each Engine Must Prove Itself |
|---|---|---|---|
| **1** | **Cold CLI Wall-Clock (ms)** | `hyperfine --warmup 3 --runs 15` | Exposes C++ wxWidgets/shared-lib init vs. compact static binary startup |
| **2** | **Warm Engine Throughput (ms & MB/s)** | In-process harness (`taskset -c 0` + all-core) | Pure algorithmic + codegen efficiency (Parse MB/s, DRC ms, ERC ms, Gerber ms) |
| **3** | **Interactive Tail Latency (P50 / P99 / P99.9 ms)** | 1,000-edit loop in `W6` | Exposes GC/allocator spikes vs. deterministic RC-1/arena frame pacing (`<8.3 ms` 120 FPS target) |
| **4** | **Peak Memory RSS (MB)** | `/usr/bin/time -v` Max RSS on T3 (25 MB board) | Directly tests struct boxing & arena packing efficiency |
| **5** | **Artifact Footprint & Deps** | Stripped binary / `.so` bytes + `ldd` count | Deployment portability (`libc` + `libm` vs. large shared-library closures) |
| **6** | **Build Ergonomics** | Clean release build (s) & 1-file incremental edit rebuild (s) | Day-to-day developer iteration speed at 25k–45k LOC |
| **7** | **Formal Safety & Fuzzing Ledger** | `stone check --prove --json`, `stone verify --json`, ASan/UBSan fuzz corpus | **Stone-unique scorecard column:** (a) static `Demonstratio` proven/elided checks; (b) `@sanctuary`-certified pure parser/DRC/ERC/Gerber (safe for untrusted `.kicad_pcb` files & sandboxed AI agents); (c) exhaustive `verify` BFS states for undo/redo & netlist invariants; (d) 0 ASan/UBSan/SIGSEGV crashes across 10,000+ mutated `.kicad_pcb` fuzz inputs (including 50k-deep nested parens). |
