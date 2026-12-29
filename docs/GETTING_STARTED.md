# Getting Started with Stone (0.2.0)

**Welcome to the New Stone Age.**

Stone is a memory-safe, statically verified, 100% pure self-hosted systems programming language (`0` `.rs`, `0` `.c`, and `0` `.h` files in compiler, runtime, and bootstrap). This guide takes you from a fresh clone to writing, running, compiling standalone native apps, testing, formally verifying, and shipping WebAssembly programs in about 10 minutes. Also available as a styled web guide in [`site/getting-started.html`](../site/getting-started.html).

---

## 0. How Do I Run Stone Programs on My Computer?

A `.stone` file is **source code** (like `.rs`, `.c`, or `.go`), so double-clicking it opens a text editor by default. There are three ways to run Stone programs:

1. **Run while developing (terminal):** `stone run myapp.stone` compiles and runs it immediately.
2. **Build a double-clickable standalone native app:** `stone build --release myapp.stone -o myapp` (or `myapp.exe` on Windows) produces a normal native executable that anyone can double-click or ship with **zero Stone compiler installed**.
3. **Click-to-open offline browser apps (WebAssembly):** Double-click [`opus/astra-opus/web/index.html`](../opus/astra-opus/web/index.html), [`opus/lithophone/web/index.html`](../opus/lithophone/web/index.html), or [`opus/sanctum-playable/web/index.html`](../opus/sanctum-playable/web/index.html) to run Stone WASM apps directly in your browser.

> **Want double-clicking a `.stone` file on Linux to run it?** Run `sh bootstrap/install.sh --desktop` once. That installs `stone` into `~/.local/bin/stone` and registers a desktop launcher so clicking a `.stone` file runs it in a terminal window automatically (while keeping your editor in *Open With*).

---

## 1. Prerequisites & 1-Command Bootstrap

Stone bootstraps directly from auditable LLVM 23 IR seeds with **zero Rust** and **zero C runtime source**. You only need an LLVM/Clang toolchain (`clang`, `llvm-as`, `llvm-link`, `opt`, `llc`; `wasm-ld` is optional for WebAssembly).

### Linux & macOS

```sh
git clone https://github.com/ModularDevLabs/stone
cd stone
sh bootstrap/build-standalone.sh
```

This builds `./bootstrap/bin/stone` (`5.7 MB` stripped), proves the double 3-way bit-for-bit LLVM 23 IR fixed point for both compiler and runtime (`0 B` diff), and runs an end-to-end smoke check.

### Windows 11 (PowerShell)

```powershell
git clone https://github.com/ModularDevLabs/stone
cd stone
powershell -ExecutionPolicy Bypass -File bootstrap\build-standalone.ps1
```

This builds `.\bootstrap\bin\stone.exe` and proves the Windows fixed point and PE32+ codegen.

### Put `stone` on your `PATH` (recommended)

```sh
# Linux / macOS — installs ~/.local/bin/stone (add --desktop on Linux for click-to-run .stone files)
sh bootstrap/install.sh
stone version
```

---

## 2. Hello World (`run`, `check`, `build`)

Create `hello.stone`:

```stone
pub fn main() -> u8 {
    entrust { Host } {
        let name = "Stone"
        let version = "0.2.0"
        Stdio.println("Hello from ${name} ${version}!")
    }
    0u8
}
```

Run it directly, type-check it, or build an optimized `-O3` native binary:

```sh
stone check hello.stone
stone run hello.stone
stone build --release hello.stone -o hello
./hello
```

Notice `entrust { Host } { ... }`: in Stone, side-effecting capabilities (`Stdio`, `Fs`, `Clock`, `Net`, `Crypto`, `Env`, `Process`) are explicit **offices** granted lexically via `entrust` (or required by a function signature with `needs { ... }`).

---

## 3. Core Language Tour

Create `tour.stone` to see structs, `impl` methods, enums, `match`, `mut` parameters (no lifetime annotations), `Vec`, and `Map`:

