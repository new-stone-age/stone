# The Stone Programming Language Specification

> *"Super hanc petram aedificabo Ecclesiam meam."* — Matthew 16:18
> **Built upon the Rock. Systems software written in Stone.**

## 1. Ethos and Design Philosophy

Stone is a memory-safe, statically verified, 100% self-hosted systems programming language (`0` Rust files, `0` C11 emitted for Stone code). Its compiler lowers Stone directly to LLVM 23 IR for native executables, shared/static libraries, auto-generated C11/C++20 headers, and `201–282 B` WebAssembly (`wasm32`), and ships five zero-LLVM direct machine-code backends for `x86_64` and `ARM64` (Linux ELF64, Windows 11 PE32+, and macOS Mach-O). Static analysis, content-hashed incremental checking (`1.5 ms`), native unit and property-based testing (`stone test`), and exhaustive finite-state BFS model checking (`stone verify`) live in the same binary.

| Dimension | Stone `0.2.0` (`ModularDevLabs/stone`) |
|---|---|
| Identity & Ethos | **"Written in Stone"** — classical architectural craftsmanship (*Lapis Angularis*) |
| Module Imports | Explicit `use` imports with grouping and aliases (`use canon.math.{Vec3, Mat4}`) |
| Comments | `//`, `///` doc comments, and nested `/* /* ... */ */` block comments |
| Closures | First-class closures (`\|x\| expr` and `{ x => expr }`), storable and effect-checked |
| Contracts (`requires`/`ensures`) | Static Proof Engine (*Demonstratio*): proves division-by-zero, signed-overflow, bounds, and contract obligations at compile time and elides proven runtime checks across LLVM 23, direct x86-64, and direct ARM64 (retaining deterministic traps on unproven paths) |
| Ownership Checker | CFG-based ownership, view, partial-move, NLL, linear, and region-escape verifier without lifetime annotations |
| Effects & FFI | Capability offices/stewards (`office`/`steward`/`entrust`, virtual-root `MemFs`, nested `FixedClock`), resumable 0/1/multi-shot algebraic effect handlers (`effect`/`perform`/`handle ... with`), and first-class `extern "C"` FFI |
| Hash Maps | OS-CSPRNG-seeded 128-bit keyed SipHash-1-3 `Map`/`Set` by default |
| Operators | Covenant-based operator overloading (`Add`, `Sub`, `Mul`, `Div`, `Neg`, `Index`) |
| Pure Isolation | `@sanctuary` and `sanctuary { ... }` verified pure/zero-IO/zero-FFI regions enforced transitively across the call graph |
| Concurrency & Verification | `entrust`/`fork`/`race`/`scope`, `Tape` property testing with shrinking, and built-in exhaustive BFS `verify` model checker |

## 2. Lexical Structure

- **Files**: `.stone` source files; `package.stone` package manifest; `workspace.stone` workspace manifest.
- **Comments**:
  - Line comment: `// ...`
  - Doc comment: `/// ...`
  - Nested block comment: `/* ... /* nested */ ... */`
- **Literals**:
  - Integers: `42`, `1_000_000`, `0xff`, `0b1010`, `0o755`, optional suffix `i8`/`i16`/`i32`/`i64`/`u8`/`u16`/`u32`/`u64`/`isize`/`usize`
  - Floats: `3.14`, `1e-6`, optional suffix `f32`/`f64`
  - Booleans: `true`, `false`
  - Characters: `'a'`, `'\n'`, `'\x41'`, `'\u{271D}'`
  - Strings: `"hello ${name} (${x + 1})"` (interpolated), `r"raw\string"`, `"""multiline"""`
- **Keywords**:
  - Declarations: `pub`, `priv`, `fn`, `struct`, `enum`, `linear`, `covenant`, `impl`, `office`, `steward`, `effect`, `bundle`, `type`, `const`, `use`, `mod`, `test`, `verify`, `extern`
  - Control flow: `let`, `mut`, `move`, `view`, `if`, `else`, `match`, `while`, `for`, `in`, `loop`, `break`, `continue`, `return`, `defer`, `errdefer`
  - Effects & Verification: `needs`, `fails`, `fail`, `try`, `catch`, `entrust`, `perform`, `handle`, `with`, `sanctuary`, `requires`, `ensures`, `invariant`, `assert`, `state`, `action`, `when`, `fork`, `race`, `scope`
  - Values: `true`, `false`, `self`, `Self`, `is`, `as`
