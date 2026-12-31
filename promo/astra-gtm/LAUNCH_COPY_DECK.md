# Stone 0.2.0 · Launch copy

**Destination:** [github.com/new-stone-age/stone](https://github.com/new-stone-age/stone). Stone 0.2.0 is 100% pure self-hosted in Stone (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap) and ships an [offline interactive explorer](index.html). Both `bootstrap/bin/stone` and `bootstrap/bin/stonec` identify as `stone 0.2.0 (self-hosted pure-Stone LLVM 23 compiler)`.

**Editorial use:** Keep the security disclosure beside any cryptography excerpt. Each channel brief below poses one specific engineering question and stands on its own.

## Show HN

[HN asks authors to write their own submissions and comments](https://news.ycombinator.com/newsguidelines.html). Use the title and comment below as a technical brief and write the final phrasing in your own voice, linking directly to the [runnable repository](https://github.com/new-stone-age/stone).

### Title

Show HN: Stone 0.2.0, 100% pure-Stone compiler & runtime (0 C/Rust), 1.01s 1BRC, OpenGL KiCad

### Top comment

I work on Stone. For 0.2.0 (`v0.2.2` prebuilt binaries on Linux/macOS/Windows) we deleted both the Rust bootstrap host and the C runtime completely (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap) and verified everything through our pure-Stone compiler (`compiler-stone/`, 16 modules, `78/78` unit tests) and freestanding runtime (`runtime/`, 14 modules) compiling directly to LLVM 23 IR.

One small compiler detail you can disassemble yourself: take signed 64-bit division (`n / d`) inside a function `quotient(n, d)`. Signed division on x86-64 can fault in two separate ways, on `d == 0` and on `i64::MIN / -1`.

With no precondition, pure-Stone `0.2.0` emits 44 bytes of guards (9 instructions) before `cqo; idiv rcx` in an 892-byte static ELF64. Add `requires { d != 0 }` and the 10-byte zero test at the division site disappears while the 34-byte `i64::MIN / -1` overflow check stays (`915 B` including the public entry guard). Tighten the contract to `requires { d > 0 }` and the remaining 34-byte overflow check drops as well, leaving five bytes at the division site (`48 99 48 f7 f9`) in an 881-byte ELF64.

Reproduce locally with zero Rust and zero C/H runtime source:

```sh
sh bootstrap/build-standalone.sh        # double 3-way LLVM 23 IR fixed point (compiler + runtime)
env -i ./bootstrap/bin/stone emit-elf quotient.stone quotient.elf
objdump -D -b binary -m i386:x86-64 -M intel --start-address=120 quotient.elf
```

You can also open `promo/astra-gtm/index.html` offline to toggle the three contracts, step through five live zero-LLVM targets (`env -i`, Linux x86-64 & ARM64 ELF64, Windows 11 PE32+, Intel & Apple Silicon `codesign`-valid Mach-O), and inspect our live workloads:
- **1BRC #1 overall (`bench/1brc/stone_1brc.stone`):** `1B` rows (`13.80 GB`, 413 UTF-8 stations) in `1.01 s` median (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `420.1 KiB` stripped, 5/5 exact SHA-256 `4924cd96...`), beating AVX2 C++20 (`1.787 s` orig / `1.166 s` `MADV_DONTNEED` parity), AVX2 Rust (`1.799 s` orig / `1.526 s` parity), and DuckDB 2.0.1 (`12.789 s`).
- **KiCad 10 CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`):** headless `81.97 ms` T3 100k-track `--all-rules` DRC (`451/451`) vs `160.59 ms` C++20 `-O3` and `503.63 ms` Blood (`46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`), plus a `973 KB` stripped Native OpenGL 3.3 Desktop GUI (`src/{gl,gui}.stone`, zero C wrappers, zero wxWidgets) that opens the T3 PCB + runs 451 DRC rules + renders the first 1280×720 frame in `325.5 ms` (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).

For compiler authors reading the disassembly: how do you prefer to handle `requires` checks on `pub fn` boundaries versus internal callers where the caller already proved the precondition?

Security note for the 100% pure-Stone crypto/TLS stack (`runtime/crypto.stone`, `runtime/zstd.stone`, and `pkg/pqc/`, zero OpenSSL/libzstd): inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ runs at `2,695.44 MiB/s` raw AES-256-GCM encrypt (`2.7×` faster than the retired C runtime) and `3,246.39 MiB/s` decrypt; we report passing NIST FIPS 202/203 and SP 800-38D KATs, live PQ-TLS 1.3 interop with `example.com` (HTTP 200) and `cloudflare.com` (HTTP 301), 55/55 bidirectional `zstd` CLI interop, and clean ASan+LSan+UBSan runs. No independent external third-party human cryptographic audit has been performed (`SECURITY.md`); production workloads needing externally audited or FIPS-validated crypto can swap via zero-C lexical DI to `pkg/openssl` or `pkg/awslc`.

## Lobsters engineering note

### Splitting signed division hazards across `requires` contracts in a self-hosted x86-64 emitter

In Stone 0.2.0 (`compiler-stone/codegen_x64.stone`), signed 64-bit division (`n / d`) tracks zero-divisor safety and `i64::MIN / -1` overflow safety separately during code generation.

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

Everything in this capture came from our 100% pure-Stone compiler and 14-module freestanding runtime (`0` `.rs`, `0` `.c`, `0` `.h`; `6.55 MiB` stripped compiler, `6.6×` smaller than `blood 0.0.20` at `45.0 MB`), verified through a double 3-way LLVM 23 IR fixed point (`0 B` diff): compiler `seed.ll == stage2.ll == stage3.ll` over `27,306,801 B` (`1,185` fns, SHA-256 `c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb`) and Linux runtime `rt_seed.ll == stage2_rt.ll == stage3_rt.ll` over `4,822,242 B` (`964` fns, SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`), plus cross-OS runtime seeds for Linux ARM64 (`683 KiB`), macOS ARM64 (`682 KiB`), macOS x64 (`686 KiB`), and Windows 11 (`693 KiB`).

For other compiler authors: when generating a `pub fn` with a `requires` clause, do you emit a single guarded entry point or split into checked external and unchecked internal entry symbols?

*Security disclosure:* Stone's 100% pure-Stone crypto/TLS stack (`0` OpenSSL, `0` `libzstd`, `2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec AES-NI) passes NIST FIPS 202/203 and SP 800-38D KATs, live `example.com` and `cloudflare.com` interop, and ASan+LSan+UBSan. No independent external third-party human cryptographic audit has been performed ([SECURITY.md](../../SECURITY.md)).

## X / Twitter · eight posts

Attach the [launch hero](assets/astra_hero_1600x900.png) to post 1 and the [engineering sheet](assets/astra_architecture_card_1600x900.png) to post 7.

```text
1/8 Stone 0.2.0 is 100% pure-Stone: 0 .rs, 0 .c, 0 .h in compiler, runtime & bootstrap (6.55 MiB stripped, 6.6x smaller than Blood). One bootstrap hits a double 3-way LLVM 23 IR fixed point (16-mod compiler + 5 OS/arch runtime seeds). Here is how to verify it.
```

```text
2/8 Start with signed division n / d. With no contract, stone 0.2.0 emits 44 B of guards before cqo/idiv (892 B ELF). Require d != 0 and the 10 B zero test vanishes while the 34 B MIN/-1 guard stays. Require d > 0 and division drops to 5 bytes: 48 99 48 f7 f9 (881 B).
```

```text
3/8 Under env -i (no clang, gcc, ld, link.exe, or Xcode), one compiler writes 5 live targets with f64, structs, Vec<i64>, and OOB exit 101: Linux x64 (1,598 B) & ARM64 (2,448 B / 2,920 B), Win11 PE32+ (2,560 B), macOS x64 (4,244 B) & Apple Silicon Mach-O (16,628 B).
```

```text
4/8 Verification gates (0 Rust, 0 C/H): 12/12 tests/stone/*.stone suites (79/79 ASan/UBSan tests + 17-suite fuzzer + 3/3 BFS verify), 8/8 bare-metal gate, 68/68 canon/+pkg/, 100.00/100 hillclimb, 2.6 ms cached check, 312 B wasm32, and 5 OS/arch seeds.
```

```text
5/8 1BRC #1 overall (bench/1brc/stone_1brc.stone): 1B rows (13.80 GB) in 1.01 s median (1.00 s min, 13.66 GB/s, 990M rows/s, 420.1 KiB stripped, 5/5 exact SHA-256), beating AVX2 C++20 (1.787 s / 1.166 s parity), AVX2 Rust (1.799 s / 1.526 s), and DuckDB (12.789 s).
```

```text
6/8 KiCad 10 CLI/FFI + Native OpenGL 3.3 Desktop GUI (ports/stone-kicad/, 0 C wrappers, 0 wxWidgets): 451/451 T3 DRC in 81.97 ms (46.68 MB RSS); 973 KB GUI opens 100k-track PCB + 451 DRC + first 1280x720 frame in 325.5 ms vs pcbnew 4.20 s (12.9x faster).
```

```text
7/8 Pure-Stone crypto (0 OpenSSL, 0 libzstd): 2,695.44 MiB/s enc & 3,246.39 dec AES-NI, ML-KEM-768, PQ-TLS 1.3 (example.com 200, cloudflare.com 301), 55/55 zstd. Passes FIPS 202/203, SP 800-38D KATs & ASan+LSan+UBSan; external human audit pending.
```

```text
8/8 Explore live demos at https://new-stone-age.github.io/stone/ or install prebuilt v0.2.1 binaries / bootstrap via sh bootstrap/build-standalone.sh. Ownership without lifetimes, Unsafe office, multi-shot effects, Demonstratio. https://github.com/new-stone-age/stone
```

## r/ProgrammingLanguages

### Splitting division-by-zero from signed overflow inside a self-hosted compiler

I work on [Stone](https://github.com/new-stone-age/stone), a 100% pure self-hosted LLVM 23 systems language with a 100% pure-Stone freestanding runtime (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap; `6.55 MiB` stripped compiler), compile-time ownership without lifetime syntax, explicit `Unsafe` capability offices, resumable 0-shot/single-shot/multi-shot algebraic effect handlers, first-class `extern "C"` FFI, an interval contract pass (`Demonstratio`), and an exhaustive BFS `verify` model checker.

We moved our interactive division proof example onto the pure-Stone 0.2.0 x86-64 direct backend (`compiler-stone/codegen_x64.stone`) and inspected how each precondition changes the emitted bytes:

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

*Release security note:* Stone's 100% pure-Stone crypto/TLS stack (`runtime/crypto.stone`, `2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec AES-NI) passes NIST FIPS 202/203 and SP 800-38D KATs, live `example.com` and `cloudflare.com` interop, and ASan+LSan+UBSan. No independent external third-party human cryptographic audit has been performed ([SECURITY.md](../../SECURITY.md)).

## r/systems

### 1.01s 1BRC #1, 325.5 ms OpenGL 3.3 KiCad GUI, and five live zero-LLVM binaries from a 6.55 MiB 100% pure-Stone compiler & runtime

We just cut Stone 0.2.0 / `v0.2.2` ([github.com/new-stone-age/stone](https://github.com/new-stone-age/stone), MIT OR Apache-2.0). Both the Rust bootstrap toolchain and the C runtime are completely gone (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap). Running `sh bootstrap/build-standalone.sh` verifies a **double 3-way bit-for-bit pure LLVM 23 IR fixed point** (`0 B` diff): compiler `bootstrap/stonec_seed.ll.gz` (`2.86 MiB` gz, `27,306,801 B` raw, `1,185` fns, SHA-256 `c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb`) and Linux freestanding runtime `bootstrap/stone_rt_seed.ll.gz` (`687 KiB` gz, `4,822,242 B` raw, `964` fns, SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`), plus cross-OS runtime seeds for Linux ARM64 (`683 KiB`), macOS ARM64 (`682 KiB`), macOS x64 (`686 KiB`), and Windows 11 (`693 KiB`) verified to ELF / Mach-O / COFF `.obj` with zero POSIX leaks on Windows.

Three concrete systems artifacts you can inspect locally:

1. **One Billion Row Challenge (`bench/1brc/stone_1brc.stone`) — #1 Overall:**
   - `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` peak RSS, `420.1 KiB` stripped, 5/5 exact SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`).
   - Beats original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`).

2. **Five live-verified zero-LLVM targets under `env -i`** (zero `clang`, `gcc`, `ld`, `link.exe`, or Xcode; supports `f64`, structs, dynamic `Vec<i64>`, OOB trap `EXIT=101`):

| Target | `native_hello.stone` | Full `f64`+struct+`Vec` | Live verification |
|---|---:|---:|---|
| Linux `x86_64` ELF64 (`emit-elf`) | 1,598 B | 2,081 B | Live `EXIT=0` / OOB `101` |
| Linux `ARM64` ELF64 (`emit-arm64-elf`) | 2,448 B | 2,920 B | Live via `qemu-aarch64-static`, 625 insns, 0 invalid opcodes |
| Windows 11 `x86_64` PE32+ (`emit-pe`) | 2,560 B | 3,072 B (`VirtualAlloc`) | Live on Win11 Home Build 26300 |
| macOS `x86_64` Mach-O (`emit-macho`) | 4,244 B | — | Live on macOS 26.7.4 (`25G429`), Apple `codesign --verify --verbose=4` `valid on disk` |
| Apple Silicon `ARM64` Mach-O (`emit-arm64-macho`) | 16,628 B | — | Apple `codesign --verify --verbose=4` on macOS 26.7.4 `valid on disk`, 4/4 SHA-256 slots |

3. **KiCad 10 Headless CLI/FFI + Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/`):**
   - Headless CLI/FFI (`16/16` default + `12/12` exact `--all-rules` parity): `451/451` T3 100k-seg DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms`; `46.68 MB` peak RSS; `965 KB` stripped CLI / `378 KB` `.so`; STEP AP214 (`17.84 ms`), VRML 2.0 (`17.89 ms`), Gerbers (`20.50 ms`), Drill (`16.77 ms`), SVG (`14.98 ms` / `17.33 ms`); ASan+LSan+UBSan clean.
   - Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets): opens 100k-track T3 PCB + runs 451 DRC rules + renders first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).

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

*Security disclosure:* Stone's 100% pure-Stone crypto/TLS stack (`runtime/crypto.stone`: `2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ, ML-KEM-768, WOTS+/XMSS, live PQ-TLS 1.3 against `example.com` and `cloudflare.com`, `55/55` bidirectional `zstd` interop) passes NIST FIPS 202/203 and SP 800-38D KATs and ASan+LSan+UBSan. No independent external third-party human cryptographic audit has been performed ([SECURITY.md](../../SECURITY.md)).

The offline hex inspector is in `promo/astra-gtm/index.html`. Which ELF/PE/Mach-O loader field would you check first when validating a self-written emitter?

## Engineering release essay

### Stone 0.2.0: zero Rust, zero C, and checking every byte

*By the Stone team at ModularDevLabs*

Until this release, Stone relied on both a host-language compiler and a C runtime support layer. Keeping external host code around hides compiler limitations behind escape hatches.

In Stone 0.2.0, there is zero `.rs`, zero `.c`, and zero `.h` in the compiler, runtime, and bootstrap. `compiler-stone/` (16 strictly acyclic modules: `ast`, `lexer`, `parser`, `typeck`, `ownership`, `verifier`, `codegen_c`, `codegen_wasm`, `codegen_llvm`, `codegen_x64`, `main`, `arm64`, `driver`, `fmt`, `lint`, `lsp`; `78/78` unit tests) strips to `6.55 MiB` (`6.6×` smaller than `blood 0.0.20` at `45.0 MB`), and `runtime/` (14 pure-Stone freestanding modules: `rt.stone`, `ffi.stone`, `mem.stone`, `val.stone`, `obj.stone`, `str.stone`, `vec.stone`, `map.stone`, `offices.stone`, `parallel.stone`, `json.stone`, `net_media.stone`, `crypto.stone`, `zstd.stone`) compiles directly to freestanding LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning (Linux libc/libm/libpthread, macOS libSystem, Windows 11 UCRT/Kernel32/Advapi32/Winsock2 — the same architecture as Rust, Zig, Go, and Blood).

Running `sh bootstrap/build-standalone.sh` verifies a **double 3-way bit-for-bit LLVM 23 IR fixed point** (`0 B` diff): compiler `bootstrap/stonec_seed.ll.gz` (`2.86 MiB` gz, `27,306,801 B` raw, `1,185` fns, `seed.ll == stage2.ll == stage3.ll`, SHA-256 `c352b3bcebcad9feb3cfc20d228a2280eb4b3d0a20d712a9b98b3d05576b9ccb`) and Linux runtime `bootstrap/stone_rt_seed.ll.gz` (`687 KiB` gz, `4,822,242 B` raw, `964` fns, `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`, SHA-256 `7dfbbc6e920952db6ba428c35d1fe055f7fd4a47fb45e1cbe0c795dc9579958c`), paired with cross-OS runtime seeds for Linux ARM64 (`683 KiB`), macOS ARM64 (`682 KiB`), macOS x64 (`686 KiB`), and Windows 11 (`693 KiB`) verified to ELF / Mach-O / COFF `.obj` with zero POSIX leaks on Windows.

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

Direct machine-code emission now spans both x86-64 (`compiler-stone/codegen_x64.stone`) and ARM64 (`compiler-stone/arm64.stone`). Under `env -i`, `./bootstrap/bin/stone` emits runnable binaries supporting IEEE-754 `f64`, structs, dynamic `Vec<i64>`, and deterministic out-of-bounds traps (`EXIT=101`): Linux x86-64 ELF64 (`1,598 B` / `2,081 B`), Linux ARM64 ELF64 (`2,448 B` / `2,920 B`, live via `qemu-aarch64-static`, `625` insns, `0` invalid opcodes), Windows 11 PE32+ (`2,560 B` / `3,072 B` w/ `VirtualAlloc`, live on Build 26300), macOS x86-64 Mach-O (`4,244 B`, live on macOS 26.7.4 `25G429`, Apple `codesign --verify --verbose=4` `valid on disk`), and Apple Silicon ARM64 Mach-O (`16,628 B`, 16 KB page alignment, `codesign --verify --verbose=4` `valid on disk`, `4/4` SHA-256 slots).

#### Stress-testing pure-Stone on 1BRC and KiCad 10 (CLI/FFI + Native OpenGL 3.3 GUI)

On the One Billion Row Challenge (`bench/1brc/stone_1brc.stone`), pure-Stone processes `1,000,000,000` rows (`13.80 GB`, 413 UTF-8 stations) in **`1.01 s` median** (**`1.00 s` min**, **`13.66 GB/s`**, `990M rows/s`, `12.95 s` User CPU, `2.99 GB` Peak RSS, `420.1 KiB` stripped, 5/5 exact SHA-256 `4924cd9618c8f0bcb9373e24008e0fe7de0a5d5ec4800b5102974476e0c35b68`) — finishing #1 overall ahead of original AVX2 C++20 (`1.787 s`, `1.77×`), original AVX2 Rust (`1.799 s`, `1.78×`), strict `MADV_DONTNEED`-parity AVX2 C++20 (`1.166 s`, `1.15×`), strict-parity AVX2 Rust (`1.526 s`, `1.51×`), and DuckDB 2.0.1 (`12.789 s`, `12.7×`).

On KiCad 10 (`ports/stone-kicad/`), Stone ships both a 14-module headless CLI/C-FFI engine (`16/16` default + `12/12` exact `--all-rules` parity: `451/451` T3 100k-seg DRC in `81.97 ms` vs C++20 `160.59 ms`, Blood `503.63 ms`, KiCad `6,194 ms`; `595/595` T4 ERC in `11.10 ms`; `46.68 MB` peak RSS; `965 KB` CLI / `378 KB` `.so`; STEP `17.84 ms`, VRML `17.89 ms`, Gerber `20.50 ms`, Drill `16.77 ms`, SVG `14.98 ms` / `17.33 ms`) and a **Native OpenGL 3.3 Desktop GUI** (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets) that opens the 100k-track T3 PCB + runs 451 DRC rules + renders the first 1280×720 frame in **`325.5 ms`** (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster).

#### Cryptographic disclosure

Stone implements LLVM 23 inline x86-64 AES-NI + 4-way Karatsuba PCLMULQDQ (`runtime/crypto.stone` + runtime `cpuid` dispatch & portable fallback) at `2,695.44 MiB/s` raw AES-256-GCM encrypt (`2.7×` faster than the retired C runtime) and `3,246.39 MiB/s` decrypt, plus FIPS 203 ML-KEM-768, WOTS+/XMSS, FIPS 202 SHA3-256, live HTTPS PQ-TLS 1.3 (`example.com` HTTP 200, `cloudflare.com` HTTP 301), and `55/55` bidirectional `zstd` CLI interop (`-1`..`-19`) in pure Stone (`runtime/zstd.stone` and `pkg/pqc/`) with zero OpenSSL and zero `libzstd`. We report passing NIST FIPS 202/203 and SP 800-38D known-answer tests, live public interop, and clean ASan+LSan+UBSan runs. **No independent external third-party human cryptographic audit has been performed** ([SECURITY.md](../../SECURITY.md)).

## Press brief

### ModularDevLabs releases Stone 0.2.0: 100% pure-Stone compiler and freestanding runtime (0 Rust, 0 C), 1.01s 1BRC #1, and Native OpenGL 3.3 KiCad GUI

ModularDevLabs released Stone 0.2.0 (`v0.2.2` prebuilt binaries) under the MIT OR Apache-2.0. Written 100% in Stone (`0` `.rs`, `0` `.c`, `0` `.h` in compiler, runtime, and bootstrap; `6.55 MiB` stripped compiler), Stone reaches a double 3-way bit-for-bit LLVM 23 IR fixed point (compiler + freestanding runtime), finishes #1 overall on 1BRC (`1.01 s` median), runs pure-Stone AES-NI at `2,695.44 MiB/s` encrypt / `3,246.39 MiB/s` decrypt, writes five live-verified zero-LLVM targets under `env -i`, and ships both a headless KiCad 10 CLI/FFI engine (`81.97 ms` DRC) and a Native OpenGL 3.3 Desktop GUI (`325.5 ms` vs `pcbnew` `4.20 s`).

| Fact-check area | Verified Stone 0.2.0 measurement |
|---|---|
| Pure-Stone compiler & runtime | `0` `.rs`, `0` `.c`, `0` `.h` in compiler (`compiler-stone/`, 16 mods, `78/78` unit tests), freestanding runtime (`runtime/`, 14 mods), and bootstrap; `6.55 MiB` stripped compiler (`6.6×` smaller than `blood 0.0.20` at `45.0 MB`). |
| Double 3-way LLVM 23 fixed point & 5 OS/arch seeds | `sh bootstrap/build-standalone.sh` (`0 B` diff): compiler `stonec_seed.ll.gz` (`2.86 MiB` gz, `27,306,801 B`, `1,185` fns, SHA-256 `c352b3bc...`) + Linux runtime `stone_rt_seed.ll.gz` (`687 KiB` gz, `4,822,242 B`, `964` fns, SHA-256 `7dfbbc6e...`) + Linux ARM64 (`683 KiB`), macOS ARM64 (`682 KiB`), macOS x64 (`686 KiB`), Windows 11 (`693 KiB`) seeds verified to ELF / Mach-O / COFF `.obj` (zero POSIX leaks on Windows). |
| 1BRC #1 overall (`bench/1brc/stone_1brc.stone`) | `1B` rows (`13.80 GB`, 413 stations) in `1.01 s` median (`1.00 s` min, `13.66 GB/s`, `990M rows/s`, `12.95 s` CPU, `2.99 GB` RSS, `420.1 KiB` stripped, 5/5 SHA-256 `4924cd96...`); beats AVX2 C++20 (`1.787 s` / `1.166 s`), AVX2 Rust (`1.799 s` / `1.526 s`), DuckDB 2.0.1 (`12.789 s`). |
| Zero-LLVM 5 targets (`env -i`) | Linux x64 ELF64 (`1,598 B` / `2,081 B`), Linux ARM64 ELF64 (`2,448 B` / `2,920 B`, `qemu-aarch64` live), Win11 PE32+ (`2,560 B` / `3,072 B`, Build 26300 live), macOS x64 (`4,244 B`) & Apple Silicon ARM64 (`16,628 B`, `codesign --verify --verbose=4` `valid on disk`). |
| KiCad 10 CLI/FFI + OpenGL 3.3 GUI | `ports/stone-kicad/`: Headless `451/451` T3 DRC `81.97 ms`, `595/595` T4 ERC `11.10 ms`, `46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`; Native OpenGL 3.3 GUI (`src/{gl,gui}.stone`, `973 KB`, zero C wrappers, zero wxWidgets) `325.5 ms` T3 open+451 DRC+first 1280×720 frame (`256.9 MB` RSS) vs `pcbnew` `4.20 s` (`451.0 MB`, `12.9×` faster). |
| Pure-Stone AES-NI & PQ crypto | `runtime/crypto.stone` (0 OpenSSL, 0 `libzstd`): `2,695.44 MiB/s` enc / `3,246.39 MiB/s` dec (`2.7×` faster than retired C runtime), ML-KEM-768, WOTS+/XMSS, SHA3-256, live PQ-TLS 1.3 (`example.com` 200, `cloudflare.com` 301), `55/55` `zstd` CLI interop; swappable to `pkg/openssl` / `pkg/awslc` via zero-C lexical DI. |
| Verification gates & memory | `12/12` `tests/stone/*.stone` (`79/79` ASan/UBSan tests + 17-suite mutation fuzzer + `3/3` BFS `verify`), `8/8` bare-metal multi-arch gate, `68/68` `canon/`+`pkg/` modules (including `pkg/engine3d`, `pkg/openssl`, `pkg/awslc`), `100.00 / 100.00` `bench/hillclimb.py` (`312 B` `wasm32`, `2.6 ms` cached check), Perceus-style RC elision & reuse. |

**Security disclosure.** Stone reports passing NIST FIPS 202/203 and SP 800-38D known-answer tests, live `example.com` and `cloudflare.com` interoperability, `55/55` bidirectional `zstd` CLI interop, and clean ASan+LSan+UBSan runs. No independent external third-party human cryptographic audit has been performed. No FIPS certification is claimed.

## Founder FAQ

### Is Rust or C still needed to build or test Stone 0.2.0?

No. Stone has `0` `.rs`, `0` `.c`, and `0` `.h` files in its compiler, runtime, and bootstrap. Bootstrap with `sh bootstrap/build-standalone.sh` from `bootstrap/stonec_seed.ll.gz` (`2.86 MiB` gz, `27,306,801 B` raw, `1,185` fns) and `bootstrap/stone_rt_seed.ll.gz` (`687 KiB` gz, `4,822,242 B` raw, `964` fns) to verify the double 3-way pure LLVM 23 IR fixed point (`0 B` diff), alongside the 5 OS/arch runtime seeds for Linux x64/ARM64, macOS ARM64/x64, and Windows 11.

### Wait — is there any C code in Stone?

No. Stone has **zero `.c` and zero `.h` files** in its compiler, runtime, and bootstrap. The 14-module freestanding runtime (`runtime/*.stone`) compiles directly to freestanding LLVM 23 IR via `stone emit-llvm --no-runtime` and calls host OS libraries directly via `extern "C"` with compile-time 3-OS branch pruning (Linux libc/libm/libpthread, macOS libSystem, Windows 11 UCRT/Kernel32/Advapi32/Winsock2 — the same architecture as Rust, Zig, Go, and Blood).

### What is the scope of `ports/stone-kicad/`?

It ships both a 14-module headless CLI and C-FFI engine (`81.97 ms` T3 DRC `451/451`, `11.10 ms` T4 ERC `595/595`, copper zones, `.kicad_dru` custom rules, `.kicad_sym`/`.kicad_mod` libraries, Gerbers, Drill, SVG, STEP AP214 / VRML 2.0, `46.68 MB` RSS, `965 KB` CLI / `378 KB` `.so`) and a pure-Stone Native OpenGL 3.3 Desktop GUI (`ports/stone-kicad/src/{gl,gui}.stone`, `973 KB` stripped, zero C wrappers, zero wxWidgets) that opens the 100k-track T3 PCB + runs 451 DRC rules + renders the first 1280×720 frame in `325.5 ms` (`256.9 MB` RSS) vs KiCad 10.0.9 `pcbnew` `4.20 s` (`451.0 MB` RSS, `12.9×` faster). It targets fast viewing, verification, and export rather than replacing KiCad's entire CAD authoring suite.

### Has the bundled cryptography been independently audited?

No. Stone's 100% pure-Stone crypto (`runtime/crypto.stone` at `2,695.44 MiB/s` encrypt / `3,246.39 MiB/s` decrypt AES-NI + 4-way Karatsuba PCLMULQDQ, plus `pkg/pqc/`) passes NIST FIPS 202/203 and SP 800-38D KATs, live HTTPS PQ-TLS 1.3 interop (`example.com` HTTP 200, `cloudflare.com` HTTP 301), `55/55` bidirectional `zstd` interop, and ASan+LSan+UBSan cleanly. **No independent external third-party human cryptographic audit has been performed** ([SECURITY.md](../../SECURITY.md)).

## Image descriptions

- **[Launch hero](assets/astra_hero_1600x900.png)** — Exploded limestone, gold, and slate architectural keystone mark paired with Petra native renders.
- **[Social preview](assets/astra_og_1200x630.png)** — Obsidian and International Klein Blue Stone 0.2.0 hero card (monolith, cobalt compass horizon, contour waves, and lockup) for 1200×630 Open Graph previews.
- **[Engineering sheet](assets/astra_architecture_card_1600x900.png)** — Five Lithophone renders paired with Stone compiler, verification, and security disclosure notes. Keep the cryptographic disclosure alongside any cryptography citation.
