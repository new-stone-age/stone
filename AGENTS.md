# AGENTS.md — Stone 0.2.0 Repository Guide for Coding Agents

**Welcome to the New Stone Age.** This repository contains **Stone 0.2.0**, a 100% pure self-hosted systems programming language (`0` `.rs`, `0` `.c`, `0` `.h` in `compiler-stone/`, `runtime/`, and `bootstrap/`).

> **Writing Stone code?** Read [`SKILL.md`](SKILL.md) (or [`site/llms-full.txt`](site/llms-full.txt)) first for exact syntax, Rust/Go/TS pitfall avoidance, and copy-paste templates.

## Hard Repository Invariants

1. **Zero Rust & Zero C in compiler, runtime, and bootstrap:** Never add `.rs`, `.c`, `.h`, `Cargo.toml`, or `Cargo.lock` files under `compiler-stone/`, `runtime/`, or `bootstrap/`. CI enforces this strictly.
2. **Double 3-way bit-for-bit LLVM 23 fixed point:** If you modify `compiler-stone/` or `runtime/`, rebuild and verify convergence (`0 B` diff for both `seed.ll == stage2.ll == stage3.ll` and `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`) and refresh all 5 OS runtime seeds (`bootstrap/stone_rt_seed*.ll.gz`) plus `bootstrap/stonec_seed.ll.gz`.
3. **Honest cryptographic disclosure:** Pure-Stone AES-NI, ML-KEM-768, WOTS+/XMSS, and hybrid PQ-TLS 1.3 pass NIST KATs, live HTTPS interop, and ASan+LSan+UBSan, and have **not** been independently audited (`SECURITY.md`). Production workloads needing externally audited or FIPS-validated cryptography can swap via zero-C lexical DI to `pkg/openssl` (`OpenSslCrypto`, `OpenSslTls`) or `pkg/awslc` (`AwsLcCrypto`, `AwsLcTls`). Never claim pure-Stone crypto is independently audited.

## Repository Layout

- `compiler-stone/` — `16` pure-Stone compiler modules (`ast.stone`, `lexer.stone`, `parser.stone`, `typeck.stone`, `ownership.stone`, `verifier.stone`, `codegen_c.stone`, `codegen_wasm.stone`, `codegen_llvm.stone`, `codegen_x64.stone`, `main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`; **`75/75` compiler unit tests**)
- `runtime/` — `14` pure-Stone freestanding runtime modules (`1,072` Stone fns: `rt`, `ffi`, `mem`, `val`, `obj`, `str`, `vec`, `map`, `offices`, `parallel`, `json`, `net_media`, `crypto`, `zstd`) with compile-time 3-OS branch pruning (`Ptr.target_os()`/`Ptr.target_arch()`) and Perceus-style RC elision & in-place reuse (`rc == 1` release, O(1) `tmp`-steal bind, `rc == 1` string concat reuse)
- `bootstrap/` — `build-standalone.sh` (Linux/macOS), `build-standalone.ps1` (Windows 11), `install.sh`, and 6 LLVM 23 IR seeds (`stonec_seed.ll.gz` + 5 OS runtime seeds; stripped `./bootstrap/bin/stone` is **`6.58 MiB`** / `6,904,744 B`)
- `canon/` (`5` modules) & `pkg/` (`63` first-party packages, including `pkg/engine3d`, `pkg/openssl`, `pkg/awslc`) — all `68/68` pass `stone test`
- `tests/stone/` — `12` pure-Stone regression & fuzz suites (`79/79` tests under `--asan`+LSan & `--ubsan`, including `17`-suite continuous mutation fuzzer `fuzz_suite.stone` covering `44` parser/decoder entrypoints, + `3/3` BFS `verify` models) plus `baremetal_verify.sh` (`8/8` multi-arch AArch64/x86-64/RISC-V 64 zero-relocation bare-metal gate)
- `ports/stone-kicad/` — `16`-module KiCad 10 headless CLI/FFI engine + Native OpenGL 3.3 Desktop GUI (`src/{gl,gui}.stone`)
- `bench/1brc/stone_1brc.stone` — One Billion Row Challenge (`1.01 s` median, `420.1 KiB` live stripped binary, `#1` overall)
- `opus/` — `6` full showcases (`stone-age-3d` SOLSTICE 3D, `astra-opus`, `lithophone`, `cathedral-studio`, `breviarium-server`, `sanctum-playable`)
- `site/` — Editorial launch site (`index.html`, `getting-started.html`, `llms.txt`, `llms-full.txt`)
- `tools/stone-mcp.py` — Zero-dependency MCP server exposing `stone_check`, `stone_verify`, `stone_fmt`, `stone_docs` (with fail-closed `--sandbox-root`), plus opt-in `stone_run`/`stone_test` (disabled by default; enable with `--allow-exec` or `STONE_MCP_ALLOW_EXEC=1`)

## Key Language Safety Rules for Agents

- **`Unsafe` capability office:** Raw-pointer operations (`Ptr.*` memory/MMIO/ASM/atomic ops) and `extern "C"` FFI calls require `needs { Unsafe }` or lexical `entrust { Unsafe } { ... }` (NOT granted by `Host`; transitively forbidden in `@sanctuary`; zero runtime overhead in hosted & `--no-runtime` bare-metal). Pure compile-time metadata (`Ptr.{target_os,target_arch,is_baremetal,size_of,align_of,offset_of,cpu_has_aesni,is_null,null,embed_bytes_len}`) remain safe.
- **`must_use` & `ensures`:** Unused `Result<...>` / `Option<...>` statements are compile errors (`let _ = ...` to explicitly discard). `ensures` postconditions are statically elided when proven by `Demonstratio` and deterministically trap at runtime otherwise.
- **Checked signed overflow:** ON by default at `-O0` (`stone build`/`run`/`test`), OFF in `--release` (`0%` overhead), overridable via `--overflow-checks` / `--no-overflow-checks` (`.wrapping_*` & `u*` remain wrapping).

## Verification Commands

```sh
# 1. Zero-Rust, zero-C standalone bootstrap (builds ./bootstrap/bin/stone)
sh bootstrap/build-standalone.sh

# 2. Core & fuzz test suites (12/12, 79 tests), bare-metal multi-arch gate (8/8) & model checking (3/3)
for t in tests/stone/*.stone; do ./bootstrap/bin/stone test "$t"; done
bash tests/stone/baremetal_verify.sh
./bootstrap/bin/stone verify tests/stone/verify_models.stone

# 3. Full 8-stage bootstrap & 100.00/100.00 scorecard
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py

# 4. GTM & website release checks
python3 -B promo/astra-gtm/tools/check.py
```

## Optional MCP Server Setup

Add Stone's built-in stdio MCP server to any MCP client (Claude Code, Codex, Cursor, Antigravity, OpenCode). Native code execution (`stone_run`, `stone_test`) is disabled by default; append `"--allow-exec"` to `args` (or set `STONE_MCP_ALLOW_EXEC=1`) only in trusted workspaces:

```json
{
  "mcpServers": {
    "stone": {
      "command": "python3",
      "args": ["tools/stone-mcp.py"]
    }
  }
}
```
