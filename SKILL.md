---
name: stone
description: Write, check, test, formally verify, and compile programs in the Stone 0.2.0 systems programming language (zero-Rust, zero-C self-hosted compiler). Load this skill whenever reading, writing, debugging, or building .stone files.
---

# Stone 0.2.0 — Agent Skill

**Welcome to the New Stone Age.** Stone (`github.com/ModularDevLabs/stone`, MIT) is a memory-safe, statically verified, 100% pure self-hosted systems language (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap).

## 1. Setup & Verification Commands

Locate the compiler (`stone` on `PATH`, or `./bootstrap/bin/stone` in the Stone repo):

```sh
# Bootstrap from pure LLVM 23 IR seeds (Linux / macOS — zero Rust, zero C)
sh bootstrap/build-standalone.sh
sh bootstrap/install.sh          # optional: install ~/.local/bin/stone

# Core developer loop (always run check + test + verify before finishing)
stone check --prove file.stone   # type-check + Demonstratio static proof report
stone run file.stone             # compile & execute
stone test file.stone            # run unit & property tests
stone test --asan file.stone     # AddressSanitizer + LeakSanitizer (--tsan / --ubsan also supported)
stone verify file.stone          # exhaustive BFS finite-state model checker
stone build --release file.stone -o app
stone build --emit wasm kernel.stone -o kernel.wasm
stone fmt file.stone && stone lint file.stone
```

## 2. Critical Syntax Rules (Coming from Rust / Go / TypeScript)

Read this table BEFORE writing your first line of Stone to compile on try #1:

| Do NOT write (Rust/Go/TS habit) | Write this in Stone 0.2.0 |
|---|---|
| `Vec::new()`, `Map::new()`, `Shape::Circle(r)` | Use `.` for namespaces/constructors/variants: `Vec.new()`, `Map.new()`, `Shape.Circle(r)` |
| `fn f(&self, x: &mut Point)` | `fn f(self, mut x: Point)` — and pass `mut` at call sites: `f(mut p)` |
| `fn longer<'a>(x: &'a str, y: &'a str) -> &'a str` | `fn longer(x: str, y: str) -> view str` (zero lifetime annotations) |
| `Result<T, E>` / `Err(e)` / `?` | `-> T fails { E }`, `fail E { ... }`, `try { ... } catch { E { field } => ... }`, fallback `expr ?? default` |
| `println!("x = {}", x)` | `Stdio.println("x = ${x}")` inside `entrust { Host } { ... }` |
| Ambient file/clock/network calls | Declare `needs { Fs, Clock, Net }` or open lexical `entrust { Host } { ... }` |
| Mocking frameworks in tests | `entrust { MemFs, FixedClock(1700000000000), TestSteward } { ... }` |
| `fn main()` returning `()` | `pub fn main() -> u8 { ... 0u8 }` (or `-> i64`) |
| `#[test] fn foo()` | `test "description" { assert cond }` |
| `HashMap<String, i64>` | `let mut m: Map<str, i64> = Map.new()` |
| Semicolons required | Newlines terminate statements (`;` optional or used on one line) |

## 3. Verified Minimal Templates

### Hello World & Core Types

```stone
struct Point { x: f64, y: f64 }

impl Point {
    pub fn new(x: f64, y: f64) -> Point { Point { x: x, y: y } }
    pub fn dist_sq(self, other: Point) -> f64 {
        let dx = self.x - other.x
        let dy = self.y - other.y
        dx * dx + dy * dy
    }
}

enum Shape { Circle(f64), Rect(f64, f64) }

@sanctuary
pub fn area(s: Shape) -> f64 {
    match s {
        Shape.Circle(r) => 3.141592653589793 * r * r,
        Shape.Rect(w, h) => w * h,
    }
}

pub fn nudge(mut p: Point, dx: f64) { p.x += dx }

pub fn main() -> u8 {
    entrust { Host } {
        let mut p = Point.new(1.0, 2.0)
        nudge(mut p, 3.0)
        Stdio.println("area = ${area(Shape.Rect(3.0, 4.0))}")
    }
    0u8
}
```

### Static Proofs (`Demonstratio`) & `@sanctuary`

```stone
@sanctuary
pub fn average(total: i64, count: i64) -> i64
    requires { count > 0 }
{
    total / count   // div-by-zero & i64::MIN / -1 statically elided
}

test "average" {
    assert average(144, 12) == 12
}
```

