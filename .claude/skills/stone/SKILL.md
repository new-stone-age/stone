---
name: stone
description: Write, check, test, formally verify, and compile programs in the Stone 0.2.0 systems programming language (zero-Rust, zero-C self-hosted compiler). Load this skill whenever reading, writing, debugging, or building .stone files.
---

# Stone 0.2.0 — Agent Skill

**Welcome to the New Stone Age.** Stone (`github.com/new-stone-age/stone`, MIT OR Apache-2.0) is a memory-safe, statically verified, 100% pure self-hosted systems language (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap).

## 1. Setup & Verification Commands

Locate the compiler (`stone` on `PATH`, or `./bootstrap/bin/stone` in the Stone repo — `6.55 MiB` / `6,863,632 B` stripped):

```sh
# Bootstrap from pure LLVM 23 IR seeds (Linux / macOS — zero Rust, zero C)
sh bootstrap/build-standalone.sh
sh bootstrap/install.sh          # optional: install ~/.local/bin/stone

# Core developer loop (always run check + test + verify before finishing; also accepts package.stone or a package directory)
stone check --prove file.stone   # type-check + Unsafe/must_use + Demonstratio static proof report
stone run file.stone             # compile & execute (signed overflow checks ON at -O0)
stone test file.stone            # run unit & property tests
stone test --asan file.stone     # AddressSanitizer + LeakSanitizer (--tsan / --ubsan also supported)
stone verify file.stone          # exhaustive BFS finite-state model checker
stone build --release file.stone -o app   # -O3 (signed overflow checks OFF; override via --overflow-checks / --no-overflow-checks)
stone build --release --emit wasm kernel.stone -o kernel.wasm
stone build --release --no-runtime --target aarch64-unknown-none-elf --cpu cyclone --freestanding-elf kernel.stone -o kernel.elf
stone fmt file.stone && stone lint file.stone
```

## 2. Critical Syntax Rules (Coming from Rust / Go / TypeScript)

Read this table BEFORE writing your first line of Stone to compile on try #1:

| Do NOT write (Rust/Go/TS habit) | Write this in Stone 0.2.0 |
|---|---|
| `Vec::new()`, `Map::new()`, `Shape::Circle(r)` | Use `.` for namespaces/constructors/variants: `Vec.new()`, `Map.new()`, `Shape.Circle(r)` |
| `fn f(&self, x: &mut Point)` | `fn f(self, mut x: Point)` — and pass `mut` at call sites: `f(mut p)` |
| `fn longer<'a>(x: &'a str, y: &'a str) -> &'a str` | `fn longer(x: view str, y: view str) -> view str` (zero lifetime annotations) |
| `Result<T, E>` / `Err(e)` / `?` | `-> T fails { E }`, `fail E { ... }`, `try { ... } catch { E { field } => ... }`, fallback `expr ?? default` |
| `println!("x = {}", x)` | `Stdio.println("x = ${x}")` inside `entrust { Host } { ... }` |
| Ambient file/clock/network calls | Declare `needs { Fs, Clock, Net }` or open lexical `entrust { Host } { ... }` |
| Calling `Ptr.*` memory/MMIO/asm/atomic ops or `extern "C"` directly | Declare `needs { Unsafe }` or open lexical `entrust { Unsafe } { ... }` (NOT granted by `Host`; forbidden in `@sanctuary`; zero runtime overhead) |
| Discarding a `Result<T, E>` or `Option<T>` statement silently | Compile error (`must_use`); explicitly bind `let _ = expr` to discard |
| Assuming wrapping signed `i*` arithmetic in `-O0` debug/test | Debug `-O0` checks signed overflow by default (`--release` is OFF, `0%` overhead; use `.wrapping_*` / unsigned `u*` or `--no-overflow-checks`) |
| Mocking frameworks in tests | `entrust { MemFs, FixedClock(1700000000000), MockCrypto(42), TestSteward } { ... }` |
| `fn main()` returning `()` | `pub fn main() -> u8 { ... 0u8 }` (or `-> i64`) |
| `#[test] fn foo()` | `test "description" { assert cond }` |
| `bytes.get(i)` expecting bare `u8` | `bytes.get(i)` returns `Option<u8>` (checked); use `bytes[i]` or `bytes.byte(i)` for direct bounds-checked `u8` |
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

### Static Proofs (`Demonstratio`), Runtime `ensures` & `@sanctuary`

```stone
@sanctuary
pub fn average(total: i64, count: i64) -> i64
    requires { count > 0 }
    ensures  { r => r >= 0 || total < 0 }
{
    total / count   // div-by-zero & i64::MIN / -1 statically elided
}

test "average" {
    assert average(144, 12) == 12
}
```

