# Stone 0.2.0 · Launch copy

**Destination:** [github.com/ModularDevLabs/stone](https://github.com/ModularDevLabs/stone). Stone 0.2.0 is 100% pure self-hosted in Stone (`0` `.rs` files, `0` Rust dependency) and ships an [offline interactive explorer](index.html). Both `bootstrap/bin/stone` and `bootstrap/bin/stonec` identify as `stone 0.2.0 (self-hosted pure-Stone LLVM 23 compiler)`.

**Editorial use:** Keep the security disclosure beside any cryptography excerpt. Each channel brief below poses one specific engineering question and stands on its own.

## Show HN

[HN asks authors to write their own submissions and comments](https://news.ycombinator.com/newsguidelines.html). Use the title and comment below as a technical brief and write the final phrasing in your own voice, linking directly to the [runnable repository](https://github.com/ModularDevLabs/stone).

### Title

Show HN: Stone 0.2.0, pure self-hosted LLVM 23 language with 5 zero-LLVM targets

### Top comment

I work on Stone. For 0.2.0 we deleted the Rust bootstrap compiler completely (`0` `.rs` files) and verified everything through our pure-Stone LLVM 23 compiler in `compiler-stone/`.

One small compiler detail you can disassemble yourself: take signed 64-bit division (`n / d`) inside a function `quotient(n, d)`. Signed division on x86-64 can fault in two separate ways, on `d == 0` and on `i64::MIN / -1`.

With no precondition, pure-Stone `0.2.0` emits 44 bytes of guards (9 instructions) before `cqo; idiv rcx` in an 892-byte static ELF64. Add `requires { d != 0 }` and the 10-byte zero test at the division site disappears while the 34-byte `i64::MIN / -1` overflow check stays (`915 B` including the public entry guard). Tighten the contract to `requires { d > 0 }` and the remaining 34-byte overflow check drops as well, leaving five bytes at the division site (`48 99 48 f7 f9`) in an 881-byte ELF64.

Reproduce locally with zero Rust on `PATH`:

```sh
sh bootstrap/build-standalone.sh        # ~90s, 3-way LLVM 23 IR fixed point
env -i ./bootstrap/bin/stone emit-elf quotient.stone quotient.elf
objdump -D -b binary -m i386:x86-64 -M intel --start-address=120 quotient.elf
```

You can also open `promo/astra-gtm/index.html` offline to toggle the three contracts, step through five live zero-LLVM targets (`env -i`, Linux x86-64 & ARM64 ELF64, Windows 11 PE32+, Intel & Apple Silicon `codesign`-valid Mach-O), and inspect our 14-module headless KiCad 10 engine (`ports/stone-kicad/`, `81.97 ms` T3 100k-seg `--all-rules` DRC vs `160.59 ms` C++20 `-O3` and `503.63 ms` Blood, `46.68 MB` RSS; headless CLI/FFI only, not KiCad's desktop GUI).

For compiler authors reading the disassembly: how do you prefer to handle `requires` checks on `pub fn` boundaries versus internal callers where the caller already proved the precondition?

Security note for the built-in crypto/TLS stack (`runtime/stone_rt.c` and `pkg/pqc/`): we report passing NIST FIPS 202/203 and SP 800-38D KATs, live PQ-TLS 1.3 interop with `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301), 55/55 bidirectional `zstd` CLI interop, and clean ASan+LSan+UBSan runs. An independent external third-party human cryptographic audit is pending (`SECURITY.md`).

## Lobsters engineering note

### Splitting signed division hazards across `requires` contracts in a self-hosted x86-64 emitter

In Stone 0.2.0 (`compiler-stone/main.stone`), signed 64-bit division (`n / d`) tracks zero-divisor safety and `i64::MIN / -1` overflow safety separately during code generation.

```stone
@sanctuary
pub fn quotient(n: i64, d: i64) -> i64
    requires { d != 0 }
{
    n / d
}

pub fn main() -> i64 {
    quotient(144, 12) - 12
}
```

Here is what `env -i ./bootstrap/bin/stone emit-elf` writes at the division site after loading `rax` and `rcx`:

- **No precondition (`892 B` ELF):** 44 bytes (9 instructions) before `cqo; idiv rcx` — 10 bytes checking `rcx == 0`, followed by 34 bytes checking `rcx == -1 && rax == i64::MIN`.
- **`requires { d != 0 }` (`915 B` ELF):** the 10-byte `test rcx, rcx` zero guard is dropped at the division site, while the 34-byte overflow check stays because `-1` remains a legal divisor. The total file grows by 23 bytes (`+33 B` public entry contract check minus `10 B` removed at the division site).
- **`requires { d > 0 }` (`881 B` ELF):** both `0` and `-1` are excluded. The division site shrinks to 5 bytes:

```text
337   48 99      cqo
339   48 f7 f9   idiv rcx
```

Everything in this capture came from our pure-Stone LLVM 23 self-hosted compiler (`0` `.rs` files, `2.86 MB` stripped, 3-way LLVM 23 IR fixed point `seed.ll == stage2.ll == stage3.ll` over `16,395,634 B`, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`).

For other compiler authors: when generating a `pub fn` with a `requires` clause, do you emit a single guarded entry point or split into checked external and unchecked internal entry symbols?

*Security disclosure:* Stone's built-in crypto/TLS stack (`0` OpenSSL, `0` `libzstd`) passes NIST FIPS 202/203 and SP 800-38D KATs, live `example.com` and `cloudflare.com` interop, and ASan+LSan+UBSan. An independent external third-party human cryptographic audit is pending ([SECURITY.md](../../SECURITY.md)).

## X / Twitter · eight posts

Attach the [launch hero](assets/astra_hero_1600x900.png) to post 1 and the [engineering sheet](assets/astra_architecture_card_1600x900.png) to post 7.

```text
1/8 Stone 0.2.0 is 100% pure self-hosted in Stone: 0 .rs files, 0 Rust on PATH, 2.86 MB stripped compiler. One 90s bootstrap hits a 3-way LLVM 23 IR fixed point (16.4 MB, 0 B diff). Here is what ships and how to inspect it.
```

```text
2/8 Start with signed division n / d. With no contract, stone 0.2.0 emits 44 B of guards before cqo/idiv (892 B ELF). Require d != 0 and the 10 B zero test vanishes while the 34 B MIN/-1 guard stays. Require d > 0 and division drops to 5 bytes: 48 99 48 f7 f9 (881 B).
```

```text
3/8 Under env -i (no clang, gcc, ld, link.exe, or Xcode), one compiler writes 5 live targets with f64, structs, Vec<i64>, and OOB exit 101: Linux x64 (1,598 B) & ARM64 (2,448 B / 2,920 B), Win11 PE32+ (2,560 B), macOS x64 (4,244 B) & Apple Silicon Mach-O (16,628 B).
```

```text
4/8 Verification gates (0 Rust): 8/8 compiler-stone/bootstrap.sh stages, 100.00/100 hillclimb scorecard, 1.5 ms incremental check cache, 201-282 B wasm32, and 65/65 canon/+pkg/ modules passing stone test with 0 failures.
```

```text
5/8 Language features in 0.2.0: ownership & linear types without lifetime annotations, resumable 0/1/multi-shot algebraic effects (effect/perform/handle), capability offices/stewards (MemFs, FixedClock), extern "C" FFI, Demonstratio prover, and BFS verify.
```

```text
6/8 Headless 14-module KiCad 10 CLI/FFI engine (ports/stone-kicad/, not KiCad desktop GUI): 451/451 T3 100k-seg DRC in 81.97 ms vs C++20 160.59 ms, Blood 503.63 ms, KiCad 6,194 ms; 595/595 T4 ERC in 11.10 ms; 46.68 MB RSS; 965 KB CLI / 378 KB .so.
```

```text
7/8 Built-in crypto (0 OpenSSL, 0 libzstd): 998.43 MiB/s AES-NI, ML-KEM-768, WOTS+, live PQ-TLS 1.3 (example.com 200, cloudflare.com 301), 55/55 zstd. Passes FIPS 202/203, SP 800-38D KATs & ASan+LSan+UBSan; external human cryptographic audit pending.
```

```text
8/8 Open promo/astra-gtm/index.html offline or bootstrap from source with sh bootstrap/build-standalone.sh. Which contract check did you expect to drop? Send a small reproducer. https://github.com/ModularDevLabs/stone
```

## r/ProgrammingLanguages

### Splitting division-by-zero from signed overflow inside a self-hosted compiler

I work on [Stone](https://github.com/ModularDevLabs/stone), a 100% pure self-hosted LLVM 23 systems language (`0` `.rs` files, `2.86 MB` stripped compiler) with compile-time ownership without lifetime syntax, resumable 0-shot/single-shot/multi-shot algebraic effect handlers, capability offices/stewards, first-class `extern "C"` FFI, an interval contract pass (`Demonstratio`), and an exhaustive BFS `verify` model checker.

We recently moved our interactive division proof example onto the pure-Stone 0.2.0 x86-64 direct backend (`compiler-stone/main.stone`) and inspected how each precondition changes the emitted bytes:

```stone
@sanctuary
pub fn quotient(n: i64, d: i64) -> i64
    requires { d != 0 }
{
    n / d
}

pub fn main() -> i64 {
    quotient(144, 12) - 12
}
```

| Contract | Division-site guards | Guard bytes | Total Linux x86-64 ELF (`emit-elf`) |
|---|---:|---:|---:|
| None | 9 insns (zero + `MIN/-1`) | 44 B | 892 B |
| `d != 0` | 6 insns (`MIN/-1` only) | 34 B | 915 B |
| `d > 0` | 0 insns (`cqo; idiv rcx`) | 0 B | 881 B |

Notice the `915 B` size for `d != 0`: because `quotient` is `pub fn`, pure-Stone emits a 33-byte runtime contract guard in the function prologue while dropping the 10-byte `test rcx, rcx` check at the division site (`892 + 33 - 10 = 915 B`). Changing the contract to `d > 0` excludes `-1` as well, removing the remaining 34-byte overflow check and dropping the binary to `881 B`.

Do you prefer `pub fn` entry checks to remain unconditionally at exported boundaries (for separate compilation / FFI callers), or elide them automatically when whole-program analysis sees every call site?

*Release security note:* Stone's built-in crypto/TLS stack passes NIST FIPS 202/203 and SP 800-38D KATs, live `example.com` and `cloudflare.com` interop, and ASan+LSan+UBSan. An independent external third-party human cryptographic audit is pending ([SECURITY.md](../../SECURITY.md)).

## r/systems

### Five live zero-LLVM binaries (x86-64 + ARM64) and an 82 ms 100k-track KiCad 10 engine from a 2.86 MB self-hosted compiler

We just cut Stone 0.2.0 ([github.com/ModularDevLabs/stone](https://github.com/ModularDevLabs/stone), MIT). The Rust bootstrap toolchain is completely gone (`0` `.rs` files). Running `sh bootstrap/build-standalone.sh` (~90s, zero Rust on `PATH`) compiles `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` functions) and `runtime/stone_rt.c` (`654 KB` OS/crypto runtime; zero C11 emitted for Stone source code) to a 3-way bit-for-bit LLVM 23 IR fixed point (`seed.ll == stage2.ll == stage3.ll`, `0 B` diff, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`).

Two concrete systems artifacts you can inspect locally:

1. **Five live-verified zero-LLVM targets under `env -i`** (zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode; supports `f64`, structs, dynamic `Vec<i64>`, OOB trap `EXIT=101`):

| Target | `native_hello.stone` | Full `f64`+struct+`Vec` | Live verification |
|---|---:|---:|---|
| Linux `x86_64` ELF64 (`emit-elf`) | 1,598 B | 2,081 B | Live `EXIT=0` / OOB `101` |
| Linux `ARM64` ELF64 (`emit-arm64-elf`) | 2,448 B | 2,920 B | Live via `qemu-aarch64-static`, 625 insns, 0 invalid opcodes |
| Windows 11 `x86_64` PE32+ (`emit-pe`) | 2,560 B | 3,072 B (`VirtualAlloc`) | Live on Win11 Home Build 26300 |
| macOS `x86_64` Mach-O (`emit-macho`) | 4,244 B | — | Live on macOS 26.7.4 (`25G429`), Apple `codesign --verify --verbose=4` `valid on disk` |
| Apple Silicon `ARM64` Mach-O (`emit-arm64-macho`) | 16,628 B | — | Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, 4/4 SHA-256 slots |

2. **14-module headless KiCad 10 engine (`ports/stone-kicad/`):**
   - Headless CLI and C-FFI engine (not KiCad's wxWidgets/OpenGL desktop GUI) covering copper zones, `.kicad_dru` custom rules, 3D STEP AP214 (`17.84 ms`), VRML 2.0 (`17.89 ms`), `.kicad_sym`/`.kicad_mod` libraries, Gerbers (`20.50 ms`), Drill (`16.77 ms`), and SVG (`14.98 ms` 3-layer / `17.33 ms` full).
   - `16/16` default Oracle Parity + `12/12` exact `--all-rules` parity (`451/451` T3 100k-seg DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms`; `46.68 MB` peak RSS; `965 KB` stripped CLI / `378 KB` `.so`; ASan+LSan+UBSan clean).

Reproduce all five zero-LLVM binaries locally:

```sh
sh bootstrap/build-standalone.sh
src=compiler-stone/examples/native_hello.stone
env -i ./bootstrap/bin/stone emit-elf         "$src" hello_x64
env -i ./bootstrap/bin/stone emit-arm64-elf   "$src" hello_arm64
env -i ./bootstrap/bin/stone emit-pe          "$src" hello_win11.exe
env -i ./bootstrap/bin/stone emit-macho       "$src" hello_macos_x64
env -i ./bootstrap/bin/stone emit-arm64-macho "$src" hello_macos_arm64
```

*Security disclosure:* Stone's built-in crypto/TLS stack (`998.43 MiB/s` x86-64 AES-NI, ML-KEM-768, WOTS+/XMSS, live PQ-TLS 1.3 against `example.com` and `cloudflare.com`, `55/55` bidirectional `zstd` interop) passes NIST FIPS 202/203 and SP 800-38D KATs and ASan+LSan+UBSan. An independent external third-party human cryptographic audit is pending ([SECURITY.md](../../SECURITY.md)).

The offline hex inspector is in `promo/astra-gtm/index.html`. Which ELF/PE/Mach-O loader field would you check first when validating a self-written emitter?

## Engineering release essay

### Stone 0.2.0: deleting the bootstrap language and checking every byte

*By the Stone team at ModularDevLabs*

Until this release, Stone carried two compilers: an older host-language compiler and an experimental self-hosted compiler. Carrying two compilers hides bugs behind version mismatches and splits every language feature across two implementations.

In Stone 0.2.0, there is one compiler. `compiler-stone/` (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`) is written 100% in Stone with zero `.rs` files and zero Rust toolchain dependency. Running `sh bootstrap/build-standalone.sh` (~90 seconds) compiles `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR, `814` functions) and `runtime/stone_rt.c` (`654 KB` OS/crypto runtime; zero C11 is emitted for Stone source code) to a 3-way bit-for-bit LLVM 23 IR fixed point (`seed.ll == stage2.ll == stage3.ll`, `0 B` diff, SHA-256 `a91972faab99f30df16ddeb59aa45bcb68bde23708ab91c0be5d54daf10cfb20`). The stripped binary weighs `2.86 MB`, `15.7x` smaller than `blood 0.0.20`.

#### Splitting two faults at the division site

Signed 64-bit division (`n / d`) illustrates how `Demonstratio` interacts with code generation. Without a precondition, `stone emit-elf` emits 44 bytes (9 instructions) of guards before `cqo; idiv rcx`: 10 bytes testing `rcx == 0` and 34 bytes testing `rax == i64::MIN && rcx == -1`.

```stone
@sanctuary
pub fn quotient(n: i64, d: i64) -> i64
    requires { d > 0 }
{
    n / d
}
```

Adding `requires { d != 0 }` removes the 10-byte zero check at the division site while keeping the 34-byte `i64::MIN / -1` guard (and emitting a 33-byte entry check for `pub fn` callers, totaling `915 B`). Changing the contract to `requires { d > 0 }` excludes both `0` and `-1`, collapsing the division site to 5 bytes (`48 99 48 f7 f9`) and shrinking the ELF to `881 B`.

#### Five live zero-LLVM targets, one compiler

Direct machine-code emission now spans both x86-64 (`compiler-stone/main.stone`) and ARM64 (`compiler-stone/arm64.stone`). Under `env -i`, `./bootstrap/bin/stone` emits runnable binaries supporting IEEE-754 `f64`, structs, dynamic `Vec<i64>`, and deterministic out-of-bounds traps (`EXIT=101`): Linux x86-64 ELF64 (`1,598 B` / `2,081 B`), Linux ARM64 ELF64 (`2,448 B` / `2,920 B`, live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes), Windows 11 PE32+ (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Build 26300), macOS x86-64 Mach-O (`4,244 B`, live on macOS 26.7.4 `25G429`, Apple `codesign --verify --verbose=4` `valid on disk`), and Apple Silicon ARM64 Mach-O (`16,628 B`, 16 KB page alignment, `codesign --verify --verbose=4` `valid on disk`, `4/4` SHA-256 slots).

#### Stress-testing the LLVM 23 backend on KiCad 10

To exercise the primary LLVM 23 backend, resumable effects, `extern "C"` FFI, and deterministic memory on a large multi-module codebase, we built a 14-module headless KiCad 10 engine in `ports/stone-kicad/` (CLI and `.so` FFI library only, not KiCad's wxWidgets/OpenGL desktop GUI). It implements copper zones, `.kicad_dru` custom rules, `.kicad_sym`/`.kicad_mod` library loading, Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` 3-layer / `17.33 ms` full), and 3D STEP AP214 (`17.84 ms`) / VRML 2.0 (`17.89 ms`) export.

On the deterministic corpus (`docs/KICAD_BENCHMARK_RESULTS.md`), `stone-kicad` matched `16/16` default Oracle Parity and `12/12` exact rule-for-rule `--all-rules` parity (`451/451` T3 100k-seg DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms` vs C++20 `20.01 ms`, Blood `58.76 ms`), holding `46.68 MB` peak RSS in a `965 KB` stripped CLI / `378 KB` `.so`, clean under ASan+LSan+UBSan.

#### What remains pending

Stone bundles x86-64 AES-NI (`998.43 MiB/s`), ML-KEM-768, WOTS+/XMSS, SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), and `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`) in `runtime/stone_rt.c` and `pkg/pqc/` with zero OpenSSL and zero `libzstd`. We report passing NIST FIPS 202/203 and SP 800-38D known-answer tests, live public interop, and clean ASan+LSan+UBSan runs. **An independent external third-party human cryptographic audit is pending** ([SECURITY.md](../../SECURITY.md)). Treat the built-in cryptography as experimental until audited.

## Press brief

### ModularDevLabs releases Stone 0.2.0, a 100% self-hosted LLVM 23 systems language with five zero-LLVM native targets

ModularDevLabs released Stone 0.2.0 under the MIT License. Written 100% in Stone (`0` `.rs` files, `2.86 MB` stripped), the compiler reaches a 3-way bit-for-bit LLVM 23 IR fixed point (`seed.ll == stage2.ll == stage3.ll`, `0 B` diff), writes five live-verified zero-LLVM x86-64 and ARM64 binaries under `env -i`, supports resumable multi-shot algebraic effects and `extern "C"` FFI, and compiles a 14-module headless KiCad 10 engine that runs 100k-track `--all-rules` DRC in `81.97 ms`.

| Fact-check area | Verified Stone 0.2.0 measurement |
|---|---|
| Pure self-hosting | `0` `.rs` files, `0` Rust on `PATH`; `sh bootstrap/build-standalone.sh` (~90s) converges `seed.ll == stage2.ll == stage3.ll` (`16,395,634 B`, `814` fns, SHA-256 `a91972fa...`); `2.86 MB` stripped compiler (`15.7x` smaller than `blood 0.0.20`). |
| Zero-LLVM 5 targets (`env -i`) | Linux x64 ELF64 (`1,598 B` / `2,081 B`), Linux ARM64 ELF64 (`2,448 B` / `2,920 B`, `qemu-aarch64` live), Win11 PE32+ (`2,560 B` / `3,072 B`, Build 26300 live), macOS x64 (`4,244 B`) & Apple Silicon ARM64 (`16,628 B`, `codesign --verify --verbose=4` `valid on disk`). |
| KiCad 10 headless engine | `ports/stone-kicad/` (CLI/FFI only, not desktop GUI): `16/16` default + `12/12` exact `--all-rules` parity (`451/451` T3 DRC `81.97 ms` vs C++20 `160.59 ms` / Blood `503.63 ms` / KiCad `6,194 ms`; `595/595` T4 ERC `11.10 ms`; `46.68 MB` RSS; `965 KB` CLI / `378 KB` `.so`). |
| Verification gates | `8/8` `compiler-stone/bootstrap.sh`, `100.00 / 100.00` `bench/hillclimb.py`, `1.5 ms` check cache, `201-282 B` `wasm32`, `65/65` `canon/`+`pkg/` modules passing `stone test`. |
| Memory runtime | Deterministic RC-1 + scope drops: `2.42 MB` peak RSS, `0` GC sweeps across 200k allocation churn. |

**Security disclosure.** Stone reports passing NIST FIPS 202/203 and SP 800-38D known-answer tests, live `example.com` and `cloudflare.com` interoperability, `55/55` bidirectional `zstd` CLI interop, and clean ASan+LSan+UBSan runs. An independent external third-party human cryptographic audit is pending. No FIPS certification is claimed.

## Founder FAQ

### Is Rust still needed to build or test Stone 0.2.0?

No. The repository has `0` `.rs` files and zero Rust package manifests or lockfiles. Bootstrap with `sh bootstrap/build-standalone.sh` (~90s) from `bootstrap/stonec_seed.ll.gz` (`1.7 MB` gz, `16,395,634 B` LLVM 23 IR) and `runtime/stone_rt.c` (`654 KB` OS/crypto runtime; zero C11 emitted for Stone source code).

### What does `runtime/stone_rt.c` do?

It is Stone's C11 OS, threading, RC-1 memory, cryptography, TLS 1.3, and Zstd support library linked by full LLVM 23 builds. Stone code itself compiles straight from Stone AST to LLVM 23 IR or direct x86-64/ARM64 machine code with zero C11 generated for Stone functions.

### What is the scope of `ports/stone-kicad/`?

It is a 14-module headless CLI and C-FFI engine implementing PCB/schematic parsing, DRC, ERC, copper zones, `.kicad_dru` custom rules, `.kicad_sym`/`.kicad_mod` libraries, Gerbers, Drill, SVG, and 3D STEP AP214 / VRML 2.0 export. It is not a replacement for KiCad's wxWidgets/OpenGL desktop GUI.

### Is the bundled cryptography ready for production secrets?

Treat it as experimental. Stone passes NIST FIPS 202/203 and SP 800-38D KATs, live HTTPS PQ-TLS 1.3 interop (`example.com` HTTP 200, `cloudflare.com` HTTP 301), `55/55` bidirectional `zstd` interop, and ASan+LSan+UBSan cleanly. **An independent external third-party human cryptographic audit is pending** ([SECURITY.md](../../SECURITY.md)).

## Image descriptions

- **[Launch hero](assets/astra_hero_1600x900.png)** — Exploded limestone, gold, and slate architectural keystone mark paired with Petra native renders.
- **[Social preview](assets/astra_og_1200x630.png)** — Faceted keystone rendered by Lithophone inside a gold frame for 1200x630 Open Graph previews.
- **[Engineering sheet](assets/astra_architecture_card_1600x900.png)** — Five Lithophone renders paired with Stone compiler, verification, and security disclosure notes. Keep the pending external audit disclosure alongside any cryptography citation.
