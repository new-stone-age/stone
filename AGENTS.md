# AGENTS.md — Stone 0.2.0 Repository Guide for Coding Agents

**Welcome to the New Stone Age.** This repository contains **Stone 0.2.0**, a 100% pure self-hosted systems programming language (`0` `.rs`, `0` `.c`, `0` `.h` in `compiler-stone/`, `runtime/`, and `bootstrap/`).

> **Writing Stone code?** Read [`SKILL.md`](SKILL.md) (or [`site/llms-full.txt`](site/llms-full.txt)) first for exact syntax, Rust/Go/TS pitfall avoidance, and copy-paste templates.

## Hard Repository Invariants

1. **Zero Rust & Zero C in compiler, runtime, and bootstrap:** Never add `.rs`, `.c`, `.h`, `Cargo.toml`, or `Cargo.lock` files under `compiler-stone/`, `runtime/`, or `bootstrap/`. CI enforces this strictly.
2. **Double 3-way bit-for-bit LLVM 23 fixed point:** If you modify `compiler-stone/` or `runtime/`, rebuild and verify convergence (`0 B` diff for both `seed.ll == stage2.ll == stage3.ll` and `rt_seed.ll == stage2_rt.ll == stage3_rt.ll`) and refresh all 5 OS runtime seeds (`bootstrap/stone_rt_seed*.ll.gz`) plus `bootstrap/stonec_seed.ll.gz`.
3. **Honest cryptographic disclosure:** Pure-Stone AES-NI, ML-KEM-768, WOTS+/XMSS, and hybrid PQ-TLS 1.3 pass NIST KATs, live HTTPS interop, and ASan+LSan+UBSan, and have not been independently audited (`SECURITY.md`). Never claim otherwise.

## Repository Layout

- `compiler-stone/` — 6 pure-Stone compiler modules (`main.stone`, `arm64.stone`, `driver.stone`, `fmt.stone`, `lint.stone`, `lsp.stone`)
- `runtime/` — 14 pure-Stone freestanding runtime modules (`rt`, `ffi`, `mem`, `val`, `obj`, `str`, `vec`, `map`, `offices`, `parallel`, `json`, `net_media`, `crypto`, `zstd`) with compile-time 3-OS branch pruning (`Ptr.target_os()`/`Ptr.target_arch()`)
- `bootstrap/` — `build-standalone.sh` (Linux/macOS), `build-standalone.ps1` (Windows 11), `install.sh`, and LLVM 23 IR seeds
- `canon/` (5 modules) & `pkg/` (61 first-party packages, including `pkg/engine3d`) — all 66/66 pass `stone test`
- `tests/stone/` — 9 pure-Stone regression suites (`47/47` tests + `3/3` BFS `verify` models)
- `ports/stone-kicad/` — KiCad 10 headless CLI/FFI engine + Native OpenGL 3.3 Desktop GUI (`src/{gl,gui}.stone`)
- `bench/1brc/stone_1brc.stone` — One Billion Row Challenge (`1.01 s` median, `#1` overall)
- `opus/` — 6 full showcases (`stone-age-3d` SOLSTICE 3D, `astra-opus`, `lithophone`, `cathedral-studio`, `breviarium-server`, `sanctum-playable`)
- `site/` — Editorial launch site (`index.html`, `getting-started.html`, `llms.txt`, `llms-full.txt`)
- `tools/stone-mcp.py` — Zero-dependency MCP server exposing `stone_check`, `stone_run`, `stone_test`, `stone_verify`, `stone_fmt`, `stone_docs`

## Verification Commands

```sh
# 1. Zero-Rust, zero-C standalone bootstrap (builds ./bootstrap/bin/stone)
sh bootstrap/build-standalone.sh

# 2. Core test suites & model checking
for t in tests/stone/*.stone; do ./bootstrap/bin/stone test "$t"; done
./bootstrap/bin/stone verify tests/stone/verify_models.stone

# 3. Full 8-stage bootstrap & 100.00/100.00 scorecard
bash compiler-stone/bootstrap.sh
python3 bench/hillclimb.py

# 4. GTM & website release checks
python3 -B promo/astra-gtm/tools/check.py
```

## Optional MCP Server Setup

Add Stone's built-in stdio MCP server to any MCP client (Claude Code, Codex, Cursor, Antigravity, OpenCode):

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