- `@sanctuary` transitively forbids ambient I/O, `Unsafe`, `extern "C"`, and raw-pointer memory/MMIO/asm ops.
- `requires { count > 0 }` elides BOTH zero-divisor and signed `i64::MIN / -1` runtime traps. (`count != 0` alone stays conservatively runtime-guarded against `MIN / -1`.)
- `ensures { r => ... }` postconditions are **runtime-enforced** with `Demonstratio` static elision: proven postconditions emit zero checks; unproven postconditions trap deterministically at runtime.
- **Debug signed integer overflow:** checked by default at `-O0` (`stone build`, `stone run`, `stone test`), disabled in `--release` (`0%` overhead), overridable via `--overflow-checks` / `--no-overflow-checks` (explicit `.wrapping_*` methods & unsigned `u*` types remain wrapping).
- **`must_use`:** ignoring a `Result<...>` or `Option<...>` expression statement is a compile error (bind `let _ = ...` to discard explicitly).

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

### Swappable Zero-C Crypto & TLS 1.3 Lexical DI (`pkg/openssl` & `pkg/awslc`)

Downstream libraries only declare `needs { Crypto }` / `needs { Tls }` (already wired across `pkg/{http,grpc,pg,redis,jwt}`). Applications can swap between pure-Stone defaults (`PqCrypto`/`PqTls`), host OpenSSL 3.5+ (`OpenSslCrypto`/`OpenSslTls`), AWS-LC (`AwsLcCrypto`/`AwsLcTls`), or deterministic `MockCrypto(seed)` at a single lexical entrypoint — with `0` `.c`/`.h`, `0` extra `--link` flags (dynamic `dlopen`/`dlsym`), automatic propagation into `Parallel.*` workers, and fail-closed errors if a requested backend or operation is unavailable:

```stone
use openssl.{OpenSslCrypto, OpenSslTls}
use awslc.{AwsLcCrypto, AwsLcTls}

pub fn fingerprint(msg: str) -> str needs { Crypto } {
    Crypto.sha256(msg)
}

test "swappable crypto DI" {
    let mut ps = ""
    entrust { Host } {
        ps = fingerprint("abc")                // pure-Stone PqCrypto (unaudited; see SECURITY.md)
    }
    entrust { Host, OpenSslCrypto, OpenSslTls } {
        assert fingerprint("abc") == ps        // host OpenSSL 3.5+ via zero-C dlopen
        assert Crypto.provider_name().contains("OpenSSL")
    }
    // Or swap to AWS-LC (fails closed if libcrypto/libssl not installed):
    // entrust { Host, AwsLcCrypto, AwsLcTls } { ... }
    entrust { MockCrypto(42) } {
        assert Crypto.random_hex(16).len() == 32  // deterministic; restores OS CSPRNG on exit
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

### First-Class `extern "C"` FFI & `Unsafe` Capability Office

```stone
extern "C" {
    fn sqrt(x: f64) -> f64
    fn strlen(s: str) -> i64
}

test "direct C FFI" {
    entrust { Unsafe } {
        assert sqrt(144.0) == 12.0
        assert strlen("Stone") == 5
    }
}
```

- Calling `extern "C"` functions or raw-pointer memory/MMIO/asm/atomic `Ptr.*` ops requires `needs { Unsafe }` or lexical `entrust { Unsafe } { ... }` (zero runtime overhead in both hosted and `--no-runtime` bare-metal; NOT granted by `Host`; transitively forbidden in `@sanctuary`).
- Pure compile-time metadata (`Ptr.{target_os,target_arch,is_baremetal,size_of,align_of,offset_of,cpu_has_aesni,is_null,null,embed_bytes_len}`) remains safe without `Unsafe`.
- Link native C libraries with `--link <lib>` (e.g., `stone build --release --link glfw --link GL app.stone -o app`). Export Stone as a C shared library with `--emit shared --emit-header api.h`.

### Bare-Metal & OS Kernels (`--no-runtime`, `--freestanding-elf`, `--kernel-mode`)

```stone
@repr(C)
struct DmaRingHdr { flags: u8, ring_id: u16, head: u32, tail: u32, base_addr: u64, scratch: [u8; 16] }

@packed
struct WireMsgHdr { tag: u8, len: u16, seq: u32, payload: [u8; 5] }

@embed_bytes("fixtures/baremetal_blob.bin")
const FW_BLOB: ptr