```stone
struct Point {
    x: f64,
    y: f64,
}

impl Point {
    pub fn new(x: f64, y: f64) -> Point {
        Point { x: x, y: y }
    }

    pub fn dist_sq(self, other: Point) -> f64 {
        let dx = self.x - other.x
        let dy = self.y - other.y
        dx * dx + dy * dy
    }
}

enum Shape {
    Circle(f64),
    Rect(f64, f64),
}

@sanctuary
pub fn area(s: Shape) -> f64 {
    match s {
        Shape.Circle(r) => 3.141592653589793 * r * r,
        Shape.Rect(w, h) => w * h,
    }
}

pub fn nudge(mut p: Point, dx: f64) {
    p.x += dx
}

pub fn main() -> u8 {
    entrust { Host } {
        let mut a = Point.new(1.0, 2.0)
        nudge(mut a, 3.0)
        let b = Point.new(7.0, 6.0)
        Stdio.println("dist_sq = ${a.dist_sq(b)}")

        let shapes = [Shape.Circle(2.0), Shape.Rect(3.0, 4.0)]
        let mut total = 0.0
        let mut i = 0
        while i < shapes.len() {
            total += area(shapes[i])
            i += 1
        }
        Stdio.println("total area = ${total}")

        let mut scores: Map<str, i64> = Map.new()
        scores.insert("alice", 95)
        scores.insert("bob", 88)
        Stdio.println("alice = ${scores.get_or("alice", 0)}")
    }
    0u8
}
```

Run it with `stone run tour.stone`.

---

## 4. Static Proofs (`Demonstratio`) & `@sanctuary` Purity

`@sanctuary` statically guarantees a function performs **zero ambient I/O, FFI, raw pointer, or impure calls** (checked transitively across the call graph, closures, and operator overloads). `requires { ... }` lets Stone's `Demonstratio` prover statically eliminate runtime division-by-zero and `i64::MIN / -1` overflow guards directly from emitted machine code:

```stone
@sanctuary
pub fn average(total: i64, count: i64) -> i64
    requires { count > 0 }
{
    // Both div-by-zero and i64::MIN / -1 are statically ruled out
    total / count
}

test "Demonstratio statically proves safe division" {
    assert average(144, 12) == 12
}
```

Inspect the static proof report:

```sh
stone check --prove proofs.stone
stone test proofs.stone
```

---

## 5. Typed Errors (`fails`, `try`/`catch`, `??`)

Functions declare checked failure types with `fails { ... }`. Catch arms support typed matching, struct field destructuring (`Err { field }`), tuple destructuring (`Err(v)`), and default fallback via `??`:

```stone
struct ConfigError {
    code: i64,
    message: str,
}

pub fn parse_port(raw: i64) -> i64 fails { ConfigError } {
    if raw < 1 || raw > 65535 {
        fail ConfigError { code: 400, message: "port out of range" }
    }
    raw
}

test "typed try/catch destructuring and ?? fallback" {
    let err_info = try {
        let _ = parse_port(99999)
        "ok"
    } catch {
        ConfigError { code, message } => "${code}: ${message}",
    }
    assert err_info == "400: port out of range"

    let fallback = parse_port(-1) ?? 8080
    assert fallback == 8080
}
```

---

## 6. Capability Offices & Zero-Mock Testing (`office`, `steward`, `entrust`)

Swap real I/O and clocks for deterministic in-memory sandboxes (`MemFs`, `FixedClock`, `LoopbackNet`) or define your own capability `office` and swap `steward` implementations lexically with zero mocking frameworks:

```stone
office Logger {
    fn tag() -> str
}

steward ProdLogger for Logger {
    fn tag() -> str { "PROD" }
}

steward TestLogger for Logger {
    fn tag() -> str { "TEST" }
}

pub fn save_snapshot(path: str) -> str needs { Fs, Clock, Logger } fails { IoError } {
    let ts = Clock.now_ms()
    let payload = "${Logger.tag()}@${ts}"
    Fs.write_text(path, payload)
    Fs.read_text(path)
}

test "zero-mock deterministic testing with MemFs, FixedClock, and custom steward" {
    entrust { MemFs, FixedClock(1700000000000), TestLogger } {
        let got = save_snapshot("snap.txt")
        assert got == "TEST@1700000000000"
    }
}
```

Run `stone test offices_demo.stone` — `MemFs` isolates writes inside a temporary sandbox (blocking `..` and symlink escapes) and cleans up automatically even on early `return` or exception unwind.

---