- **Attributes**: `@derive(...)`, `@sanctuary`, `@budget(max_allocs: N, max_steps: M)`, `@overflow(wrap)`, `@export`, `@inline`, `@test`

### 2.1 Triple-Quoted Multiline Strings (`"""..."""`)

Triple-quoted strings span multiple lines without requiring `\n` escapes:

- Delimited by opening `"""` and closing `"""`.
- If a single newline (`\n` or `\r\n`) immediately follows the opening `"""`, the lexer strips that opening newline automatically. Subsequent newlines and indentation inside the body are preserved verbatim.
- Single `"` and double `""` quotes may appear unescaped inside the body. Standard backslash escapes (`\n`, `\t`, `\\`, `\"`, etc.) are decoded.
- Unlike single-line `"..."` strings, triple-quoted strings do **not** run `${expr}` interpolation; literal `$` and `${...}` sequences stay unchanged.

```stone
let dru = """
(version 1)
(rule "high_voltage"
    (constraint clearance (min 0.5mm))
    (condition "A.NetClass == 'HV'"))
"""
```

## 3. Types and Ownership Model

### Primitive Types
`bool`, `i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32`, `u64`, `f32`, `f64`, `char`, `str`, `()` (unit).

### Composite Types
- `struct Name<T> { pub field: T, priv hidden: u64 }`
- `linear struct Handle { fd: i64 }` — linear types must be consumed by `move` or destructuring on every control-flow path (never silently dropped, never double-consumed).
- `enum Result<T, E> { Ok(T), Err(E) }` — algebraic sum types with unit, tuple, or struct variants; leading-dot shorthand `.Some(x)`, `.None`, `.Ok(v)`, `.Err(e)`.
- Collections and handles: `[T; N]`, `[T]`, `Vec<T>`, `Map<K, V>`, `Set<T>`, `Bytes`, `Box<T>`, `Option<T>`, `Result<T, E>`, `Shared<T>`, `Channel<T>`.
- Views: `view T`, `view str`, `view [T]` — non-owning read borrows tracked by CFG origin analysis without lifetime syntax.
- Functions and first-class closures: `fn(A, B) -> C` and `(A) -> B fails { E }`.

### Ownership Modes (No Lifetime Syntax)
1. **Default parameter (`x: T`)**: Shared immutable read borrow (`view`). Cannot be mutated or moved out.
2. **Exclusive parameter (`mut x: T`)**: Exclusive mutable borrow. Must be passed as `mut arg` at call sites (method receivers auto-borrow `mut`). Two `mut` arguments in the same call may not alias the same root place.
3. **Owned parameter (`move x: T`)**: Transfers ownership. The caller's binding becomes moved (`use_after_move` rejected).
4. **Live View Exclusivity**: While any `view` derived from place `p` remains live in the CFG, mutating or moving `p` is rejected (`live_view_conflict`), while disjoint sibling fields (`p.other_field`) remain writable.
5. **View Escape Prevention**: Returning a `view` derived from a local variable is rejected (`view_escapes_local`). Returning a `view` derived from a parameter is permitted and inherits that parameter's origin.
6. **Partial Moves**: Moving one field (`move s.a`) leaves `s.b` accessible while blocking reads of `s.a` or whole `s` until `s.a` is reassigned.

## 4. Covenants (Traits and Operator Overloading)

```stone
pub covenant Add<Rhs = Self> {
    type Output
    fn add(self, rhs: Rhs) -> Self.Output
}
```

Built-in covenants: `Copy`, `Clone`, `Eq`, `Ord`, `Show`, `Hash`, `Discard`, `Add`, `Sub`, `Mul`, `Div`, `Rem`, `Neg`, `Index`, `Json`, `SqlRow`.

## 5. Offices, Stewards, Algebraic Effects, FFI, and Sanctuary

### 5.1 Capability Offices and Stewards

