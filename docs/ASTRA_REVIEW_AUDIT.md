# Stone 0.2 independent engineering audit

**26 December 2026 UTC · Linux x86-64 · Astra 6.3 · Review of the supplied working tree**

## Executive verdict

**Hold the safety and production-security claims.** Stone can bootstrap its own compiler, emit three executable formats in a filesystem with no compiler or linker, run sizeable native applications, and exchange data with independent implementations. Those are substantial, reproducible capabilities.

The most consequential result came from a short program. A local binding hid a zero-valued variable. Demonstratio then certified division by that zero and three backends removed the guard. The VM trapped. Optimized WebAssembly returned `0n`. A passing suite cannot justify unconditional check removal in this build.

Stone is suitable for an explicitly experimental release with its supported targets and limits documented. For 0.3, restore runtime checks first, make unsupported backend features fail compilation, and gate release on the regressions below. This review establishes reproducible failures in language semantics and assurance reporting. It supplies no evidence of memory corruption, cryptographic compromise, independent certification or general safety.

### Scorecard

| Area | Verified live | Caveat or failed claim |
|---|---|---|
| Reference tests | **230 passed**, 0 failed, 0 ignored, 0 Rust compiler warnings | Reruns exposed an absolute timing gate and intermittent ELF launch errors. The unmodified fitness script scored **83.50/100** and still exited 0. Three commands hit its 60-second default. |
| Source inventory | **97** non-manifest Stone files, 8 manifests, 60 packages, 5 Canon files, three suite directories | 389 tests passed. Of 35 models, 34 completed and one hit its cap. Proof counts include analysis of imported definitions. |
| Ownership and purity | All 44 adversarial soundness tests passed. The scorecard's 22 ownership/effect examples gave the intended verdicts. | A hidden linear handle can go unconsumed. An internally supplied I/O effect can enter a sanctuary. |
| Proofs and execution | 21 adversarial proof/effect tests passed. Both reference WASM applications rebuilt byte for byte. | False positive proofs, missing contracts, ignored deferred work and inconsistent narrow integers reproduce across backends. |
| BFS | A complete three-step counterexample produced the shortest trace. | The same model with a smaller cap reports `passed:true`. Consumers cannot infer completeness from the exit code. |
| Direct x86-64 | Both compilers emitted ELF, PE and Mach-O. Both Linux binaries ran with equal output. | Integer-oriented subset. The PE loader, Apple loader and Apple signature policy remain untested here. |
| Self-hosting | Seed, Stage 2 and Stage 3 C were identical at **1,334,169 B**. Clang and GCC bootstraps succeeded without Rust. | `stonec check` accepted **8/97** entries. Of those eight, four emitted invalid LLVM IR. A fifth produced valid WASM with wrong arithmetic. |
| Runtime | 4,200,001 deterministic drops and zero sweeps in the 200k churn test | A tracing collector exists. Native Lithophone reported **one actual sweep** while its own output claimed zero. |
| Crypto, TLS and Zstd | Three ML-KEM-768 paths each matched **60/60** NIST cases. Two live hybrid TLS handshakes and bidirectional Zstd interop succeeded. | No general constant-time guarantee. VM entropy fallback needs correction. A live native TLS socket is unavailable in the VM. |
| Art and capsule | Petra ran. Lithophone reproduced the two hero images, gallery and WAV. The shipped 26,008 B kernel passed Node checks. | Capsule self-checks concern selected samples and an in-memory run. The archive alone does not establish the provenance of the distributed media. |
| Publication | All **79** local resource and fragment references in the requested launch surfaces resolved. The requested excluded name had zero matches there. | Three external links shared one anonymous HTTP 404 destination. The linked spec still contains the name. Several headline claims exceed the evidence. |

### Scope and provenance

- The audit began at `/home/bazzite/.t3/projects/stone`, HEAD `d2fb92c84c98d251c515c1a5ca190e5a2c07f258`. At intake `git ls-files` listed only `README.md` and `assets/icon.svg`, both modified. The implementation was present in the working directory. A checkout of that commit alone cannot reproduce this audit.
- A separate 225-file snapshot excluded `.git`, `target`, `.stone` and `__pycache__`. Its sorted GNU SHA-256 manifest hashed to `a30b4824cce224be5a816e7f2aad6ba4467d1f49c9fb6651382796eb4e63e93b`. Tests, generated media, external test vectors and builds ran in disposable storage. The original binaries also emitted directly into that storage. Line numbers and inventory totals refer to the intake sources. Other work appeared concurrently under `opus/astra-opus`, `promo/astra-commercial` and `promo/astra-gtm`. Those additions are outside this fixed snapshot.
- Environment used a Ryzen 7 2700X, 16 logical CPUs, Linux x86-64, Rust/Cargo 1.100.1, Clang/LLVM tools 23.1.8, GCC 16.2.1, Python 3.13.11, Node 26.15.1, zstd 1.5.7 and OpenSSL CLI 3.0.18 as a test peer. Host load averages around 53–80 make elapsed times observational. No throughput ranking here is a portable guarantee.
- Inspection covered compiler and runtime sources, tests, bootstrap code, packages, applications, generated formats and public copy. Every Stone source entry point was exercised. This is a targeted, independent engineering review. It does not substitute for a specialist cryptographic audit, platform certification, formal proof or exhaustive inspection of all execution paths.

## Live verification record

Commands use `S=./target/release/stone`, `C=./bootstrap/bin/stonec`, `F=compiler-stone/examples/native_hello.stone`, `A=/tmp/astra_audit_ZkmWre7S` and `O=$A/out`. `$A` identifies the disposable workspace for this run. Use a fresh temporary directory to repeat it. Unless indicated, the working directory was the snapshot root with `TMPDIR=$A/tmp` and `CARGO_INCREMENTAL=0`. `$A/original/stone` was a copy of the supplied reference binary. Its SHA-256 and bytes matched the release rebuild. Repeated commands below give the actual argument pattern and specify the varying inputs. Scratch drivers are described where their results are used.

| Command | Exit | Observation |
|---|---:|---|
| `cargo test` | 0 | 304.305 s wall including a 54.90 s compile. 230 passed. No Rust warnings. |
| `cargo build --release` | 0 | 250.17 s wall, 4,669,008 B. SHA-256 `b636dcee7b5c012ca392b9215a9be2bb899e24ed3e87c34e5cd656b44fd684c7`. No Rust warnings. |
| `python3 bench/hillclimb.py` | 0 | **83.50/100** in 491.74 s. Details below. |
| `python3 -B -c 'import sys; sys.path.insert(0,"bench"); import hillclimb as h; h.run_cmd.__defaults__=(h.ROOT,900); h.main()' --json` | 0 | Diagnostic only, default command timeout increased to 900 seconds. **85.00/100** in 772.65 s. |
| `cargo test --quiet` | 101 | Separate diagnostic run, 178.34 s. The hardware AES throughput gate failed after matching tags. |
| `cargo test --quiet --no-fail-fast` | 101 | 299.77 s. 229 passed, 1 failed on `ETXTBSY`. The AES suite passed in this run. |
| `cargo test --test native_x64_elf -- --nocapture` | 0 | 9/9 on immediate retry. |
| `python3 bench/head_to_head/run_benchmarks.py` | 0 | In a second copy. Four workload output comparisons passed, one warmup and five timed runs each. |
| `cargo test --test aesni_hw_accel --test zstd_rfc8878_interop --test tls13_public_interop --test native_memory_leak --test audited_crypto_tls_zstd -- --nocapture` | 0 | 26/26 reruns included in the original 230 count. |
| `"$A/original/stone" --json check --prove --no-cache "$p"`, `"$A/original/stone" --json test "$p"`, `"$A/original/stone" --json verify "$p"` | 0 on all 291 final results | Individually run for the 97 sorted non-manifest sources. Retry details and denominators below. |
| `"$C" check "$p"` | 0 × 8, 1 × 89 | Same 97 paths, 60 s per file, 1 GiB address-space cap. No timeout or crash. |
| `"$C" emit-c "$p" "$o.c"`, `clang -std=c11 -fsyntax-only "$o.c"` | 0 for each | All eight accepted files, one output stem `o` per file. Syntax only. |
| `"$C" emit-llvm "$p" "$o.ll" --wasm32`, `opt -passes=verify -disable-output "$o.ll"` | 0 × 8, then 0 × 4 and 1 × 4 | Four pointer/integer type mismatches. |
| `clang -std=c11 -march=native -fsyntax-only "$O/lithophone.c"` | 0 | 32 `-Wparentheses-equality` warnings in generated C. Distinct from Cargo's warning count. |

The 230 comprise 103 library tests, 3 AES, 8 combined crypto/TLS/Zstd, 5 cross-platform formats, 5 native memory, 9 direct ELF, 4 parser termination, 3 portable C, 21 proof/effect, 44 soundness, 4 public TLS, 15 VM/native parity and 6 Zstd. Binary and doc harnesses each ran zero tests.

### What the scorecard measured

| Component | Stock score | Evidence |
|---|---:|---|
| Correctness | 6/20 | `cargo test --quiet` timed out, recorded as 124. End-to-end check, test and run each returned 0. |
| Ownership | 25/25 | 12/12 rejected, 6/6 accepted. |
| Effects and proofs | 15/15 | 4/4 rejected, two proofs, two eligible checks, constant division rejected, safe BFS model passed. |
| Native and WASM | 19/20 | 3,475 ms build, 42.3 ms run, `fib=5702887 sum=2472113`, 174 B WASM, 77.5 ms so-called cached check. |
| Suites and Petra | 18.5/20 | 16/18 entries passed. `pkg/crypto/crypto.stone` and `compiler-stone/main.stone` timed out during testing. Both passed separately with 5 and 12 tests respectively. |

**Longer-timeout diagnostic.** The second scorecard changed only the in-memory default command timeout. It returned 6/20, 25/25, 15/15, 19/20 and 20/20. All 18 suite targets passed. The workload ran in 8.5 ms after a 3,734 ms build. WASM remained 174 B and the cache timing was 34.9 ms. Nested Cargo returned **101**. The harness discards its output at `bench/hillclimb.py:58-63`, so the exact nested failure cannot be inferred.

I independently repeated `cargo test --quiet` while capturing the logs. The 103 library tests passed. Two of three AES tests passed and the third aborted on the hard **>200 MiB/s** assertion (`tests/aesni_hw_accel.rs:809-817`). This run measured **53.92 MiB/s** hardware and **0.10 MiB/s** software with matching tags. The earlier focused run measured **440.18 MiB/s** hardware. This is a reproducible reason a correct-answer run can fail under load. The later invocation stopped at that test binary. Retain vector correctness and sanitizer checks in the normal suite, then gate throughput on designated hosts with a documented tolerance.