## 7. Algebraic Effect Handlers (`effect`, `perform`, `handle`)

Stone supports 0-shot abort, single-shot, and **true multi-shot `resume(...)`** delimited continuations — even encapsulated inside pure `@sanctuary` functions:

```stone
effect Choice {
    fn flip() -> bool
}

@sanctuary
pub fn count_all_outcomes() -> i64 {
    handle {
        let a = perform Choice.flip()
        let b = perform Choice.flip()
        (if a { 10 } else { 1 }) + (if b { 20 } else { 2 })
    } with {
        Choice.flip(resume) => resume(true) + resume(false)
    }
}

test "multi-shot algebraic effects evaluate every branch" {
    // (10+20) + (10+2) + (1+20) + (1+2) = 66
    assert count_all_outcomes() == 66
}
```

---

## 8. Built-In Formal Model Checking (`verify`)

Exhaustively explore finite-state protocols right inside the compiler with `stone verify` (Stone fails closed as `INCONCLUSIVE` if the state space hits the bound or encounters an unsupported operation):

```stone
verify "mutex_safety" {
    state locked: i64 = 0
    state owner: i64 = 0

    action acquire_1 when locked == 0 {
        locked = 1
        owner = 1
    }

    action acquire_2 when locked == 0 {
        locked = 1
        owner = 2
    }

    action release when locked == 1 {
        locked = 0
        owner = 0
    }

    invariant locked >= 0 && locked <= 1
    invariant locked == 0 || owner > 0
}
```

Run:

```sh
stone verify mutex.stone
```

---

## 9. Essential CLI Cheat Sheet

| Task | Command |
|---|---|
| Type-check & prove contracts | `stone check --prove file.stone` |
| Run a program | `stone run file.stone -- arg1 arg2` |
| Run unit & property tests | `stone test file.stone` |
| Run BFS model checker | `stone verify file.stone` |
| Build release native binary (`-O3` LTO) | `stone build --release file.stone -o app` |
| Build with deterministic RC-only mode | `stone build --release --no-cycle-gc file.stone -o app` |
| Build shared library + C header | `stone build --release --emit shared --emit-header app.h lib.stone -o libapp.so` |
| Build tiny WebAssembly (`wasm32`) | `stone build --emit wasm kernel.stone -o kernel.wasm` |
| Run live memory / race / UB sanitizers | `stone test --asan file.stone` / `--tsan` / `--ubsan` |
| Format & lint source | `stone fmt file.stone` / `stone lint file.stone` |
| Start JSON-RPC 2.0 LSP server | `stone lsp` |
| Zero-LLVM direct executables (`env -i`) | `stone emit-elf` / `emit-arm64-elf` / `emit-pe` / `emit-macho` / `emit-arm64-macho` |

---

## 10. What to Explore Next

- **Full Language Reference & Architecture:** [`docs/LANGUAGE_SPEC.md`](LANGUAGE_SPEC.md) and [`docs/ARCHITECTURE.md`](ARCHITECTURE.md)
- **Flagship Systems Workloads:**
  - KiCad 10 CLI/FFI engine + Native OpenGL 3.3 GUI: [`ports/stone-kicad/src/main.stone`](../ports/stone-kicad/src/main.stone) & [`gui.stone`](../ports/stone-kicad/src/gui.stone)
  - One Billion Row Challenge (`1.01 s` median): [`bench/1brc/stone_1brc.stone`](../bench/1brc/stone_1brc.stone)
  - Creative native + WASM showcases: [`opus/astra-opus/`](../opus/astra-opus/README.md) (*First Light*), [`opus/lithophone/`](../opus/lithophone/README.md) (*Lithophone*), [`opus/cathedral-studio/`](../opus/cathedral-studio/README.md), [`opus/breviarium-server/`](../opus/breviarium-server/README.md), [`opus/sanctum-playable/`](../opus/sanctum-playable/README.md)
- **Standard Canon & First-Party Libraries:** `canon/` (5 core modules) and `pkg/` (60 zero-dependency packages: SQL, HTTP, TLS, PQ-crypto, regex, JSON, CBOR, TOML, YAML, CSV, ZIP, Zstd, TUI, and more)
- **Security & Audit Status:** [`SECURITY.md`](../SECURITY.md)