@export
@section(".text.entry")
fn stone_entry(mmio_base: ptr, dma_addr: i64) -> i64 {
    entrust { Unsafe } {
        let st = Ptr.mmio_read_u32(mmio_base, 4)          // volatile, align 4
        Ptr.mmio_write_u32(mmio_base, 4, st | 0x80000000)
        let pt = Ptr.global_slot_aligned("dart_pt", 4096, 4096)
        Ptr.write_u32(pt, 0, 0xCAFEBABE)
        if Ptr.target_arch() == 1 {
            Ptr.asm0("dsb sy")
            Ptr.asm_in1("dc civac, $0", dma_addr)
            return Ptr.asm_out1("mrs $0, cntpct_el0") + Ptr.size_of<DmaRingHdr>() + Ptr.read_u8(FW_BLOB, 0)
        }
        st
    }
}
```

- **Targets:** `aarch64-unknown-none-elf`, `x86_64-unknown-none-elf`, `riscv64-unknown-none-elf` (`Ptr.target_os() == 3`, `Ptr.is_baremetal()`, `Ptr.target_arch()` `0=x86_64, 1=aarch64, 2=wasm32, 3=riscv64, 4=arm`).
- **Build flags:** `--no-runtime`, `--freestanding-elf` (checks `0` relocations via `llvm-readelf -r`; pass `--no-reloc-check` to disable), `--emit obj`, `--cpu <name>`, `--linker-script <path>` / `-T <path>`, `--kernel-mode` (`noredzone` + `-mattr=-sse,-sse2,-avx` on x86-64; `-mattr=-fp-armv8,-neon` on AArch64; `-mattr=-f,-d,-v,-zve*,-zvl32b,...` on RISC-V 64), `--target-features <feats>`.
- **Intrinsics:** `Ptr.mmio_read_u8/16/32/64`, `Ptr.mmio_write_u8/16/32/64`, `Ptr.asm0`, `Ptr.asm_in1..4`, `Ptr.asm_out1`, `Ptr.asm_io1..4`, `Ptr.asm_out2`, `Ptr.asm_out2_cc`, `Ptr.asm(tmpl, cc, ...)`, `Ptr.asm_void(tmpl, cc, ...)`, `Ptr.port_in_u8/16/32`, `Ptr.port_out_u8/16/32`, `Ptr.size_of<T>()`, `Ptr.align_of<T>()`, `Ptr.offset_of<T>("f")`, `Ptr.field_ptr<T>(p, "f")`, `Ptr.global_slot_aligned`, `Ptr.rodata_bytes`, `@embed_bytes` / `Ptr.embed_bytes` / `Ptr.embed_bytes_len`, `Ptr.extern_sym`, `Ptr.fence_*`, `Ptr.atomic_xchg/and/or/load_relaxed/store_relaxed/load_seq_cst/store_seq_cst_i32/i64`.
- **Attributes:** `@section(".text.entry")`, `@naked`, `@align(N)` / `@align_fn(N)`, `@repr(C)`, `@packed`; `@export fn memcpy/memmove/memset` emit `nobuiltin` in `--no-runtime` mode. Boxed `str` literals are rejected in bare-metal `--no-runtime` (use `Ptr.cstr("...")` or `Ptr.rodata_bytes`).

## 4. Standard Canon (`canon/`) & 63 First-Party Packages (`pkg/`)

All `68/68` modules are in-tree with zero external package managers (`68/68` pass `stone test`, alongside `12/12` `tests/stone/` regression & fuzz suites = `79/79` tests under `--asan`+LSan & `--ubsan`, including the `17`-suite continuous mutation fuzzer `fuzz_suite.stone` covering `44` parser/decoder entrypoints, + `3/3` BFS models, `16/16` compiler unit suites = `78/78` tests, and `8/8` multi-arch bare-metal gate). Runtime memory management uses Perceus-style non-atomic RC, lock-free `rc == 1` release, O(1) `tmp`-steal bind, `rc == 1` in-place string concat reuse, and immutable-local non-materialization:
- **Canon (5):** `canon/{collections, liturgy, math, text, verify}`
- **PQ Crypto, Swappable DI & Net (14):** `pkg/{openssl, awslc, pqc, crypto, tls, quic, http, grpc, proto, jsonrpc, jwt, ratelimit, otel, metrics}`
- **Databases & Data (11):** `pkg/{sql, kv, pg, redis, arrow, parquet, cache, bitmap, trie, sketch, graph}`
- **3D, GPU, UI & Media (11):** `pkg/{engine3d, gpu, shader, ui, image, audio, svg, tui, ansi, color, noise}`
- **Archives & Docs (16):** `pkg/{compress, lz4, zip, tar, cbor, msgpack, toml, yaml, csv, xml, semver, pdf, md, mermaid, git, syntax}`
- **Math, Text & Ops (11):** `pkg/{regex, diff, fuzzy, decimal, rational, blas, kmeans, time, schedule, log, pool}`

## 5. Deep References & MCP Tooling

- Compact agent overview: `site/llms.txt` · Full reference: `site/llms-full.txt`
- 10-minute guide: `docs/GETTING_STARTED.md` · Language spec: `docs/LANGUAGE_SPEC.md` · Architecture: `docs/ARCHITECTURE.md`
- Security & audit status (pure-Stone cryptography and PQ-TLS have not been independently audited; use `pkg/openssl` or `pkg/awslc` for externally audited host crypto): `SECURITY.md`
- MCP server for interactive checking/formatting/verification (enforces fail-closed `--sandbox-root`; `stone_run` and `stone_test` require explicit opt-in via `--allow-exec` or `STONE_MCP_ALLOW_EXEC=1`): `python3 tools/stone-mcp.py`