**Separate intermittent executable launch failure.** The no-fail-fast rerun reached every test binary. `tests/native_x64_elf.rs:41-48` failed to launch the newly written ELF for the mutual-recursion test with “Text file busy” (OS error 26). No Stone assertion ran in that failed process. After the successful immediate retry, `python3 "$A/x64-repeat.py"` obtained the test binary with `cargo test --test native_x64_elf --no-run --message-format=json` and invoked it 20 times normally and 20 times with `--test-threads=1`. The default runs gave 19 exits of 0 and one 101 with the same OS error in the loops/GCD test. Serial runs gave 20 exits of 0. Paths already include process and counter IDs (`tests/native_x64_elf.rs:22-28`). Inspect concurrent write/exec lifetime and descriptor inheritance around `src/codegen_x64.rs:115-145`. The exact OS-level cause is unconfirmed. Isolate the file publication and launch step in tests and preserve its diagnostics.

The harness is useful for iteration. It cannot certify a release as written.

- `bench/hillclimb.py:25-39` and `bench/hillclimb.py:58-63` apply the same 60-second default to Cargo and small programs. `bench/hillclimb.py:303-308`, `bench/hillclimb.py:361-366` and `bench/hillclimb.py:420-425` accept nonzero statuses for negative cases. A timeout can earn credit. I extracted the literal `must_reject`, `must_accept` and `effect_rejects` lists with Python's AST and independently ran `"$S" --json check --no-cache "$A/cases/bench.stone"` on each. All 16 expected rejections exited 1 with relevant diagnostics and all six positives exited 0. None timed out.
- `bench/hillclimb.py:372-409` counts proofs and `bench/hillclimb.py:428-448` runs only the safe BFS example. `bench/hillclimb.py:524-545` checks WASM magic and latency without instantiating the module or asserting a cache hit. `bench/hillclimb.py:550-596` covers six packages and checks the existence of selected native binaries without running them. `bench/hillclimb.py:599-635` prints a score without a failure threshold. The adversarial Rust suite checks actual diagnostics, for example `tests/soundness_adversarial.rs:21-50`.
- Three consecutive `"$S" --json check "$A/cases/bench.stone"` calls on the identical `bench_src` returned `cached:false` at 7.070, 59.986 and 1.620 ms. `src/cli.rs:201-216` looks up a raw source hash. `src/cli.rs:230-237` stores `out.content_hash`, computed as a hash of the list of hashes even for a single file in `src/lib.rs:114`, `src/lib.rs:163-164` and `src/cache.rs:100-106`. Use one cache-key function, test cold → hit → invalidation, and measure hits explicitly.

### Source census

The audit enumerated every `*.stone` file except `package.stone` manifests and generated cache/build directories. The first batch recorded 75 entries before its wrapper ended with 143. The remaining 22 were resumed and the combined JSON rows were checked against the complete sorted path list. Every source appeared exactly once. Two individual tests exceeded scratch time budgets. The Sanctum test first exceeded 240 seconds and a subsequent process ended with 143 before returning JSON. The UI test exceeded 900 seconds. I then ran the two commands below at the snapshot root without an audit-imposed timeout.

| Retry command | Exit | Result |
|---|---:|---|
| `"$A/original/stone" --json test engine/petra/games/sanctum3d/main.stone` | 0 | 3 passed, 1,846.82 s |
| `"$A/original/stone" --json test pkg/ui/ui.stone` | 0 | 3 passed, 1,552.82 s |

| Source roots | Files | Proven | Guarded | Disproven | Eligible | Tests | Of which property | Models | States |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `canon` | 5 | 180 | 412 | 0 | 142 | 31 | 9 | 5 | 182 |
| `pkg` | 60 | 3,579 | 6,545 | 0 | 1,981 | 230 | 50 | 14 | 4,606 |
| `suites` | 7 | 484 | 1,148 | 0 | 346 | 40 | 6 | 3 | 180 |
| `engine` | 9 | 551 | 775 | 0 | 344 | 33 | 6 | 6 | 308 |
| `compiler-stone` | 5 | 72 | 838 | 0 | 30 | 12 | 0 | 0 | 0 |
| `examples` | 1 | 10 | 150 | 0 | 10 | 0 | 0 | 0 | 0 |
| `bench` | 4 | 144 | 53 | 0 | 114 | 4 | 0 | 0 | 0 |
| `opus` | 6 | 732 | 976 | 0 | 499 | 39 | 4 | 7 | 1,107 |
| **First four roots** | 81 | 4,794 | 8,880 | 0 | 2,813 | 334 | 71 | 28 | 5,276 |
| **All** | 97 | 5,752 | 10,897 | 0 | 3,466 | 389 | 75 | 35 | 6,383 |

No diagnostics were returned by the 97 proof checks. The 389 test entries include 75 properties, each counted once. Five files contained no tests, and 70 declared no model. Of 35 passing model results, 34 exhausted their searches over a total of 5,871 states. The remaining 512 states belong to a truncated cache model. State counts are summed per model. Only the model messages distinguish complete and capped searches.

The first four roots yield one reproducible 81-file selection. Their 4,794 proven, 2,813 eligible and 28 models/5,276 states differ from the 4,285, 2,492 and 23/5,204 recorded in `README.md:24`, `README.md:30` and `README.md:76`. No original path manifest accompanied those historical totals. `src/module.rs:910-970` merges imported declarations while excluding imported tests and models. The proof totals sum entry-point reports and may count a dependency more than once. “Eligible” is the tool's `elidable_checks` count. A backend can emit a different number of operations.

Physical newline counts were 73,881 in 25 `src/*.rs` files, 9,998 in 12 `tests/*.rs` files and 94,272 in 105 Stone files including the manifests. The 164,000+ line headline is plausible as a gross source count. Embedded C, tests, comments and blank lines are included. The 60 on-disk package names match both the README module rows and the website's package records. File and test counts alone say little about conformance to the protocols named in those lists.


A minimal repeat of the census follows. Run it at the project root after building the reference compiler. The input manifest determines which concurrent additions count. The limit check intentionally inspects the message until a structured completion field exists.

```python
import json, subprocess
from collections import Counter
from pathlib import Path

def stone(path, *args):
    raw = subprocess.check_output(["./target/release/stone", "--json", *args, str(path)])
    result = json.loads(raw)
    assert result["ok"], (path, args, result)
    return result

counts = Counter()
for path in sorted(Path(".").rglob("*.stone")):
    if not path.is_file() or path.name == "package.stone" or {".stone", "target"}.intersection(path.parts):
        continue
    counts.update(stone(path, "check", "--prove", "--no-cache")["proof"])
    tests = stone(path, "test")
    models = stone(path, "verify")["verifications"]
    counts.update(files=1, tests=tests["passed"], models=len(models))
    counts.update(properties=sum(test["property"] for test in tests["tests"]))
    for model in models:
        counts.update(states=model["states_explored"])
        if "limit" in model["message"]:
            print("Incomplete", path, model["name"])
            counts.update(incomplete=1)
print(counts)
```

## Compiler and assurance findings

I ran the following reduced programs against the release toolchain. For each case, `p` is the indicated source in `$A/cases`. The commands were `"$S" --json check --prove --no-cache "$p"` or its human-readable equivalent, `"$S" run "$p"`, `"$S" build --release "$p" -o "$out"`, `"$S" build --emit elf "$p" -o "$out"` and `"$S" build --emit wasm "$p" -o "$out"` as applicable. I ran the native outputs directly and called WebAssembly exports with Node's `WebAssembly.Module` and `WebAssembly.Instance(module,{})`. Return values, trap exit codes and build failures are distinguished below. The examples can be pasted into separate files.

### P0-1 · A false proof removes a necessary division guard

```stone
@export
pub fn demo() -> i64 {
    let x = 0
    if true { let x = 2; assert x == 2 }
    10 / x
}
pub fn main() -> i64 { demo() }
```

| Operation on `zero.stone` | Exit | Result |
|---|---:|---|
| `"$S" check --prove --no-cache "$A/cases/zero.stone"` | 0 | Two proven, zero guarded, two eligible. The second obligation is `x != 0`. |
| `"$S" run "$A/cases/zero.stone"` | 101 | `division_by_zero`. |
| C release, direct ELF and WASM builds | 0 each | Each reported **one removed check**. C emitted `10LL / _t_v_x_0` with the “PROVEN” annotation. LLVM IR loaded outer `%addr.x.0` and emitted an unguarded `sdiv`. |
| `clang -std=c11 -O1 -fsanitize=undefined -fno-sanitize-recover=undefined "$O/zero-c.c" -lm -o "$O/zero-ubsan"`, then `"$O/zero-ubsan"` | 0, 1 | UBSan identified division by zero at generated line 4781, column 31. |
| Node invocation of `exports.demo()` on `zero.wasm` | 0 | Returned `0n` on this toolchain. A particular value from undefined arithmetic is not a stable contract. |

**Cause.** The proof state tracks facts by identifier spelling. `src/prove.rs:1332-1374` walks statements and replaces facts on a binding without restoring the prior binding's facts on block exit. `src/prove.rs:1997-2015` merges those environments. `src/prove.rs:2174-2220` decides the nonzero and signed-overflow conditions together and records the combined elision by span. The backend correctly references the outer variable but uses an elision decision about the inner one. `src/codegen_c.rs:3407-3423`, `src/codegen_x64.rs:3019-3047` and `src/codegen_llvm.rs:1612-1639` trust membership in the proof span set. This contradicts the guarantee in `docs/LANGUAGE_SPEC.md:87-90`.

Two further observations isolate why counting proofs is inadequate.

- With outer `let x = 1` and inner `let x = 2`, `assert x == 2` both inside and *after* the block earned two proofs. VM exited 101. The C assertion survived and exited 1. A reported eligible assertion may still execute.
- In the following program the proof pass counted one proven and eligible assertion. The VM and C both failed it, returning 101 and 1. `src/prove.rs:1466-1480` analyzes the deferred expression in a disposable clone. Its mutation is absent from facts after cleanup.

```stone
fn bump(mut x: i64) -> () { x += 1 }
pub fn main() -> i64 {
    let mut x = 0
    if true { defer bump(mut x) }
    assert x == 0
    x
}
```

**Immediate action.** Disable proof-driven removal for affected obligations until the pass tracks binding identity, all exit cleanups and invalidated mutable aliases. Use an obligation ID tied to the lowered operation and predicate. Retain a checked build mode for differential tests. For repair acceptance, the division example must be rejected or trap consistently, and both false assertions must lose their proven status.