- **`office`**: Declares an effectful capability interface (`office Fs`, `office Clock`, `office Stdio`, `office Net`, `office Random`, `office Tasks`, `office Crypto`, `office Tls`, `office Zstd`).
- **`steward`**: Provides a concrete implementation of an `office` (`steward LiveFs for Fs`, `steward MemFs for Fs`). A steward may declare `needs { ... }` to layer over another office.
- **`needs { ... }`**: Functions declare every `office` they call directly or transitively.
- **`fails { ... }`**: Typed failure rows. `fail expr` raises a failure; `?` propagates; `??` supplies a fallback; `try { ... } catch { ... }` handles failures exhaustively.
- **`entrust { StewardA, StewardB } { ... }`**: Binds stewards to offices for the enclosed scope (dependency-sorted and cycle-checked at compile time).
- **`@sanctuary` / `sanctuary { ... }`**: Enforces transitive purity across the call graph, rejecting all `office` capabilities, unmarked `extern "C"` calls, and non-deterministic operations.

### 5.2 Virtual-Root `MemFs` and Nested `FixedClock` Stewards

Stone ships deterministic thread-local steward sandboxes for testing and isolated execution:

- **Virtual-Root `MemFs`**: `entrust { MemFs } { ... }` binds the `Fs` office to a thread-local sandbox root stack (up to 32 nested scopes). Every `Fs` operation (`Fs.read_text`, `Fs.write_text`, `Fs.read_bytes`, `Fs.write_bytes`, `Fs.exists`, etc.) resolves paths through `stone_memfs_resolve`, which strips Windows drive prefixes inside the sandbox, collapses `.` segments, and clamps `..` segments at the virtual root so paths cannot traverse outside the sandbox directory. Exiting the `entrust` scope pops the sandbox root cleanly.
- **Nested `FixedClock`**: `entrust { FixedClock(epoch_ms) } { ... }` (or `entrust { FixedClock } { ... }`, defaulting to `0` ms) pushes a deterministic timestamp onto a thread-local clock stack (up to 32 nested scopes). While active, `Clock.now_ms()`, `Clock.now_us()`, `Clock.now_ns()`, `Clock.monotonic_ns()`, and `Clock.unix_secs()` read the active stack frame, and `Clock.sleep_ms(delta)` advances the virtual clock immediately without sleeping on wall-clock time. Inner `FixedClock` blocks shadow outer ones and restore the prior clock automatically on exit.

```stone
test "virtual-root MemFs and nested FixedClock scopes" {
    entrust { MemFs, FixedClock(1700000000000) } {
        assert Clock.now_ms() == 1700000000000
        entrust { FixedClock(1700000300000) } {
            assert Clock.now_ms() == 1700000300000
        }
        // Restores outer FixedClock automatically
        assert Clock.now_ms() == 1700000000000

        let ok = try {
            Fs.write_text("/cfg/app.toml", "mode = \"strict\"\n")
            // `..` traversal is clamped at the virtual sandbox root
            Fs.read_text("/../../cfg/app.toml") == "mode = \"strict\"\n"
        } catch {
            IoError { .. } => false,
        }
        assert ok
    }
}
```

### 5.3 Resumable Algebraic Effect Handlers (`effect`, `perform`, `handle ... with`)

Alongside capability offices, Stone supports first-class resumable algebraic effect handlers with delimited continuations:

- **Declaration (`effect`)**: Declare typed effect operations inside an `effect` block.
- **Invocation (`perform`)**: Call `perform EffectName.op(args...)` anywhere in the handled block or in helper functions called dynamically beneath it.
- **Handling (`handle ... with`)**: Install arms of the form `EffectName.op(params..., resume) => expr`, where the final parameter `resume` is the captured delimited continuation.
- **Three Resumption Modes**:
  - **0-shot (abort)**: Omit `resume(...)` to discard the remaining computation and return the arm's value directly from `handle`.
  - **Single-shot**: Call `resume(val)` once to resume from the `perform` site with `val` (e.g., mutable `State.get` / `State.put`).
  - **True multi-shot**: Call `resume(...)` multiple times inside the same arm (e.g., backtracking nondeterminism). Mutable locals declared inside the `handle` body backtrack independently along each resumed branch.
- **Value Transform (`return(v) => expr`)**: An optional `return(v)` arm transforms every normal leaf result of the handled block (and may change the result type). 0-shot aborts bypass `return(v)`.
- **Nesting and `@sanctuary` Encapsulation**: `handle` blocks nest arbitrarily across distinct effects or shadow and restore an outer handler for the same effect. When a `handle ... with` expression locally discharges every `perform` it triggers without external I/O, it is pure and accepted inside `@sanctuary` functions.