- `@sanctuary` transitively forbids ambient I/O, `extern "C"`, and raw pointers.
- `requires { count > 0 }` elides BOTH zero-divisor and signed `i64::MIN / -1` runtime traps. (`count != 0` alone stays conservatively runtime-guarded against `MIN / -1`.)

### Typed Errors (`fails`, `try`/`catch`, `??`)

```stone
struct ConfigError { code: i64, message: str }

pub fn parse_port(raw: i64) -> i64 fails { ConfigError } {
    if raw < 1 || raw > 65535 {
        fail ConfigError { code: 400, message: "port out of range" }
    }
    raw
}

test "errors" {
    let msg = try {
        let _ = parse_port(99999)
        "ok"
    } catch {
        ConfigError { code, message } => "${code}: ${message}",
    }
    assert msg == "400: port out of range"
    assert (parse_port(-1) ?? 8080) == 8080
}
```

### Capability Offices & Deterministic Testing (`office`, `steward`, `entrust`)

```stone
office Logger { fn tag() -> str }
steward ProdLogger for Logger { fn tag() -> str { "PROD" } }
steward TestLogger for Logger { fn tag() -> str { "TEST" } }

pub fn save_snapshot(path: str) -> str needs { Fs, Clock, Logger } fails { IoError } {
    let payload = "${Logger.tag()}@${Clock.now_ms()}"
    Fs.write_text(path, payload)
    Fs.read_text(path)
}

test "zero-mock sandbox" {
    entrust { MemFs, FixedClock(1700000000000), TestLogger } {
        assert save_snapshot("snap.txt") == "TEST@1700000000000"
    }
}
```

### Resumable Algebraic Effects (0-Shot, Single-Shot, Multi-Shot)

```stone
effect Choice { fn flip() -> bool }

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

test "multi-shot" { assert count_all_outcomes() == 66 }
```

### Built-In Formal Model Checking (`verify`)

```stone
verify "mutex_safety" {
    state locked: i64 = 0
    state owner: i64 = 0
    action acquire_1 when locked == 0 { locked = 1; owner = 1 }
    action acquire_2 when locked == 0 { locked = 1; owner = 2 }
    action release   when locked == 1 { locked = 0; owner = 0 }
    invariant locked >= 0 && locked <= 1
    invariant locked == 0 || owner > 0
}
```

### First-Class `extern "C"` FFI

```stone
extern "C" {
    fn sqrt(x: f64) -> f64
    fn strlen(s: str) -> i64
}
```

Link native C libraries with `--link <lib>` (e.g., `stone build --release --link glfw --link GL app.stone -o app`). Export Stone as a C shared library with `--emit shared --emit-header api.h`.

## 4. Standard Canon (`canon/`) & 61 First-Party Packages (`pkg/`)

All 66 modules are in-tree with zero external package managers:
- **Canon (5):** `canon/{collections, liturgy, math, text, verify}`
- **PQ Crypto & Net (12):** `pkg/{pqc, crypto, tls, quic, http, grpc, proto, jsonrpc, jwt, ratelimit, otel, metrics}`
- **Databases & Data (11):** `pkg/{sql, kv, pg, redis, arrow, parquet, cache, bitmap, trie, sketch, graph}`
- **3D, GPU, UI & Media (11):** `pkg/{engine3d, gpu, shader, ui, image, audio, svg, tui, ansi, color, noise}`
- **Archives & Docs (16):** `pkg/{compress, lz4, zip, tar, cbor, msgpack, toml, yaml, csv, xml, semver, pdf, md, mermaid, git, syntax}`
- **Math, Text & Ops (11):** `pkg/{regex, diff, fuzzy, decimal, rational, blas, kmeans, time, schedule, log, pool}`

## 5. Deep References & MCP Tooling

- Compact agent overview: `site/llms.txt` · Full reference: `site/llms-full.txt`
- 10-minute guide: `docs/GETTING_STARTED.md` · Language spec: `docs/LANGUAGE_SPEC.md` · Architecture: `docs/ARCHITECTURE.md`
- Security & audit status (cryptography and PQ-TLS have not been independently audited): `SECURITY.md`
- MCP server for interactive checking/testing/verification: `python3 tools/stone-mcp.py`