### P0-2 · Shadowing bypasses linear consumption on early return

```stone
linear struct Handle { fd: i64 }
fn close(move h: Handle) -> () {}
fn work(flag: bool) -> i64 {
    let h = Handle { fd: 3 }
    if flag { let h = 42; return h }
    close(move h)
    0
}
pub fn main() -> i64 { work(true) }
```

`hidden_linear.stone` checked successfully. Both VM and C returned the program's value 42. The outer handle has no consuming operation on that path. Renaming only the local integer and its return expression to `n` caused exit 1 with `linear_not_consumed`. This is a resource-obligation error demonstrated with a model handle.

The checker already propagates linearity through compositions (`src/ownership.rs:478-564`), tracks deferred uses, checks moves and partial moves (`src/ownership.rs:1147-1198`, `src/ownership.rs:3234`) and considers loop back edges (`src/ownership.rs:1781-1864`). The defect crosses these mechanisms. `src/ownership.rs:240-246` moves the previous binding into `shadow_stack`. `src/ownership.rs:1417-1425` checks only currently visible `vars` on exit, as used by the return path at `src/ownership.rs:1607`. Normal post-scope checks at `src/ownership.rs:1198-1200` skip diverged paths. Track active resources separately from name resolution. Check all active binding IDs at each return, propagation, break, continue and cleanup edge. Include a regression in which renaming a non-resource local cannot change a resource verdict.

### P0-3 · A sanctuary can perform I/O through a helper

```stone
fn log() -> i64 {
    entrust { LiveStdio } { Stdio.println("called") }
    0
}
@sanctuary
pub fn main() -> i64 { log() }
```

`purity.stone` checked with exit 0. The VM trapped with `sanctuary_violation` and exit 101. C and direct ELF both printed `called` and exited 0. The VM is enforcing a restriction that compiled code can lose.

`src/effects.rs:293-323` records declarations. `src/effects.rs:769-787` checks external calls, required offices and failure rows. Locally supplied I/O leaves no requirement on the helper's caller. See the call paths in `src/effects.rs:936-939` and `src/effects.rs:1135-1138` and the runtime check in `src/vm.rs:5917`. Compute a transitive set of observable operations independently of the obligations that remain for callers to supply. Propagate it through recursion, closures and methods. Reject uncertain calls in a sanctuary. The stated total-purity requirement is in `docs/LANGUAGE_SPEC.md:83`.

### P0-4 · Runtime-guarded contracts and cleanup differ by backend

All three sources checked and built for C, ELF and WASM with exit 0. For each of the first two, `check --prove` reported **one guarded** obligation. Each source's `main` invokes the export with zero then returns zero, except `demo` where `main` returns its value.

| Case | VM | C11 release | Direct ELF | Node, reference WASM |
|---|---|---|---|---|
| `requires.stone`, `outer(0)` calls `positive(0)` | 101, precondition failed | 1, contract failed | 0 | `outer(0n) → 0n` |
| `ensures.stone`, `positive(0)` violates its postcondition | 101, postcondition failed | 0 | 0 | `positive(0n) → 0n` |
| `deferred.stone`, increment `x` at inner scope exit | value 1 | value 1 | value 1 | `demo() → 0n` |

```stone
// requires.stone
fn positive(x: i64) -> i64 requires { x > 0 } { x }
@export
pub fn outer(x: i64) -> i64 { positive(x) }
pub fn main() -> i64 { let _result = outer(0); 0 }
```

```stone
// ensures.stone
@export
pub fn positive(x: i64) -> i64 ensures { r => r > 0 } { x }
pub fn main() -> i64 { let _result = positive(0); 0 }
```

For `deferred.stone`, use the `bump` example above, delete the assertion, rename its `main` to `demo`, annotate it `@export` and add `pub fn main() -> i64 { demo() }`.

The VM checks contracts in `src/vm.rs:2452-2498`. The entry checks in `src/codegen_c.rs:1325-1358` cover preconditions. The direct emitter starts at `src/codegen_x64.rs:1642`. `src/codegen_llvm.rs:1028` accepts a deferred statement as a no-op. These differences matter because `src/prove.rs:1127-1184` and `src/prove.rs:2469-2506` use contract facts to reason about execution. Every backend must enforce the assumptions on exported and internal paths or issue an unsupported-feature error. Share lowering of return, error and cleanup edges.