```stone
pub effect Choice {
    fn flip() -> bool
}

pub effect State {
    fn get() -> i64
    fn put(v: i64) -> ()
}

pub effect Abort {
    fn raise(code: i64) -> i64
}

@sanctuary
pub fn pure_nondet_sum() -> i64 {
    handle {
        let a = perform Choice.flip()
        let b = perform Choice.flip()
        let c = perform Choice.flip()
        (if a { 4 } else { 0 }) + (if b { 2 } else { 0 }) + (if c { 1 } else { 0 })
    } with {
        // Multi-shot: explores all 2^3 = 8 paths and sums 0..=7 == 28
        Choice.flip(resume) => resume(true) + resume(false)
    }
}

pub fn run_state_and_abort() -> str {
    let mut s = 5
    handle {
        let x = perform State.get()
        perform State.put(x + 3)
        perform State.get()
    } with {
        State.get(resume) => resume(s),
        State.put(v, resume) => { s = v; resume(()) },
        return(v) => "state=" + v.to_str()
    }
}
```

### 5.4 First-Class C FFI (`extern "C"`) and `@sanctuary` Rules

Stone declares foreign C symbols directly with `extern "C"` blocks or single-function declarations, with zero C wrapper glue:

```stone
extern "C" {
    fn cos(x: f64) -> f64
    fn sqrt(x: f64) -> f64
    fn strlen(s: str) -> i64
    fn getpid() -> i32
}

extern "C" fn floor(x: f64) -> f64
```

- **Direct C-ABI Lowering**: The LLVM 23 backend maps Stone types directly to the platform C ABI: fixed-width integers (`i8`/`i16`/`i32`/`i64` and unsigned counterparts), `f32`/`f64`, `bool` (`i1 zeroext`), `str` (marshalled to a NUL-terminated `const char*`), and pointer/opaque values.
- **`@sanctuary` Purity Enforcement**: Every `extern "C"` function is treated as **impure by default**. Calling an unmarked `extern "C"` function directly or transitively from a `@sanctuary` function or `sanctuary { ... }` block is rejected at compile time. An `extern "C"` declaration or block may be annotated `@sanctuary` only when the author attests that the foreign symbol is side-effect-free (for example, deterministic `libm` math functions).

## 6. Thomistic Static Proof Engine (*Demonstratio*)

Every `requires { pred }`, `ensures { r => pred }`, and loop/model `invariant { pred }` is analyzed at compile time by Stone's **Demonstratio** abstract-interpretation and interval verifier:

- Tracks integer intervals `[lo, hi]`, relational facts (`a < b`, `a <= b`, `x != 0`, `x == y`), non-negativity, and branch-path refinements (`if x > 0 { ... }`).
- **Soundness rule**: Demonstratio never marks an obligation `PROVEN` unless it holds for all inputs satisfying the preconditions. Unproven obligations are classified `RUNTIME_GUARDED` and keep deterministic runtime traps (`EXIT=101` / `@llvm.trap()`).
- **Check elision**: Statically proven divisions (`den != 0`, signed `i64::MIN / -1` safety), bounds (`0 <= i && i < arr.len()`), and preconditions elide redundant runtime traps across LLVM 23, direct x86-64, and direct ARM64 codegen.

## 7. Verification, Testing, and Structured Concurrency

- `test "name" { ... }` — unit tests compiled and executed natively via LLVM 23 (`stone test`).
- `test "prop" (seed: u64, mut rng: Tape) { ... }` — property-based tests with counterexample shrinking and `--replay`.
- `verify "model" { state ... action ... invariant ... max_states = N }` — built-in exhaustive BFS finite-state model checker (`stone verify`). Explores every reachable state up to `max_states`, prints a minimal counterexample trace on any invariant violation, and fails closed as `INCONCLUSIVE` (non-zero exit) if exploration hits `max_states` with unexplored states remaining.
- `scope { ... }`, `fork { ... }`, `race { { ... }, { ... } }` — structured concurrency with a deterministic task steward for reproducible concurrency tests.