There is an additional arithmetic concern on inspection. The unproven LLVM division/remainder branch in `src/codegen_llvm.rs:1624-1639` tests for zero, then emits signed arithmetic. It lacks the explicit minimum-signed-integer and −1 overflow handling present on the direct path. Both [LLVM signed division](https://llvm.org/docs/LangRef.html#sdiv-instruction) and [signed remainder](https://llvm.org/docs/LangRef.html#srem-instruction) define exceptional cases. Add parity tests with dynamic operands before relying on the blanket overflow claim in `README.md:24`.

### P1-1 · Lexer, parser, type checking and module loading

- Nested block comments are real. `/* outer /* inner */ ok */` followed by `pub fn main() -> u8 { 0 }` checked with exit 0. Removing the last terminator produced `E0002` and exit 1 (`src/lexer.rs:477-497`). The parser has a 200-diagnostic cap and progress checks (`src/parser.rs:6`, `src/parser.rs:298-328`). `tests/parser_fuzz_termination.rs:9-28` and `tests/parser_fuzz_termination.rs:63` give valuable termination coverage. These are bounded tests.
- In a main function printing `a` via `LiveStdio`, `let a = 256u8` passed checking and printed **0** in the VM, **256** in C and **256** in ELF. `let a: u8 = 256` passed and printed **256** in VM and C. Each print program exited 0. `src/typeck.rs:1290-1325` classifies suffixed literals without a complete range check. Compare `src/vm.rs:3051-3061`, `src/codegen_c.rs:2251` and `src/codegen_x64.rs:2450`. Reject out-of-range constants or specify explicit conversion semantics and implement them consistently.
- `use no_such_audit_module` followed by an otherwise valid main checked with exit 0 in the reference compiler. The self-hosted checker rejected it. `src/lib.rs:132-152` silently skips unresolved or unreadable imports. `src/lib.rs:222-237` searches ancestors of the supplied base path. From the repository root `"$A/original/stone" --json check --prove --no-cache engine/petra/games/sanctum3d/main.stone` returned 0. From its directory the same command on `main.stone` returned 1 with `unknown_type` for `Mesh3D`, and `--json test main.stone` also returned 1. See `engine/petra/games/sanctum3d/main.stone:27`. Resolve imports relative to canonical entry and package roots. Report failures at the import, including attempted paths.

### P1-2 · VM cost on aggregate values

A scratch microbenchmark built `Vec<Cell>` with `struct Cell { n: i64 }` by pushing one element per iteration. It then either stopped or read every `rows[i].n` and checked the sum. `python3 "$A/vmscale.py"` ran `"$S" run "$A/cases/scan.stone"` three times per size and variant. All 30 processes returned 0, including the 64-cell baseline. Medians use child user plus system CPU time, so they are less sensitive to time spent off CPU.

| Cells | Build only, ms | Build and scan, ms |
|---:|---:|---:|
| 128 | 10.078 | 14.516 |
| 256 | 26.589 | 47.038 |
| 512 | 98.176 | 189.488 |
| 1,024 | 457.619 | 844.617 |

`src/vm.rs:257-280` derives deep cloning for nested aggregate values. Local reads call `.cloned()` in `src/vm.rs:4003-4011`. Field/index expressions evaluate the base before selecting a value (`src/vm.rs:3197-3204`, `src/vm.rs:3246-3254`). Assignment re-evaluates and writes back aggregates (`src/vm.rs:2943-2990`). This is consistent with the steep scaling measured here and matters for loops like `engine/petra/render3d/mesh3d.stone:1600-1602` and `pkg/ui/ui.stone:852-890`. It does not establish the complete time breakdown of those applications. Profile borrowed reads and copy-on-write or place-based mutation against existing ownership tests.

### P1-3 · The verifier treats incomplete search as success

```stone
verify "three steps" {
    state n: i64 = 0
    action inc when n < 3 { n += 1 }
    invariant { n < 3 }
    max_states = 2
}
```

`"$S" verify "$p"` and `"$S" --json verify "$p"` exited 0 at cap 2. The human summary said `[VERIFIED]` and JSON gave `ok:true` and `passed:true`. Only a message string qualified the result. Raising just the cap to 4 produced exit 1 in both modes, four states, and the human trace `inc -> inc -> inc`. JSON did not include the trace or final state.

`src/vm.rs:2111-2170` checks the initial state and sets up a FIFO search. `src/vm.rs:2251-2297` handles new states, the limit and the success result. `src/vm.rs:8355-8364` builds the visited key. `src/cli.rs:478-516` reduces the result for the CLI. Return distinct **complete**, **violated**, and **inconclusive** statuses with a machine-readable reason, frontier size, trace and final state. A strict CI run should fail on incomplete exploration. Check that interesting actions are reachable as well as checking invariants.

**This occurs in the shipped corpus.** The model at `pkg/cache/cache.stone:310-412` includes a monotonically increasing eviction count in its state key. Its original search stopped at 512. On a scratch copy changing only `max_states = 512` to `max_states = 2048`, `"$A/original/stone" --json verify "$A/cases/cache-2048.stone"` returned 0 with the same limit message at 2,048. A second diagnostic copy replaced `evictions += 1` with `evictions = 1`, treating the counter as an “ever evicted” flag. `"$A/original/stone" --json verify "$A/cases/cache-flag.stone"` returned 0 after exhausting 30 states. This illustrates a finite abstraction for the capacity invariants. The exact counter and overflow behavior require their own specification. Neither experiment changes the corpus counts.


## Direct native emission and bootstrap

### Six binaries, two live executions

The six empty-environment builds used the supplied tools at the project root. Each of these commands exited **0**.

```sh
env -i ./target/release/stone build --emit elf   "$F" -o "$O/ref.elf"
env -i ./target/release/stone build --emit pe    "$F" -o "$O/ref.pe"
env -i ./target/release/stone build --emit macho "$F" -o "$O/ref.macho"
env -i ./bootstrap/bin/stonec emit-elf   "$F" "$O/self.elf"
env -i ./bootstrap/bin/stonec emit-pe    "$F" "$O/self.pe"
env -i ./bootstrap/bin/stonec emit-macho "$F" "$O/self.macho"
```

| Format | Reference | Self-hosted | Verified structure |
|---|---:|---:|---|
| Linux ELF64 | 1,050 B | 1,080 B | `7f 45 4c 46 02 01 01`, x86-64, one RX load segment, entry `0x400078`. No dynamic interpreter. |
| Windows PE32+ | 2,048 B | 2,048 B | `4d 5a`, `50 45 00 00` at offset 128, machine `0x8664`, optional magic `0x020b`. Only `KERNEL32.dll` imports for `GetStdHandle`, `WriteFile`, `ExitProcess`. |
| macOS Mach-O | 4,294 B | 4,244 B | `cf fa ed fe`, x86-64, `LC_MAIN` entry offset 720, `/usr/lib/libSystem.B.dylib`. Embedded ad-hoc signature SuperBlob `fa de 0c c0`. |

| Further command or check | Exit | Result |
|---|---:|---|
| `file "$f"` and `od -An -tx1 -N16 "$f"` for each binary, `readelf -lW "$f"` on both ELFs | 0 | Matched the headers above. |
| `llvm-readobj --coff-imports "$f"` on both PEs, `llvm-objdump --macho --dylibs-used --private-headers "$f"` on both Mach-O files | 0 | System imports and load commands as above. |
| `python3 "$A/formats.py"` | 0 | Parsed PE offsets and Mach-O load commands. Recomputed SHA-256 over the CodeDirectory's 4 KiB code pages up to the code limit. Both reference slots and the one self-hosted slot matched. |
| `ldd ./ref.elf` and `ldd ./self.elf` from `$O` | 1 each | Expected diagnostic `not a dynamic executable`. |
| `env -i ./ref.elf` and `env -i ./self.elf` from `$O` | 0 each | Equal output. `fib(25)=75025`, `safe_div(144,12)=12`, `sum_squares(10)=385`. |
| `bash "$A/minroot.sh"` | 0 | Six additional builds in Bubblewrap and six byte-identical `cmp` results. |

The empty environment alone cannot exclude tools at absolute paths. The second run used `bwrap --clearenv --die-with-parent` with read-only bindings for the two compiler binaries, the input, and only four loader/runtime files from `/lib64` (`ld-linux-x86-64.so.2`, `libc.so.6`, `libm.so.6`, `libgcc_s.so.1`). It exposed a writable output directory. No shell, assembler, compiler or linker was present in the namespace. This strongly supports **tool-free emission of this input**. The reference tool itself links libc, libm and libgcc_s. The supplied self-hosted tool links libc and libm.

The Mach-O signature offsets and lengths were 4112/182 B and 4096/148 B, with CodeDirectory flags `0x20002`. Internal hash consistency establishes neither publisher identity nor acceptance by Apple policy. This Linux review did not run Windows 11, macOS, PowerShell, Apple `codesign` or the historical three-host benchmarks advertised at `promo/index.html:185-195`. Historical claims need retained native CI output tied to these binary hashes.

### Target boundaries

The reference tool reported 0.17, 0.13 and 0.16 ms for its ELF, PE and Mach-O emission phases, respectively. File loading and checking precede the timer (`src/cli.rs:660-680`, `src/cli.rs:733-776`). The ELF sample contains 120 B of headers, 798 B of code and 132 B of data. Sizes are sample measurements.

`src/codegen_x64.rs:165-226`, `src/codegen_x64.rs:2160`, `src/codegen_x64.rs:2262` and `src/codegen_x64.rs:2491` show the direct backend's restricted language and runtime. Arithmetic, control flow, literal text and basic output work. General heap/collection operations, arbitrary FFI and full application facilities require a broader backend. The normal C path invokes an external compiler with release options including `-O3 -march=native` (`src/codegen_c.rs:438-454`). The LLVM path invokes `opt`, `llc` and `wasm-ld` (`src/codegen_llvm.rs:263-321`).

**P1.** Some direct diagnostics recommend “default `--emit exe`”. `"$S" build --emit exe "$F" -o "$O/format-exe"` exited 0 and produced a 2,048 B Windows PE on Linux. `"$S" build --emit typo "$F" -o "$O/format-typo"` also exited 0, invoked the C path and produced a 41,736 B dynamic Linux PIE. See `src/cli.rs:614`, `src/cli.rs:733-739` and `src/cli.rs:812-818`. Reject unknown targets. Recommend plain `stone build` for the full native backend. State the target and tool dependencies in diagnostics.

### Fixed point and remaining language gap

| Command | Exit | Result |
|---|---:|---|
| `PATH=/home/linuxbrew/.linuxbrew/bin:/usr/bin:/bin CC=clang sh bootstrap/build-standalone.sh -o "$O/stonec-clang"` | 0 | 96.17 s. No Rust on PATH. 519,992 B executable, SHA-256 `5f33763500aee4316b368cd8386052db2907a79022adfbefec8e2f4aa508bc7d`, identical to the supplied tool. |
| `PATH=/home/linuxbrew/.linuxbrew/bin:/usr/bin:/bin CC=gcc sh bootstrap/build-standalone.sh -o "$O/stonec-gcc"` | 0 | 134.56 s. No Rust on PATH. 399,232 B executable. Same emitted C fixed point. |
| `./compiler-stone/bootstrap.sh` | 0 | Ran separately with Rust as Stage 0. All six stages succeeded. Same generated C digest. |
| `./bootstrap/stone-standalone build compiler-stone/examples/wasm_math.stone --emit wasm -o "$O/math.wasm"` | 0 | 4,203 B IR, two of two checks removed, 271 B WASM. Node loaded it with zero imports and returned 75025, 12, 55 and 12 for `fib(25)`, `safe_div(144,12)`, `sum_to(10)` and `gcd(168,108)`. |

**Seed C = Stage 2 C = Stage 3 C**, 1,334,169 bytes each, SHA-256 `b12e29c9841381ba0f3684faed5de544853fe5e422a80916ac063446644f6954`. The equality concerns generated C text. Clang and GCC generate different executables. This proves the compiler can rebuild its own implementation from this seed and reproduce the C. It leaves semantic equivalence to the reference compiler and the trustworthiness of the initial toolchain as separate questions.

- `bootstrap/build-standalone.sh:55-70` and `bootstrap/build-standalone.sh:116-139` require a C11 compiler to build the seed and next executable, then diff both C stages and the seed. `bootstrap/build-standalone.sh:150-169` makes external WASM tooling conditional. `bootstrap/build-standalone.sh:175-202` emits three formats in an empty environment and reads a sample-specific Mach-O signature offset. `bootstrap/build-standalone.sh:210-262` has host-dependent checks. Parse the load command and require native signature verification on macOS CI.
- `bootstrap/build-standalone.ps1:48-82` and `bootstrap/build-standalone.ps1:100-144` cover C compiler selection, native process exits and stage hashes. `bootstrap/build-standalone.ps1:159-218` exercises PE natively on Windows, with lighter IR/Mach-O checks and no equivalent of the isolated environment above. PowerShell coverage here is source inspection. `compiler-stone/bootstrap.sh:25-49` and `compiler-stone/bootstrap.sh:59-76` describe the Rust-seeded route. `bootstrap/stone-standalone:51-84` distinguishes native C, direct and external LLVM modes.
- The 9,007-line `compiler-stone/main.stone` contains actual parsing, checking and emitters (`compiler-stone/main.stone:2521-2588`, `compiler-stone/main.stone:3172-3205`, `compiler-stone/main.stone:4909`, `compiler-stone/main.stone:6162`, `compiler-stone/main.stone:7724`, `compiler-stone/main.stone:7800`, `compiler-stone/main.stone:8082`). Self-check reported 178 functions, 22 structs, 129 constants, 12 tests, 60 sanctuary functions, five proven checks and two guarded. The reference reported 67 proven, 828 guarded, 25 eligible for the same source. `compiler-stone/README.md:7` and `compiler-stone/README.md:58-66` still describe 6,665 lines, 1,056,113 B C and an obsolete `ab5ad3ff…` hash.

### P1 · Self-hosted acceptance and generated code quality

Of 97 entry points, the following **eight** passed `stonec check`. This deliberately uses the whole project as the denominator. Many files exercise features outside the bootstrap subset. Coverage within a defined subset should be measured separately.

| Accepted source | C syntax | WASM-target LLVM verification |
|---|---|---|
| `canon/text.stone` | Pass | Fail, pointer stored as integer |
| `compiler-stone/examples/cathedral_math.stone` | Pass | Pass |
| `compiler-stone/examples/hello_cathedral.stone` | Pass | Fail, integer returned as pointer |
| `compiler-stone/examples/native_hello.stone` | Pass | Pass |
| `compiler-stone/examples/wasm_math.stone` | Pass | Pass, math executed |
| `compiler-stone/main.stone` | Pass | Fail, pointer stored as integer |
| `opus/lithophone/wasm_kernel.stone` | Pass | Pass, semantic failure below |
| `suites/cathedral-cli/scribe.stone` | Pass | Fail, pointer stored as integer |

`stonec check` also accepted `pub fn main() -> i64 { "stone" }` and a moved `Boxed { name: str }` read again as `b.name` after `take(move b)`. The reference rejected them with `type_mismatch` and `double_move`. Conversely, the self-hosted checker rejected the linear, deferred-cleanup and model examples. It should be advertised as a bootstrap compiler with explicit supported syntax and checking guarantees.

**A valid module can still be wrong.** `./bootstrap/stone-standalone build opus/lithophone/wasm_kernel.stone --emit wasm -o "$O/self-kernel.wasm"` exited 0 and produced a 26,608 B, zero-import module. `timeout 30 node "$A/selfkernel.mjs"` exited 1 on the first far-field assertion. `timeout 30 node "$A/diff.cjs"` exited 0 comparing both builds. For `sdf_scene(5,5,5,0,0,0)` the reference returned 5.688432786252422 and the self-hosted module returned 1.0234. At morph 1 they returned 6.208915494495972 and −0.15032. Modal frequencies and the voice clamp agreed.

```stone
@export
pub fn root(x: f64) -> f64 { x.sqrt() }
@export
pub fn down(x: f64) -> f64 { x.floor() }
```

The reduced case built successfully with both `"$S" build --emit wasm` and `./bootstrap/stone-standalone build … --emit wasm`. Node returned `3, 3` from the reference and `9, 3.75` from the self-hosted build for `root(9)` and `down(3.75)`. The method fallback in `compiler-stone/main.stone:5677-5699` returns the receiver. The reference kernel IR contained 24 calls to `llvm.sqrt.f64` and three to `llvm.floor.f64`. The self-hosted IR contained none. Reject unsupported methods, implement the intrinsics, require LLVM verification before reporting success, and run real exported-function comparisons. The shipped Lithophone module matches the **reference** output.


## Runtime, memory and security engineering

### Deterministic drops and the tracing fallback

`cargo tree --locked` returned 0 and listed only `stone v0.1.0`. This confirms the lack of external Rust crates in this snapshot. Release builds still use host compiler and platform libraries. The C runtime uses reference counting and scope cleanup with a separate mark-and-sweep collector. See `src/codegen_c.rs:7266-7267`, `src/codegen_c.rs:7392`, `src/codegen_c.rs:7746-7759` and `src/codegen_c.rs:7815-7845`. Its starting threshold is 64 MiB, then it scales with surviving live bytes.

| Native workload | Deterministic drops | Peak live B | GC sweeps |
|---|---:|---:|---:|
| 200k churn under `cargo test`, measured peak RSS 2,116 KiB | 4,200,001 | 1,992 | 0 |
| `pkg/pqc/pqc.stone` self-check | 91,310 | 108,745 | 0 |
| Petra showcases | 1,151 | 62,918,187 | 0 |
| Cathedral Studio | 281,744 | 23,857,601 | 0 |
| Lithophone full render | 2,982 | 117,444,912 | **1** |
| Reduced retained-strings program | 94 | 152,049,713 | **2** |

For the last row, I compiled this source with `"$S" build --release "$A/cases/retained.stone" -o "$O/retained"` and ran `env STONE_MEM_STATS=1 "$O/retained"`. Both exited 0.

```stone
pub fn main() -> u8 {
    let mut pad = "x"
    for i in 0..20 { pad = pad + pad }
    let mut keep: Vec<str> = Vec.new()
    for i in 0..72 { keep.push("${pad}${i}") }
    assert keep.len() == 72
    assert keep[0].len() == 1048577
    0
}
```

**P1.** Publish the actual memory-management design and report measured counters per workload. Remove the literal “0 GC sweeps” in `opus/lithophone/main.stone:1369`. Peak runtime-tracked live bytes and operating-system RSS are different measures. The ASan/LSan/UBSan probe in `tests/native_memory_leak.rs:682-861` passed its exercised C cases. This does not imply all 230 tests ran under sanitizers. Keep regression workloads on both sides of the first sweep and include roots retained across closures, defers and error propagation.

### AES-GCM and randomness

- The focused run observed 12/12 AES-128/256-GCM vectors on Clang and GCC, including hardware SSE2/SSSE3 variants and the software build. All 2,646 sampled hardware/software comparisons matched. The 16 MiB benchmark measured **440.18 MiB/s** hardware and **0.20 MiB/s** software. The tags matched. Sanitized hardware and software driver checks passed. See `tests/aesni_hw_accel.rs:649-710`, `tests/aesni_hw_accel.rs:715-758`, `tests/aesni_hw_accel.rs:764-815` and `tests/aesni_hw_accel.rs:848-869`. Throughput and ratios are especially sensitive to load.
- `src/runtime_aesni.rs:23-37` implements explicit wiping and a fixed-length comparison. The decryption paths at `src/runtime_aesni.rs:531-574` and `src/runtime_aesni.rs:988-999` authenticate and clear output on failure. Key schedules are cleared in the wrappers. `src/runtime_aesni.rs:63-70` selects acceleration by architecture and compile-time feature macros. A build made with `-march=native` can require the build host's CPU features. Ship a baseline plus feature dispatch or document the CPU minimum.
- Successful parity tests do not establish constant-time behavior. The separate VM path includes table-indexed AES operations (`src/vm.rs:8609`, `src/vm.rs:8633-8636`, `src/vm.rs:8674`). There was no side-channel measurement, audit of all optimized machine code, or proof of end-to-end key erasure. Scope claims to the exact implementation and build.
- **P0-5, source finding.** `src/vm.rs:7533-7550` allows both `PqCrypto` and `MockCrypto` to enter the same `xorshift64star` byte generator if the live OS read fails. `src/vm.rs:8832-8843` only tries `/dev/urandom`. This is particularly relevant for non-Unix VM use. Require an explicit entropy error for the live provider, restrict deterministic generation to a declared mock, and test platform-specific failure handling. The native path has OS-specific APIs (`src/codegen_c.rs:7028-7071`, `src/codegen_c.rs:11849-11851`) and explicit wipes (`src/codegen_c.rs:11700-11716`). The VM failure condition was identified through source review.

### ML-KEM-768, the Stone package and assurance scope

The tests include fixed hash and MAC expectations, KEM round trips and VM/native compatibility (`tests/audited_crypto_tls_zstd.rs:179-263`, `tests/audited_crypto_tls_zstd.rs:425-479`, `tests/audited_crypto_tls_zstd.rs:533-556`). To avoid relying solely on two implementations agreeing with each other, I checked public [NIST ACVP](https://github.com/usnistgov/ACVP-Server) expected outputs for [FIPS 203](https://csrc.nist.gov/pubs/fips/203/final).

| Implementation tested with the same vectors | Key generation | Encapsulation | Decapsulation |
|---|---:|---:|---:|
| VM helpers, `src/vm.rs:9375-9407` | 25/25 | 25/25 | 10/10 |
| Generated C helpers, `src/codegen_c.rs:12356-12379` | 25/25 | 25/25 | 10/10 |
| Stone package, `pkg/pqc/pqc.stone:1142`, `pkg/pqc/pqc.stone:1197`, `pkg/pqc/pqc.stone:1219` | 25/25 | 25/25 | 10/10 |

**Vector provenance and repeat procedure.** Decode the named hexadecimal fields in test order, concatenate records and compare the returned bytes to the expected fields. This produced 184,800 B of fixture data. The following hashes pin the files retrieved for this review. The standalone drivers were temporary and are not packaged with this report.

- [NIST keyGen internalProjection.json](https://raw.githubusercontent.com/usnistgov/ACVP-Server/master/gen-val/json-files/ML-KEM-keyGen-FIPS203/internalProjection.json), SHA-256 `1708c2d54d17a53577cd56694c002ef7a6687baaf05d567a077fee770a56d713`. Group 2, cases 26–50, fields `d,z,ek,dk`.
- [NIST encapDecap internalProjection.json](https://raw.githubusercontent.com/usnistgov/ACVP-Server/master/gen-val/json-files/ML-KEM-encapDecap-FIPS203/internalProjection.json), SHA-256 `42d4cf0816c9998fd43259ffd28773944be096a94dff2140346fa3f6de75f055`. Group 2, cases 26–50, fields `ek,m,c,k`. Group 5, cases 86–95, fields `dk,c,k`. Separate key-check groups 9 and 10 were outside this comparison.

| Commands in `$A/vectors` unless specified | Exits | Result |
|---|---|---|
| `clang -std=c11 -O2 -march=native kat.c -lm -o "$O/kat-c"`, `"$O/kat-c" < vectors.bin` | 0, 0 | Driver included the generated Lithophone C with its main renamed. 60/60 exact. |
| `rustc --edition 2024 --crate-type bin rs/lib.rs -o "$O/kat-vm"`, `"$O/kat-vm" < vectors.bin` | 0, 0 | Scratch Rust source copy with a driver calling the unchanged VM helpers. 60/60 exact. |
| `"$A/tree/target/release/stone" build --release kat.stone -o "$O/kat-stone"`, `"$O/kat-stone"` | 0, 0 | Package helper definitions through line 1681 plus a file-reading comparison driver in scratch. 60/60 exact. |
| From the snapshot root, `"$S" build --release pkg/pqc/pqc.stone -o "$O/pqc"`, `env STONE_MEM_STATS=1 "$O/pqc"`, `ldd "$O/pqc"` | 0, 0, 0 | Unchanged 405,808 B native application, 41/225 checks removed, self-check successful, libc and libm. |

These are 60 distinct cases run three ways. They do not constitute NIST validation, validation of another parameter set, or a side-channel review. `pkg/pqc/pqc.stone:3-19` and `pkg/crypto/crypto.stone:3-14` appropriately disclose unaudited reference code. The test filename `audited_crypto_tls_zstd.rs` should not be used as an audit credential. The reference to a root security policy in those files and `pkg/jwt/jwt.stone:11` points to an absent `SECURITY.md`.

The four-leaf XMSS-style example uses a caller-provided leaf index (`pkg/pqc/pqc.stone:1529`). Its model discusses single use (`pkg/pqc/pqc.stone:1593`). Real deployments need persistent, atomic, rollback-resistant state and explicit key exhaustion handling. Document this as an educational construction pending dedicated review. [NIST SP 800-208](https://csrc.nist.gov/pubs/sp/800/208/final) gives the relevant stateful-signature guidance.

### TLS 1.3

The focused test used the public C implementation with OS trust roots. Both live sites negotiated **X25519MLKEM768** and **TLS_AES_256_GCM_SHA384**. Cloudflare returned `HTTP/1.1 301` and example.com returned `HTTP/1.1 200`. The test explicitly requires the hybrid group from Cloudflare. A site policy change, lack of network access or different CA bundle can affect the result (`tests/tls13_public_interop.rs:1025-1058`).

- The local OpenSSL server tests exercised RSA-2048, ECDSA P-256 and P-384, both AES-128 and AES-256 suites across those cases, and classical X25519. All three rejected a wrong hostname and an untrusted CA. SHA-384, X25519, TLS key-derivation and hostname checks also passed (`tests/tls13_public_interop.rs:933-1021`, `tests/tls13_public_interop.rs:1062-1123`).
- I separately compiled a Stone `main` under `entrust { PqTls, LiveStdio }` calling `Tls.connect_https_get(host,443,"/")` for `example.com` and `cloudflare.com`, catching `TlsError` and printing either result. `"$S" build --release "$A/cases/web.stone" -o "$O/web"`, `timeout 90 "$O/web"` and `ldd "$O/web"` all exited 0. The 203,240 B client returned 200 and 301 respectively and linked libc and libm. `"$S" run "$A/cases/web.stone"` exited 0 because both errors were caught. The VM reported “requires a live PQ-TLS native socket” twice (`src/vm.rs:7912-7921`). The native wrapper at `src/codegen_c.rs:13002-13040` invokes the actual HTTPS client.
- `src/runtime_tls13.rs:1616-1663` and `src/runtime_tls13.rs:1672-1730` implement local trust loading and certificate checks. `src/runtime_tls13.rs:2013`, `src/runtime_tls13.rs:2054` and `src/runtime_tls13.rs:2463-2485` support both hybrid and classic negotiation. Distinguish [RFC 8446 TLS 1.3](https://www.rfc-editor.org/rfc/rfc8446.html) from the [IANA named group](https://www.iana.org/assignments/tls-parameters/tls-parameters.xhtml#tls-parameters-8) `0x11ec` (4588). A successful HTTPS request alone does not promise a hybrid group or post-quantum authentication.
- Keep the wire client separate in documentation from `pkg/tls/tls.stone:1-18` and the custom echo exercise in `tests/audited_crypto_tls_zstd.rs:561-599`. Cathedral Studio calls `Tls.loopback_handshake` at `opus/cathedral-studio/main.stone:1619`. This is not an independent Internet peer. A production claim requires dedicated certificate, state-machine and interoperability review. Provide an explicit require-hybrid policy and report the negotiated group to the caller.

### Zstandard

`src/runtime_zstd.rs:1-20` implements a Rust codec and embedded C11. The encoder clamps levels to 1–19 and groups search budgets (`src/runtime_zstd.rs:1652-1663`). The decoder supports multiple frames and skippable frames, with a 64 MiB output cap (`src/runtime_zstd.rs:20`, `src/runtime_zstd.rs:2005`) and explicit rejection of unsupported nonzero dictionary IDs (`src/runtime_zstd.rs:1405`, `src/runtime_zstd.rs:3159`). Describe it as a tested [RFC 8878](https://www.rfc-editor.org/rfc/rfc8878.html) profile and document the limits and legacy STZ2 fallback separately.

- `tests/zstd_rfc8878_interop.rs:289-330` exercised eight payloads at 1, 3 and 9. Rust and C produced matching frames that the reference CLI decoded. `tests/zstd_rfc8878_interop.rs:390-462` included 55 reverse-direction vectors. The focused test logged 10,000 identical bytes → 15 B (666.67×), 5,000 repeated “Stone” bytes → 27 B (185.19×), README 12,356 → 7,375 B and pseudorandom 20,000 → 20,014 B. Framing can expand incompressible data.
- `python3 "$A/levels.py"` exited 0. For each level 1–19, I used each of `target/tmp/stone_zstd_clang_o2` and `target/tmp/stone_zstd_gcc_o2` with `compress "$level"` and `decompress`, pairing them with `zstd -q -d -c` and `zstd -q -c "-$level" --check` respectively. The input was 147,456 B of the repeated README, 32,768 bytes from Python `random.Random(0).randbytes` and 128 repetitions of byte values 0–255. All **76** cross-decoding comparisons matched the original 212,992 bytes. GCC and Clang produced identical Stone frames at each level. **0/19** compressed frames equaled reference-encoder bytes. Different valid encodings are expected.
- `ldd target/tmp/stone_zstd_clang_o2 target/tmp/stone_zstd_gcc_o2` returned 0 and listed only libc beyond the loader/vDSO. No inspected Stone application required OpenSSL or libzstd in its Linux dynamic dependencies. This observation is scoped to the tested binaries. Independent reference tools are necessary for the interop tests. Replace the machine-specific `/home/bazzite/miniconda3/bin/zstd` in `tests/zstd_rfc8878_interop.rs:11` with a configurable executable plus version reporting.


### Independent checks on six more packages

These checks distinguish interoperability with an outside implementation from self-round-trips. I compiled small Stone entry points importing unchanged package copies under the temporary workspace. Each driver ran `"$A/original/stone" check --no-cache probe.stone`, `"$A/original/stone" build --release probe.stone -o probe` and `./probe`. Reverse archive readers used `read.stone` and `readprobe`. All checks, builds and process exits were 0. The drivers captured format errors as data, so the actual read results matter.

| Experiment | Independent result |
|---|---|
| `python3 "$A/interop.py"` and `python3 "$A/reverse.py"`, both exit 0 | Stored ZIP (method 0), USTAR, zlib stored blocks and LZ4 frames passed **both directions** on a 2,818 B text/binary fixture. Python `zipfile`, `tarfile`, `zlib` and CLI LZ4 1.9.4 supplied the peers. All eight decoded payloads matched the source bytes. |
| Same compressor probe | Python zlib rejected the separate `zlib_lzss_compress` variant with “invalid stored block lengths”. Its bespoke mode byte and LZSS payload at `pkg/compress/compress.stone:463-484` differ from the stored-block implementation at `pkg/compress/compress.stone:356-400`. Clearly label it as a private format. |
| `clang -std=c11 spvcheck.c -lSPIRV-Tools -o spvcheck` in the scratch standards directory, then `python3 -B "$A/standards.py"`, both exit 0 | The built-in validator and the installed Khronos SPIRV-Tools v2026.2 `spvValidateBinary` with `SPV_ENV_UNIVERSAL_1_3` accepted all three generated shaders, fragment 948 B, vertex 664 B and compute 536 B. The [matching Khronos C API](https://raw.githubusercontent.com/KhronosGroup/SPIRV-Tools/v2026.2/include/spirv-tools/libspirv.h) was used for the driver. The WGSL inputs came from `pkg/shader/shader.stone:2319-2339` and `pkg/shader/shader.stone:2417-2443`. Structural validation is separate from GPU rendering and Vulkan-specific rules. |
| Same standards driver with DuckDB 2.0.1 in scratch | **Neither Parquet direction interoperated.** Stone read its own 528 B, six-row sample from `pkg/parquet/parquet.stone:1084-1124`. DuckDB rejected it with `TProtocolException: Invalid data`. DuckDB read back its own 265 B uncompressed six-row, single-BIGINT file. Stone returned “truncated UTF-8 string in parquet” for that file. |

For the archive fixture I used 50 copies of the UTF-8 line `Stone 0.2 test row | camera | 1234567890` followed by LF on every line, then three copies of byte values 0 through 255. SHA-256 was `0f8fe7e7f97330400e704a98137463a20e4443cb330c8418e09e8a47fb8065cb`. See `pkg/zip/zip.stone:369-403`, `pkg/tar/tar.stone:353-372` and `pkg/lz4/lz4.stone:450-496`.

The Parquet peer command used `COPY (SELECT i::BIGINT AS id FROM range(101,107) t(i)) TO 'duckdb.parquet' (FORMAT PARQUET, COMPRESSION UNCOMPRESSED)` and `SELECT * FROM read_parquet(?)`. DuckDB was installed only into disposable storage with `python3 -m pip install --disable-pip-version-check --only-binary=:all: --no-cache-dir --no-deps --target "$A/duckdb" duckdb` (exit 0), then exposed on PYTHONPATH. The bespoke footer at `pkg/parquet/parquet.stone:732-766` uses a different encoding from [Apache Parquet's compact Thrift metadata](https://parquet.apache.org/docs/file-format/metadata/). The package's own “Parquet-Style” description is appropriate. Give `site/index.html:2944` and `promo/media-kit/README.md:63` the same qualification.

## Applications and supplied artifacts

### Checks, tests, models and native execution

The three requested source paths all returned **0** for `--json check --prove --no-cache`, `--json test` and `--json verify`. Proof totals differ from backend counters because a backend counts only the checks it emits or removes.

| Source | Proven / guarded / disproven / eligible | Tests | Models and explored states |
|---|---|---:|---|
| `examples/petra_showcases.stone` | 10 / 150 / 0 / 10 | **0** | None |
| `opus/lithophone/wasm_kernel.stone` | 19 / 51 / 0 / 19 | 4 | None |
| `opus/lithophone/main.stone` | 40 / 99 / 0 / 40 | 4 | Two, 40 + 10 |
| `pkg/pqc/pqc.stone` | 350 / 320 / 0 / 190 | 8 | One, 12 |
| `opus/cathedral-studio/main.stone` | 222 / 291 / 0 / 169 | 10 | Two, 200 + 10 |

| Command | Exit | Evidence |
|---|---:|---|
| `"$S" build --release examples/petra_showcases.stone -o "$A/petra/petra_showcases"` | 0 | 269,856 B, 10/66 checks removed. |
| `env STONE_MEM_STATS=1 bwrap --ro-bind / / --bind "$A/petra" /tmp --dev /dev --proc /proc --chdir /tmp /tmp/petra_showcases` | 0 | Redirected the program's fixed `/tmp` output paths to private storage. Three 640×400 PPMs in 1,151.98 ms total. |
| `"$A/original/stone" build --release opus/lithophone/main.stone -o "$O/lithophone"` | 0 | 448,384 B, 13/53 checks removed. |
| `env STONE_MEM_STATS=1 "$O/lithophone"` in `$A/studio` | 0 | Private output tree with shipped kernel copied under `opus/lithophone/web`. Total 403,452 ms, including 392,405 ms for animation and 916 ms for audio. |
| `python3 "$A/compare.py"` | 0 | Pillow RGB comparisons, Python WAV inspection, frame dimensions and uniqueness, capsule field lengths, fingerprints and paired JSON consistency. |
| `"$A/original/stone" build --emit wasm opus/lithophone/wasm_kernel.stone -o "$O/kernel.wasm"` | 0 | Six of six reported guards removed, byte-identical to the shipped WASM. |
| `"$S" build --emit wasm opus/sanctum-playable/wasm_engine.stone -o "$O/sanctum.wasm"`, `cmp "$O/sanctum.wasm" opus/sanctum-playable/web/sanctum_engine.wasm` | 0, 0 | 6,330 B, one of one, byte-identical. |
| `node "$A/wasm.mjs"` | 0 | Validated, compiled and instantiated the shipped, embedded and rebuilt Lithophone modules, self-hosted math and Sanctum with empty imports. |
| `"$S" build --release opus/cathedral-studio/main.stone -o "$O/cathedral"`, `env STONE_MEM_STATS=1 "$O/cathedral" --out-dir outputs` in a private run directory | 0, 0 | 1,128,416 B, 102/186 checks removed. 640×400 output, 70,560 audio samples, HTML and a 2-page, 11,687 B PDF 1.4 confirmed via `pdfinfo`. |
| `ldd "$A/petra/petra_showcases"`, `ldd "$O/lithophone"` and `ldd "$O/cathedral"` | 0 each | Only libc and libm beyond loader/vDSO. |

**Petra.** The runner at `examples/petra_showcases.stone:2302-2351` reported 5,002 triangles, 1,590 drawn, 193,613 depth-buffered pixels in 781.225 ms. It cast 640 DDA rays in 162.432 ms and integrated four bodies for 1,045 RK4 steps with a reported energy drift of 0.002751529 ppm in 208.324 ms. Pixel comparison to the supplied PNGs matched terrain and orbital RGB exactly. The only raycast difference lay within the FPS display at bounding box `[394,371,561,378)`, consistent with `examples/petra_showcases.stone:1611-1619`. This native run provides evidence the zero-test `stone test` result cannot give.

**Lithophone.** The two 960×540 hero images and the 1,600×320 gallery matched decoded PNG pixels exactly. The 576,044 B mono 16-bit WAV matched byte for byte, with 288,000 samples at 48 kHz. The render produced 180 distinct 512×288 PPM frames, in accordance with `opus/lithophone/main.stone:1308-1314`. The supplied movie is a separate 1,280×720 H.264/AAC encode, 180 frames over six seconds at 30 fps. The comparison checked stream metadata and rendered source frames. It does not assert frame-by-frame identity of the encoded movie.

**WASM.** SHA-256 of the supplied and rebuilt Lithophone binaries and decoded inline fallback was `49531aafb454b2b85e0b25b7038e59a10f69c5f99678dd218e3547cd7f075cf0`. Each exposed 41 exports including 39 functions, with zero imports. The Node probe reproduced near/far SDF checks, five hit cases and one miss, modal ordering, `clamp_voices(100n) == 8n` and `safe_div_i64(144n,12n) == 12n`. Five morph samples returned distinct RGB values `d4c98c`, `e9e4d8`, `bbab8d`, `bdaf7c`, `e2d9c4`. See `opus/lithophone/wasm_kernel.stone:980-1018` and `opus/lithophone/web/index.html:467`, `opus/lithophone/web/index.html:535-542`. A minimal repeatable probe from the project root follows.

```js
const b = require("node:fs").readFileSync("opus/lithophone/web/lithophone_kernel.wasm")
const m = new WebAssembly.Module(b)
const e = new WebAssembly.Instance(m, {}).exports
const assert = require("node:assert/strict")
assert.equal(WebAssembly.Module.imports(m).length, 0)
assert.equal(e.clamp_voices(100n), 8n)
for (let i = 0; i < 5; i++) assert(e.sdf_scene(5,5,5,i,0,0) > 3)
```

**Cathedral Studio.** The default 5,000-iteration run measured 34,629 dispatches/s (28.87 µs each), 660 ms total application time, eight successful AEAD checks and eight valid Merkle proofs. `opus/cathedral-studio/main.stone:3046-3078` cycles through five in-memory request strings and checks a precomputed proof on each iteration. It does not measure sockets, network latency or sustained concurrent client throughput. Scope `README.md:109` accordingly. The application's “OpenSSL Merkle” output label also conflicts with the observed native dependency set.

### P1 · What the time capsule authenticates

The shipped `opus/lithophone/out/lithophone_capsule.stcaps` measured **9,860 B**, SHA-256 `875b9a4bcdb87889aab0f32af5479d278d65485e3db426a93ce2963a3f34033e`. I checked the armor delimiters, decoded hex field lengths, and matched the root and two public-key fingerprints to the paired `capsule_manifest.json`. Both manifests contained eight true self-check fields. Both runs reported 648 → 643 Zstd bytes, a 12 B nonce, 1,088 B KEM ciphertext, 1,286 B sealed payload plus 16 B tag and a 2,144 B signature. The compressed bytes are carried as hex text in the sealing operation. A fresh run produced new key fingerprints and the same root, `00b06c9b6ff40b3352d8b6c541a77a5430f4d3ead48b3a48134e3eb911898e19`.

The distinction between a functioning demo and independent archive verification matters here.

1. `opus/lithophone/main.stone:1318-1324` hashes three pixel values per hero (indices 0, 50,000 and 250,000), two audio samples (10,000 and 120,000), metadata and a Boolean for WASM presence. The actual WASM bytes, complete images, full WAV, gallery and video are outside that commitment. The same root can describe different media.
2. `opus/lithophone/main.stone:955-970` and `opus/lithophone/main.stone:996-1018` exercise the first Merkle leaf and assemble metadata. `opus/lithophone/main.stone:1050-1063` and `opus/lithophone/main.stone:1083-1111` perform encryption/signature checks with freshly available keys. The exported fingerprints alone cannot serve as the public verification key or supply recipient recovery. The unit tests at `opus/lithophone/main.stone:1406-1418` exercise a fresh construction. **I confirmed the archive structure. I could not independently authenticate its signature or decrypt the saved contents from the supplied artifacts.**
3. Writes at `opus/lithophone/main.stone:1325-1329` and `opus/lithophone/main.stone:1360-1376` log I/O errors and the entry point returns 0 regardless of the recorded self-check Booleans. Validate every required output and propagate failures.
4. The 40-state voice model at `opus/lithophone/main.stone:1135-1186` adds 15 energy per voice under a guard of at most 85. With six active voices energy is 90, so a seventh strike is disabled. The eight-voice steal branch is unreachable. The 10-state capsule model at `opus/lithophone/main.stone:1188-1232` allows verification only when the abstract tamper flag is false. This checks modeled transitions, without exercising an archive parser or real verification.

Document the boundary in `opus/lithophone/README.md:11-23` and `opus/lithophone/README.md:39`. For a verifiable archive, hash every complete canonical file with version, pathname, length and algorithm, define a signed manifest, publish a verifiable trust anchor and recipient procedure, and test an independent reader on saved artifacts. Add action coverage and write-failure tests.


## Developer tools and reproducibility

### P1 · Formatting can make a valid file fail to parse

I ran `python3 "$A/format.py"` (exit 0) on separate disposable copies of the 97 non-manifest files. For each file I ran `"$A/original/stone" fmt "$p"`, `"$A/original/stone" --json check --prove --no-cache "$p"`, then `"$A/original/stone" fmt --check "$p"` and restored that scratch input before the next file. The formatter returned 0 and changed every file. **95** passed both follow-up checks. **Two** returned 1 for both, starting with `E0102`.

| Original source | Input | Formatted output |
|---|---|---|
| `bench/head_to_head/stone_search.stone:109` | `if (args.len() as i64) < 3` | `if args.len() as i64 < 3` |
| `bench/head_to_head/stone_json.stone:350` | `if (args.len() as i64) < 2` | `if args.len() as i64 < 2` |

The cast formatter at `src/fmt.rs:1142-1146` uses precedence (`src/fmt.rs:1387`). In this context `src/parser.rs:1637-1656` can consume the less-than sign as type arguments. `src/cli.rs:878-894` writes formatted output without first reparsing it. Parenthesize ambiguous casts and validate before replacing any source file. Add parse → format → parse equivalence tests, including comment retention and a second formatting pass. The 95 successes establish syntactic and static acceptance plus idempotence on this run. They do not establish all semantic equivalences.

### Language server and quality gates

| Command | Exit | Result |
|---|---:|---|
| `"$S" lsp < "$A/requests.lsp"` using a Python stdio driver | 0 | Correct type diagnostic for a string returned as `i64`, zero diagnostics for the valid minimal file, but **111** diagnostics for the unmodified Sanctum entry, starting with `unknown_type Mesh3D`. |
| `"$S" --json lint compiler-stone/main.stone` | 0 | 31 warnings, comprising 19 `clone_in_loop`, 7 `unused_variable` and 5 `silent_catch`. |
| `cargo clippy --all-targets --message-format=json` | 101 | `clippy::approx_constant` at `src/lexer.rs:1540` in a deliberate `3.14` token fixture. 322 distinct primary file/line/lint warning triples, including 238 `collapsible_if`. Clippy reported 363 warnings for the lib-test build including repetitions. |
| `cargo fmt --all -- --check` | 1 | Initially unavailable. With the matching rustfmt component in scratch, exit 1 again, now with formatting diffs in 31 Rust files. |
| `"$S" --version` and `"$C" version` | 0, 0 | Reference reports 0.1.0. Bootstrap compiler reports 0.2.0. See `Cargo.toml:3`, `src/lib.rs:35` and `compiler-stone/main.stone:8409`. |

The rustfmt retry used the [official 1.100.1 distribution](https://static.rust-lang.org/dist/2026-11-27/rustfmt-1.100.1-x86_64-unknown-linux-gnu.tar.xz), verified against the installed Rust manifest (SHA-256 `26c96dbf9253c9be9c340233d91ca9e385095335fd8a97a2698373e188620461`). Only the two formatting executables were unpacked under `$A/fmttool`. With that directory first on PATH and the sysroot library path available, `cargo fmt --all -- --check` produced 31 distinct paths. No component was installed and no source was reformatted in the project.

The LSP driver sent Content-Length framed `initialize`, `initialized`, three `didOpen`/`documentSymbol` pairs, `shutdown` and `exit`. The server returned 1, 1 and 17 document symbols respectively. `src/lsp.rs:164-192` handles the protocol. `src/lib.rs:324-327` calls in-memory `check_source` on only the open buffer. Compare `src/lib.rs:242-257` with the import-loading CLI. Share the dependency graph and overlay unsaved buffers so editor and CLI results agree.

Generated C diagnostics, Stone lints, Clippy and Rust compilation measure separate things. Fix the Clippy fixture with a locally justified exception or a different literal under test. Use the repository toolchain in CI and keep lint, formatting, conformance, network and benchmark results separate.

### Maps and package boundaries

`src/codegen_c.rs:9715-9724` and `src/codegen_c.rs:9808-9827` implement keyed SipHash-1-3 and a bucket table. Native key initialization uses monotonic time, address, process ID and a counter. The VM seeds from its config (`src/vm.rs:1112`, `src/vm.rs:1397-1398`) and scans key/value vectors (`src/vm.rs:5583-5615`). The presence of two 64-bit key words does not establish 128 bits of random entropy or identical VM/native scaling. For a security default, obtain live keys from the platform random source and keep repeatable seeds explicit in tests.

`README.md:81-85` compresses several different levels of support into a module list. `pkg/crypto/crypto.stone:3-7` describes SHA-256, HMAC, byte comparison and a Merkle tree. Attribute SHA-3, ML-KEM and AES to their actual package/runtime paths. `pkg/parquet/parquet.stone:1-15` describes a **Parquet-style** container. `pkg/quic/quic.stone:1-13` describes selected framing and a controller model. Internal tests and familiar magic bytes are inadequate evidence for a complete third-party Parquet reader or QUIC endpoint. Publish a feature matrix with external fixtures, peer versions, supported directions and known omissions.


## Performance and public claims

### Head-to-head rerun

`python3 bench/head_to_head/run_benchmarks.py` generated fresh inputs and result files in a separate copy. The runner uses one warmup and five measured runs and verifies output equality (`bench/head_to_head/run_benchmarks.py:37-45`, `bench/head_to_head/run_benchmarks.py:706-745`, `bench/head_to_head/run_benchmarks.py:916-954`). Medians were as follows.

| Workload | Stone ms | Other programs, ms | Output check |
|---|---:|---|---|
| Search 15 MiB, 201,743 lines | 18.47 | GNU grep 39.63, ripgrep 155.77, Python 291.61, Node 665.94 | 10,618 matches |
| JSONL, 30,000 records | 68.31 | Python 297.12, Node 436.70, jq 1,499.95 | 20,000 active, net 91,940,500, checksum 670,926,380 |
| Sieve 1M, matrix 96², Fibonacci 36 | 24.20 | GCC C 157.99, Node 1,227.78, Python 8,462.63 | 78,498 primes, matrix checksum 7,472,031,030, Fibonacci 14,930,352 |
| 50k inserts and 50k lookups | 52.02 | Python dict 231.94, Python sqlite3 in memory 506.65 | Sum 249,975,000, filtered count 8,335 |

The workloads are reproducible. The ratios are workload-specific. The map comparison includes Python and a SQL query per lookup (`bench/head_to_head/run_benchmarks.py:672-701`). jq slurps an input the Stone parser can stream. The C comparison includes a `noinline` annotation on recursive Fibonacci and GCC flags (`bench/head_to_head/run_benchmarks.py:488-512`). Stone emits a helper to unroll eligible recursion and invokes Clang with loop unrolling (`src/codegen_c.rs:1370-1408`, `src/codegen_c.rs:445-454`).

I tested sensitivity with `python3 "$A/sensitivity.py"`, exit 0. The scratch driver extracted the harness's C string unchanged, also made a copy omitting only `__attribute__((noinline))`, and built the two with `gcc -O3 -march=native`. It built the latter with `clang -O3 -march=native -funroll-loops` and the original Stone source via `"$S" build --release bench/head_to_head/stone_compute.stone`. Each process received `1000000 96 N`. A fixed-seed shuffled order mixed all four implementations, one warmup plus nine measured runs each. Outputs matched within each row.

| N | Stock C, GCC ms | C without annotation, GCC ms | C without annotation, Clang ms | Stone ms |
|---:|---:|---:|---:|---:|
| 36 | 553.584 | 215.109 | 324.899 | 85.999 |
| 1 | 23.033 | 14.443 | 12.537 | 27.632 |

Removing most recursive work changed the order. The N=36 Stone timings alone ranged from 18.933 to 643.581 ms under contention. This is reason to benchmark the kernels separately on controlled hosts and publish distributions. It does not establish an overall language ranking. The historical ratios in `promo/media-kit/PRESS_RELEASE.md:37-43` should remain tied to the archived inputs, flags and measurement date.

### Link, media and terminology checks

| Check | Exit | Result |
|---|---:|---|
| `python3 "$A/links.py"` | 0 | CommonMark plus tables and raw HTML via markdown-it, then Python HTMLParser. Resolved decoded relative paths and explicit IDs, checked duplicate IDs, SVG references and case-insensitive text. |
| `node --check "$script"` on extracted inline JS | 0 each | Site, Lithophone and Sanctum scripts parse. No browser interaction or visual certification is implied. |
| `curl -q -sSL --max-time 20 -o /dev/null --write-out '%{http_code} %{url_effective}\n' "$u"` | 0 each | Anonymous GitHub repository URL **404** and GitHub repository API **404**. Cloudflare and example.com HTTPS roots **200** after redirects. HTTP status and curl exit status are distinct. |
| `ffprobe -v error -show_entries stream=codec_name,width,height,r_frame_rate,nb_frames,sample_rate,duration -of csv=p=0 "$file"` | 0 each | `promo/stone_commercial.mp4` is 15,918,214 B, H.264 1920×1080, 1,350 frames at 30 fps, 45.000 s, AAC 48 kHz. Lithophone stream details above. |

The primary surfaces were `README.md`, `site/index.html`, `promo/index.html` and all six Markdown files in `promo/media-kit/`. **61 local path references and 18 fragments** resolved, 40 unique path/fragment targets. All 12 SVG references resolved and no duplicate HTML IDs were detected. Adding `promo/LAUNCH_KIT.md` brought the count to 98 local references and 45 unique targets. The six kit documents had **zero** case-insensitive matches for the excluded competitor name, as did the README and two HTML pages. The 1,200×630 OG card was also inspected visually. This is a text and selected image check, with stream metadata for the movie. It is not a transcript or every-frame inspection.

The linked `docs/LANGUAGE_SPEC.md:10-14` still compares against the named language. `site/index.html:1979` links that spec. The use at `opus/breviarium-server/main.stone:1089` is unrelated devotional text. A repository-wide absence claim would be inaccurate.

The three external hyperlinks at `site/index.html:1293`, `site/index.html:1982` and `promo/index.html:142` point to `https://github.com/ModularDevLabs/stone`. Its anonymous metadata endpoint `https://api.github.com/repos/ModularDevLabs/stone` also returned 404. This can reflect visibility or routing. It establishes a public access problem from this review host, without establishing that the repository does not exist. The clone instruction in `README.md:55` depends on that access. In addition, `.gitignore:5` ignores WASM and `bootstrap/.gitignore:1` ignores `bin/`. The quick start at `README.md:37-60` assumes two built tools exist before showing how to produce them. Test an anonymous clean checkout and the release archive. Put the bootstrap first and distribute or explicitly rebuild the referenced modules.

### Copy corrections before publication

| Location | Evidence-based revision |
|---|---|
| `README.md:9-31`, `site/index.html:1353-1356`, `promo/index.html:137`, `promo/media-kit/PRESS_RELEASE.md:33-35` | Describe experimental static checking and deterministic drops with a tracing fallback. Remove absolute memory, purity and proof guarantees until P0 regressions pass. |
| `README.md:25`, `README.md:41-48`, `README.md:93`, `site/index.html:1685`, `site/index.html:1887-1888`, `site/llms.txt:24` | Use two labeled compiler rows. The 1,050 B ELF and 4,244 B Mach-O belong to different compilers. Keep the two size triples from the verification table. |
| `README.md:67`, `README.md:76`, `promo/media-kit/README.md:54-55`, `promo/media-kit/SOCIAL_PLAYBOOK.md:132`, `docs/ARCHITECTURE.md:40-47` | Date the historical score, explain the coverage and timeout behavior, and generate fresh proof and model counts from an explicit file list. |
| `site/index.html:1723`, `site/index.html:1892-1893`, `promo/media-kit/PRESS_RELEASE.md:29` | Credit Rust and C11 for RFC 8878. Distinguish reference decoding compatibility, equality of Stone's two encoders and byte identity to the independent encoder. |
| `site/index.html:1729`, `promo/media-kit/FOUNDER_FAQ.md:39-50`, `promo/media-kit/FOUNDER_FAQ.md:129-135` | Preserve the explicit external-audit and bootstrap-subset caveats. Correct the statement on line 48 about sanitizer coverage across all 230 tests. Carry these qualifications into shorter copy. |
| `promo/index.html:161-164`, `promo/media-kit/COMMERCIAL_STORYBOARD.md:76`, `promo/media-kit/stone_og_card_1200x630.png` | Label ratios, memory and sweeps by benchmark. The card's “3.56x vs GCC -O3” and “0 GC sweeps” omit the workload. |
| `site/index.html:1445-1448`, `site/index.html:2160-2188`, `site/index.html:2713-2722`, `site/index.html:2740-2742` | Label the labs as illustrations or generate examples from current binaries. The displayed bytes and guard decisions diverge from the executable. |

I checked that last point with `"$S" check --prove --no-cache "$A/cases/quotient_ne0.stone"`, `"$S" build --emit elf "$A/cases/quotient_ne0.stone" -o "$O/lab.elf"` and `objdump -D -b binary -m i386:x86-64 --start-address=120 "$O/lab.elf"`, all exit 0. The site’s `checked_div` function with `requires { den != 0 }` plus `main` calling `checked_div(144,12)` produced a guarded division and zero direct elisions. Both zero and signed-overflow tests were present before `idiv`. The illustration removes one guard. The ELF diagram assigns 810/120 B to code/data and begins its code with `48 c7 …`. The emitted file allocates 798/132 B. Actual bytes at 0x78 began `e8 40 01 00 00 48 89 c7 b8`. Both PE files had 1,024 B of raw text at 0x200 and 512 B of raw read-only data at 0x600, confirmed by `llvm-readobj --sections --coff-imports`. The diagram reverses those sizes.

## Prioritized 0.3 release criteria

| Priority | Change | Required evidence before closing |
|---|---|---|
| **P0** | Keep checks until scope identity, deferred effects and contract assumptions are sound. | Run the P0-1 examples with and without optimization. No false proofs, unchecked zero division or sanitizer finding. Compare builds with elision enabled and disabled. |
| **P0** | Track linear bindings independently of names and propagate effects through the full call graph. | The hidden and renamed cases agree. All invalid exits fail. The sanctuary example is rejected before any executable is emitted. |
| **P0** | Enforce contracts and cleanup consistently on VM, C, direct x86-64 and LLVM, including exported functions. | Every backend implements each case or rejects the feature explicitly. A reported runtime guard must be observable on the failing path. |
| **P0** | Require platform entropy for live cryptographic operations and separate mock configuration. | OS randomness failure produces a typed error on each supported platform. Document provider, CPU and audit limits at every user entry point. |
| **P1** | Give BFS an incomplete status, repair the cache abstraction and require action coverage. | The two-state cap cannot pass strict CI. Cache exploration terminates over a justified abstraction. Lithophone exercises the actual voice cap and recovery actions. |
| **P1** | Check literal ranges, unsupported lowering, target flags, module resolution, editor parity and formatter safety. | All eight currently accepted self-hosted entries either verify correctly or fail early with a useful diagnostic. The math and kernel probes agree. Formatting cannot replace source with an unparsable file. |
| **P1** | Clarify GC, artifact integrity and security boundaries. Establish a release manifest and accessible distribution. | Publish measured sweep counts. An independent verifier can validate saved bytes. A clean host can fetch, bootstrap, build, load and run the documented samples. Require native Windows and macOS logs. |
| **P1** | Reconcile public claims with test results. Harden the release gate. | Unexpected timeouts, skipped dependencies, malformed JSON and wrong diagnostics fail the gate. Archive failures, pin vectors and separate live network probes and timed benchmarks from deterministic tests. |
| **P2** | Fix cache keying and tooling debt, align version strings, and generate lab values from artifacts. | Cold/hit/invalidation tests, documented lints, reproducible formatter toolchain and generated size/proof tables checked for drift. |
| **P2** | Publish reproducible per-kernel measurements, including C compiler controls, spread and machine load. | Report flags, input hashes, warmup, median and dispersion. Distinguish in-process dispatch from network throughput and measured RSS from managed heap bytes. |

### Release decision

Keep the working bootstrap, isolated direct emission tests, interop suite and real application renders as release evidence. Require agreement among the checker, VM and emitted code on small counterexamples. The earliest release decision should turn on restoring those safety properties.

