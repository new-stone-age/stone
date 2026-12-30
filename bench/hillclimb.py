#!/usr/bin/env python3
"""
Stone 0.2.0 Strict Automated Fitness & Verification Scorecard (100.00 pts).

Every gate is genuine, non-rubber-stamped, and fails closed:
  1. Compiler, Core Suites, ASan, Bare-Metal, Zero-Rust/C, MCP & 6/6 LLVM 23 Seeds (25.00 pts)
  2. Ownership, Borrowing & Linear Soundness (20.00 pts)
  3. Effects, Demonstratio Positive+Negative Soundness & Formal BFS verify (20.00 pts)
  4. Native -O3, WASM32 & Incremental Cache (15.00 pts)
  5. Full canon/ (5/5), Full pkg/ (63/63 + submodules), Product Suites & Bench Tests (20.00 pts)

Exits non-zero if ANY critical gate fails or total < 100.00.
"""

from __future__ import annotations

import concurrent.futures
import gzip
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Any, Dict, List, Tuple

ROOT = Path(__file__).resolve().parent.parent
STONE_BIN = Path(os.environ.get("STONE_BIN", str(ROOT / "bootstrap" / "bin" / "stone")))
if not STONE_BIN.exists():
    STONE_BIN = ROOT / "bootstrap" / "bin" / "stonec"

ENV = os.environ.copy()
MAX_WORKERS = max(2, min(8, os.cpu_count() or 4))


def run_cmd(cmd: List[str], cwd: Path = ROOT, timeout: int = 180, input_bytes: bytes | None = None):
    t0 = time.perf_counter()
    try:
        if input_bytes is not None:
            p = subprocess.run(
                cmd,
                cwd=str(cwd),
                env=ENV,
                input=input_bytes,
                capture_output=True,
                timeout=timeout,
            )
            dt_ms = (time.perf_counter() - t0) * 1000.0
            return (
                p.returncode,
                p.stdout.decode("utf-8", errors="replace"),
                p.stderr.decode("utf-8", errors="replace"),
                dt_ms,
            )
        p = subprocess.run(
            cmd,
            cwd=str(cwd),
            env=ENV,
            capture_output=True,
            text=True,
            timeout=timeout,
        )
        dt_ms = (time.perf_counter() - t0) * 1000.0
        return p.returncode, p.stdout, p.stderr, dt_ms
    except subprocess.TimeoutExpired:
        return 124, "", "TIMEOUT", (time.perf_counter() - t0) * 1000.0


def check_stone_snippet(src: str, extra_args: List[str] | None = None):
    extra_args = extra_args or []
    with tempfile.NamedTemporaryFile("w", suffix=".stone", delete=False, prefix="stone_hc_") as f:
        f.write(src)
        path = Path(f.name)
    try:
        return run_cmd([str(STONE_BIN), "--json", "check", "--no-cache", *extra_args, str(path)])
    finally:
        path.unlink(missing_ok=True)


def emit_llvm_snippet(src: str) -> Tuple[int, str, str]:
    with tempfile.TemporaryDirectory(prefix="stone_hc_ir_") as td:
        td_path = Path(td)
        src_p = td_path / "snippet.stone"
        ll_p = td_path / "snippet.ll"
        src_p.write_text(src, encoding="utf-8")
        rc, out, err, _ = run_cmd([str(STONE_BIN), "emit-llvm", str(src_p), str(ll_p)], timeout=120)
        ir = ll_p.read_text(encoding="utf-8", errors="replace") if ll_p.exists() else ""
        return rc, ir, (err or out)


def run_test_batch(paths: List[Path], extra_args: List[str] | None = None, timeout: int = 180) -> Tuple[int, List[str]]:
    extra_args = extra_args or []

    def _one(p: Path) -> Tuple[Path, int, str]:
        rc, out, err, _ = run_cmd([str(STONE_BIN), "test", *extra_args, str(p)], timeout=timeout)
        msg = (err or out).strip().splitlines()
        summary = msg[0][:120] if msg else f"rc={rc}"
        return p, rc, summary

    passed = 0
    failed: List[str] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=MAX_WORKERS) as ex:
        for p, rc, summary in ex.map(_one, paths):
            if rc == 0:
                passed += 1
            else:
                rel = str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p)
                failed.append(f"{rel} (rc={rc}: {summary})")
    return passed, failed


def score_compiler_and_gates(hard_failures: List[str]) -> Tuple[float, List[str]]:
    """25 pts: 16/16 compiler suites, 11/11 core tests, ASan+llvm-nm, bare-metal 8/8, zero-Rust/C, MCP security, 6/6 seeds."""
    pts = 0.0
    details: List[str] = []

    # 1a. E2E CLI smoke (also warms the pure-Stone runtime .bc cache before parallel sweeps) — 1.0 pt
    smoke = '''
@derive(Copy, Clone, Eq, Show)
pub struct Vec2 { pub x: i64, pub y: i64 }

impl Add for Vec2 {
    fn add(self, rhs: Vec2) -> Vec2 {
        Vec2 { x: self.x + rhs.x, y: self.y + rhs.y }
    }
}

pub fn main() -> u8 {
    let a = Vec2 { x: 3, y: 4 }
    let b = Vec2 { x: 10, y: 20 }
    let c = a + b
    assert c.x == 13 && c.y == 24
    0
}

test "closure and interpolation" {
    let add_one = |x: i64| x + 1
    let r = add_one(41)
    let msg = "val=${r}"
    assert msg == "val=42"
}
'''
    with tempfile.NamedTemporaryFile("w", suffix=".stone", delete=False, prefix="stone_hc_smoke_") as f:
        f.write(smoke)
        smoke_p = Path(f.name)
    try:
        rc1, _, _, _ = run_cmd([str(STONE_BIN), "check", "--no-cache", str(smoke_p)])
        rc2, _, _, _ = run_cmd([str(STONE_BIN), "test", str(smoke_p)])
        rc3, _, _, _ = run_cmd([str(STONE_BIN), "run", str(smoke_p)])
        if rc1 == 0 and rc2 == 0 and rc3 == 0:
            pts += 1.0
            details.append("e2e CLI smoke (check/test/run): PASS")
        else:
            msg = f"e2e CLI smoke FAIL: check={rc1} test={rc2} run={rc3}"
            details.append(msg)
            hard_failures.append(msg)
    finally:
        smoke_p.unlink(missing_ok=True)

    # 1b. Zero-Rust / Zero-C repository invariant — 2.0 pts
    forbidden_exts = {".rs", ".c", ".h"}
    forbidden_names = {"Cargo.toml", "Cargo.lock"}
    violations: List[str] = []
    for dname in ("compiler-stone", "runtime", "bootstrap"):
        d = ROOT / dname
        if not d.is_dir():
            violations.append(f"missing directory {dname}/")
            continue
        for p in d.rglob("*"):
            if p.is_file() and (p.suffix in forbidden_exts or p.name in forbidden_names):
                violations.append(str(p.relative_to(ROOT)))
    if not violations:
        pts += 2.0
        details.append("zero-Rust/zero-C invariant (compiler-stone, runtime, bootstrap): PASS (0 files)")
    else:
        msg = f"zero-Rust/zero-C VIOLATION: {violations[:5]}"
        details.append(msg)
        hard_failures.append(msg)

    # 1c. ALL compiler-stone/*.stone unit test suites (dynamically discovered, >= 16) — 4.0 pts
    compiler_modules = sorted(
        p for p in (ROOT / "compiler-stone").glob("*.stone")
        if p.is_file() and p.name != "package.stone"
    )
    if len(compiler_modules) < 16:
        msg = f"compiler module count too low: found {len(compiler_modules)}, expected >= 16"
        details.append(msg)
        hard_failures.append(msg)
    else:
        t0 = time.perf_counter()
        c_pass, c_fail = run_test_batch(compiler_modules, timeout=240)
        c_ms = (time.perf_counter() - t0) * 1000.0
        if c_pass == len(compiler_modules):
            pts += 4.0
            details.append(f"compiler unit suites: PASS ({c_pass}/{len(compiler_modules)}, {c_ms:.0f}ms)")
        else:
            pts += round(4.0 * c_pass / len(compiler_modules), 2)
            msg = f"compiler unit suites FAIL ({c_pass}/{len(compiler_modules)}): {c_fail}"
            details.append(msg)
            hard_failures.append(msg)

    # 1d. ALL tests/stone/*.stone regression suites (dynamically discovered, >= 11) — 5.0 pts
    core_suites = sorted(p for p in (ROOT / "tests" / "stone").glob("*.stone") if p.is_file())
    if len(core_suites) < 11:
        msg = f"core regression suite count too low: found {len(core_suites)}, expected >= 11"
        details.append(msg)
        hard_failures.append(msg)
    else:
        t0 = time.perf_counter()
        t_pass, t_fail = run_test_batch(core_suites, timeout=180)
        t_ms = (time.perf_counter() - t0) * 1000.0
        if t_pass == len(core_suites):
            pts += 5.0
            details.append(f"core tests/stone suites: PASS ({t_pass}/{len(core_suites)}, {t_ms:.0f}ms)")
        else:
            pts += round(5.0 * t_pass / len(core_suites), 2)
            msg = f"core tests/stone suites FAIL ({t_pass}/{len(core_suites)}): {t_fail}"
            details.append(msg)
            hard_failures.append(msg)

    # 1e. Real ASan verification gate (stone test --asan + stone build --asan + llvm-nm __asan_init) — 4.0 pts
    asan_suites = [
        ROOT / "tests" / "stone" / "core_language.stone",
        ROOT / "tests" / "stone" / "memory_and_perf.stone",
        ROOT / "tests" / "stone" / "audit_regressions.stone",
    ]
    asan_pass, asan_fail = run_test_batch(asan_suites, extra_args=["--asan"], timeout=240)
    asan_nm_ok = False
    asan_nm_err = ""
    nm_tool = shutil.which("llvm-nm") or shutil.which("nm")
    with tempfile.TemporaryDirectory(prefix="stone_hc_asan_") as td:
        td_path = Path(td)
        asrc = td_path / "asan_probe.stone"
        abin = td_path / "asan_probe"
        asrc.write_text(
            'pub fn main() -> u8 {\n'
            '    let mut v: Vec<i64> = Vec.new()\n'
            '    v.push(10)\n'
            '    v.push(32)\n'
            '    assert v[0] + v[1] == 42\n'
            '    0\n'
            '}\n',
            encoding="utf-8",
        )
        rc_ab, out_ab, err_ab, _ = run_cmd([str(STONE_BIN), "build", "--asan", str(asrc), "-o", str(abin)], timeout=180)
        if rc_ab != 0 or not abin.exists():
            asan_nm_err = f"build --asan failed (rc={rc_ab}): {(err_ab or out_ab)[:120]}"
        elif not nm_tool:
            asan_nm_err = "neither llvm-nm nor nm found on PATH"
        else:
            rc_nm, out_nm, err_nm, _ = run_cmd([nm_tool, str(abin)], timeout=30)
            rc_ar, _, err_ar, _ = run_cmd([str(abin)], timeout=30)
            if rc_nm == 0 and "__asan_init" in out_nm and rc_ar == 0:
                asan_nm_ok = True
            else:
                asan_nm_err = f"__asan_init linked={'__asan_init' in out_nm}, nm_rc={rc_nm}, run_rc={rc_ar} ({err_nm or err_ar})"
    if asan_pass == len(asan_suites) and asan_nm_ok:
        pts += 4.0
        details.append(f"ASan gate: PASS ({asan_pass}/{len(asan_suites)} suites --asan + __asan_init verified via {Path(nm_tool).name})")
    else:
        msg = f"ASan gate FAIL: suites={asan_pass}/{len(asan_suites)} {asan_fail}; probe={asan_nm_err}"
        details.append(msg)
        hard_failures.append(msg)

    # 1f. Multi-arch bare-metal gate (8/8 AArch64 + x86-64 + RISC-V 64, 0 relocations) — 3.0 pts
    bm_script = ROOT / "tests" / "stone" / "baremetal_verify.sh"
    rc_bm, out_bm, err_bm, bm_ms = run_cmd(["bash", str(bm_script)], timeout=240)
    if rc_bm == 0 and "0 RELOCATIONS" in out_bm:
        pts += 3.0
        details.append(f"bare-metal multi-arch gate (8/8, 0 relocations): PASS ({bm_ms:.0f}ms)")
    else:
        msg = f"bare-metal gate FAIL (rc={rc_bm}): {(err_bm or out_bm)[-160:]}"
        details.append(msg)
        hard_failures.append(msg)

    # 1g. tools/stone-mcp.py security smoke gate — 1.0 pt
    mcp_script = ROOT / "tools" / "stone-mcp.py"
    mcp_payload = b"".join([
        b"{malformed json line\n",
        (json.dumps({
            "jsonrpc": "2.0", "id": 1, "method": "initialize",
            "params": {"protocolVersion": "2024-11-05"},
        }) + "\n").encode("utf-8"),
        (json.dumps({
            "jsonrpc": "2.0", "id": 2, "method": "tools/call",
            "params": {"name": "stone_check", "arguments": {"path": "/etc/passwd"}},
        }) + "\n").encode("utf-8"),
        (json.dumps({
            "jsonrpc": "2.0", "id": 3, "method": "tools/call",
            "params": {"name": "stone_check", "arguments": {"path": "../../../../etc/passwd"}},
        }) + "\n").encode("utf-8"),
    ])
    rc_mcp, out_mcp, err_mcp, _ = run_cmd([sys.executable, str(mcp_script)], timeout=30, input_bytes=mcp_payload)
    mcp_ok = False
    mcp_reason = ""
    if rc_mcp == 0:
        try:
            resps = [json.loads(ln) for ln in out_mcp.splitlines() if ln.strip()]
            if len(resps) == 4:
                parse_err_ok = resps[0].get("error", {}).get("code") == -32700
                init_ok = resps[1].get("result", {}).get("serverInfo", {}).get("name") == "stone-mcp"
                abs_trav = resps[2].get("result", {})
                rel_trav = resps[3].get("result", {})
                abs_ok = abs_trav.get("isError") is True and "Access denied" in json.dumps(abs_trav)
                rel_ok = rel_trav.get("isError") is True and "Access denied" in json.dumps(rel_trav)
                if parse_err_ok and init_ok and abs_ok and rel_ok:
                    mcp_ok = True
                else:
                    mcp_reason = f"parse={parse_err_ok} init={init_ok} abs_trav={abs_ok} rel_trav={rel_ok}"
            else:
                mcp_reason = f"expected 4 JSON-RPC replies, got {len(resps)}"
        except Exception as exc:
            mcp_reason = f"invalid JSON from stone-mcp.py: {exc}"
    else:
        mcp_reason = f"rc={rc_mcp} err={err_mcp[:120]}"
    if mcp_ok:
        pts += 1.0
        details.append("stone-mcp.py security smoke (-32700 + path traversal blocked): PASS")
    else:
        msg = f"stone-mcp.py security smoke FAIL: {mcp_reason}"
        details.append(msg)
        hard_failures.append(msg)

    # 1h. 6/6 LLVM 23 seed freshness check (0 B diff against live `stone emit-llvm`) — 5.0 pts
    seed_specs = [
        ("bootstrap/stonec_seed.ll.gz", ["emit-llvm", str(ROOT / "compiler-stone" / "main.stone")]),
        ("bootstrap/stone_rt_seed.ll.gz", ["emit-llvm", "--no-runtime", "--target", "x86_64-unknown-linux-gnu", str(ROOT / "runtime" / "rt.stone")]),
        ("bootstrap/stone_rt_seed_linux_arm64.ll.gz", ["emit-llvm", "--no-runtime", "--target", "aarch64-unknown-linux-gnu", str(ROOT / "runtime" / "rt.stone")]),
        ("bootstrap/stone_rt_seed_macos_arm64.ll.gz", ["emit-llvm", "--no-runtime", "--target", "aarch64-apple-darwin", str(ROOT / "runtime" / "rt.stone")]),
        ("bootstrap/stone_rt_seed_macos_x64.ll.gz", ["emit-llvm", "--no-runtime", "--target", "x86_64-apple-darwin", str(ROOT / "runtime" / "rt.stone")]),
        ("bootstrap/stone_rt_seed_windows.ll.gz", ["emit-llvm", "--no-runtime", "--target", "x86_64-pc-windows-msvc", str(ROOT / "runtime" / "rt.stone")]),
    ]
    t0_s = time.perf_counter()
    seed_passed = 0
    seed_failed: List[str] = []
    with tempfile.TemporaryDirectory(prefix="stone_hc_seeds_") as td:
        td_path = Path(td)

        def _check_seed(spec: Tuple[str, List[str]]) -> Tuple[str, bool, str]:
            seed_rel, emit_args = spec
            seed_path = ROOT / seed_rel
            if not seed_path.is_file():
                return seed_rel, False, "missing seed file"
            out_ll = td_path / (Path(seed_rel).name + ".live.ll")
            rc_e, out_e, err_e, _ = run_cmd([str(STONE_BIN), *emit_args, str(out_ll)], timeout=300)
            if rc_e != 0 or not out_ll.is_file():
                return seed_rel, False, f"emit-llvm rc={rc_e}: {(err_e or out_e)[:100]}"
            seed_bytes = gzip.decompress(seed_path.read_bytes())
            live_bytes = out_ll.read_bytes()
            if seed_bytes == live_bytes:
                return seed_rel, True, f"{len(live_bytes)} B exact"
            return seed_rel, False, f"DRIFT: seed={len(seed_bytes)} B vs live={len(live_bytes)} B"

        with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, MAX_WORKERS)) as ex:
            for seed_rel, ok, info in ex.map(_check_seed, seed_specs):
                if ok:
                    seed_passed += 1
                else:
                    seed_failed.append(f"{seed_rel} ({info})")
    seed_ms = (time.perf_counter() - t0_s) * 1000.0
    if seed_passed == len(seed_specs):
        pts += 5.0
        details.append(f"LLVM 23 seed freshness: PASS ({seed_passed}/{len(seed_specs)} exact 0 B diff, {seed_ms:.0f}ms)")
    else:
        pts += round(5.0 * seed_passed / len(seed_specs), 2)
        msg = f"LLVM 23 seed freshness FAIL ({seed_passed}/{len(seed_specs)}): {seed_failed}"
        details.append(msg)
        hard_failures.append(msg)

    return round(pts, 2), details


def score_soundness(hard_failures: List[str]) -> Tuple[float, List[str]]:
    """20 pts: 12 must-reject unsound programs + 6 must-accept ergonomic programs."""
    must_reject = [
        ("use_after_move", '''
struct Boxed { name: str }
fn consume(move b: Boxed) -> () {}
pub fn main() -> u8 {
    let b = Boxed { name: "a" }
    consume(move b)
    let _x = b.name
    0
}
'''),
        ("double_move", '''
struct Boxed { name: str }
fn consume(move b: Boxed) -> () {}
pub fn main() -> u8 {
    let b = Boxed { name: "a" }
    consume(move b)
    consume(move b)
    0
}
'''),
        ("moved_read_param", '''
struct Boxed { name: str }
fn consume(move b: Boxed) -> () {}
fn bad(b: Boxed) -> () {
    consume(move b)
}
pub fn main() -> u8 { 0 }
'''),
        ("mutate_immutable_borrow", '''
struct Counter { n: i64 }
fn bad(c: Counter) -> () {
    c.n = 10
}
pub fn main() -> u8 { 0 }
'''),
        ("aliased_mut_args", '''
struct Counter { n: i64 }
fn swap_c(mut a: Counter, mut b: Counter) -> () {
    let t = a.n
    a.n = b.n
    b.n = t
}
pub fn main() -> u8 {
    let mut c = Counter { n: 1 }
    swap_c(mut c, mut c)
    0
}
'''),
        ("live_view_conflict", '''
struct Pair { a: i64, b: i64 }
pub fn main() -> u8 {
    let mut p = Pair { a: 1, b: 2 }
    let v = view p
    p.a = 99
    let _u = v
    0
}
'''),
        ("view_escapes_local", '''
struct Pair { a: i64, b: i64 }
fn bad() -> view Pair {
    let p = Pair { a: 1, b: 2 }
    view p
}
pub fn main() -> u8 { 0 }
'''),
        ("linear_not_consumed", '''
linear struct Handle { fd: i64 }
pub fn main() -> u8 {
    let h = Handle { fd: 3 }
    0
}
'''),
        ("linear_double_consume", '''
linear struct Handle { fd: i64 }
fn close_h(move h: Handle) -> () {}
pub fn main() -> u8 {
    let h = Handle { fd: 3 }
    close_h(move h)
    close_h(move h)
    0
}
'''),
        ("linear_leak_early_return", '''
linear struct Handle { fd: i64 }
fn close_h(move h: Handle) -> () {}
fn bad(flag: bool) -> i64 {
    let h = Handle { fd: 3 }
    if flag { return 1 }
    close_h(move h)
    0
}
pub fn main() -> u8 { 0 }
'''),
        ("partial_move_read", '''
struct Payload { s: str }
struct Holder { a: Payload, b: i64 }
fn drop_p(move p: Payload) -> () {}
fn use_h(h: Holder) -> () {}
pub fn main() -> u8 {
    let mut h = Holder { a: Payload { s: "x" }, b: 1 }
    drop_p(move h.a)
    use_h(h)
    0
}
'''),
        ("loop_moves_outer_var", '''
struct Payload { s: str }
fn drop_p(move p: Payload) -> () {}
pub fn main() -> u8 {
    let p = Payload { s: "x" }
    for i in 0..3 {
        drop_p(move p)
    }
    0
}
'''),
    ]

    must_accept = [
        ("nll_view_ends_before_mut", '''
struct Pair { a: i64, b: i64 }
pub fn main() -> u8 {
    let mut p = Pair { a: 1, b: 2 }
    let v = view p
    let _u = v
    p.a = 99
    0
}
'''),
        ("sibling_field_mut_under_view", '''
struct Pair { a: i64, b: i64 }
pub fn main() -> u8 {
    let mut p = Pair { a: 1, b: 2 }
    let va = view p.a
    p.b = 99
    let _u = va
    0
}
'''),
        ("disjoint_mut_sibling_args", '''
struct Pair { a: i64, b: i64 }
fn bump(mut x: i64, mut y: i64) -> () { x = x + 1; y = y + 1 }
pub fn main() -> u8 {
    let mut p = Pair { a: 1, b: 2 }
    bump(mut p.a, mut p.b)
    0
}
'''),
        ("linear_defer_cleanup", '''
linear struct Handle { fd: i64 }
fn close_h(move h: Handle) -> () {}
fn ok(flag: bool) -> i64 {
    let h = Handle { fd: 3 }
    defer close_h(move h)
    if flag { return 1 }
    0
}
pub fn main() -> u8 { 0 }
'''),
        ("partial_move_refill", '''
struct Payload { s: str }
struct Holder { a: Payload, b: i64 }
fn drop_p(move p: Payload) -> () {}
fn use_h(h: Holder) -> () {}
pub fn main() -> u8 {
    let mut h = Holder { a: Payload { s: "x" }, b: 1 }
    drop_p(move h.a)
    let _b = h.b
    h.a = Payload { s: "y" }
    use_h(h)
    0
}
'''),
        ("copy_struct_reuse", '''
@derive(Copy)
struct Pt { x: i64, y: i64 }
fn take_pt(move p: Pt) -> i64 { p.x + p.y }
pub fn main() -> u8 {
    let p = Pt { x: 1, y: 2 }
    let a = take_pt(move p)
    let b = take_pt(move p)
    let _c = a + b
    0
}
'''),
    ]

    rej_pass = 0
    acc_pass = 0
    failures: List[str] = []
    for name, src in must_reject:
        rc, _, _, _ = check_stone_snippet(src)
        if rc != 0 and rc != 124:
            rej_pass += 1
        elif rc == 124:
            msg = f"TIMEOUT ON NEGATIVE CASE: {name}"
            failures.append(msg)
            hard_failures.append(msg)
        else:
            msg = f"SOUNDNESS HOLE: accepted {name}"
            failures.append(msg)
            hard_failures.append(msg)
    for name, src in must_accept:
        rc, out, err, _ = check_stone_snippet(src)
        if rc == 0:
            acc_pass += 1
        else:
            msg = f"FALSE REJECT: rejected {name}: {out[:120]} {err[:120]}"
            failures.append(msg)
            hard_failures.append(msg)

    pts = (rej_pass / len(must_reject)) * 14.0 + (acc_pass / len(must_accept)) * 6.0
    details = [f"must-reject: {rej_pass}/{len(must_reject)}, must-accept: {acc_pass}/{len(must_accept)}"] + failures
    return round(pts, 2), details


def score_effects_and_proofs(hard_failures: List[str]) -> Tuple[float, List[str]]:
    """20 pts: effect/sanctuary rejects + Demonstratio positive & negative soundness + BFS verify positive & negative."""
    pts = 0.0
    details: List[str] = []

    # 3a. Effect / sanctuary / capability soundness (4 must-rejects) — 4.0 pts
    effect_rejects = [
        ("undeclared_need", '''
pub fn bad() -> str fails { IoError } {
    Fs.read_text("a.txt")?
}
pub fn main() -> u8 { 0 }
'''),
        ("sanctuary_violation", '''
@sanctuary
pub fn bad() -> i64 needs { Clock } {
    Clock.now_ms()
}
pub fn main() -> u8 { 0 }
'''),
        ("unhandled_failure", '''
struct Boom { code: i64 }
fn risky() -> i64 fails { Boom } { fail Boom { code: 1 } }
pub fn bad() -> i64 { risky() }
pub fn main() -> u8 { 0 }
'''),
        ("provider_cycle", '''
office A { fn a() -> i64 }
office B { fn b() -> i64 }
steward SA for A needs { B } { fn a() -> i64 { B.b() } }
steward SB for B needs { A } { fn b() -> i64 { A.a() } }
pub fn main() -> u8 {
    entrust { SA, SB } {
        let _x = A.a()
    }
    0
}
'''),
    ]
    eff_ok = 0
    for name, src in effect_rejects:
        rc, _, _, _ = check_stone_snippet(src)
        if rc != 0 and rc != 124:
            eff_ok += 1
        else:
            msg = f"EFFECT HOLE/TIMEOUT: {name} (rc={rc})"
            details.append(msg)
            hard_failures.append(msg)
    pts += (eff_ok / len(effect_rejects)) * 4.0
    details.append(f"effect-rejects: {eff_ok}/{len(effect_rejects)}")

    # 3b. Demonstratio positive + negative soundness gate — 8.0 pts
    demo_checks_passed = 0
    demo_checks_total = 7

    # (1) Positive: requires { b > 0 } proves BOTH != 0 and != -1 (unchecked sdiv)
    pos_src = '''
@sanctuary
pub fn proven_div(a: i64, b: i64) -> i64
    requires { b > 0 }
{
    a / b
}
pub fn main() -> u8 { 0 }
'''
    rc_p, out_p, _, _ = check_stone_snippet(pos_src, ["--prove"])
    rc_pir, ir_p, _ = emit_llvm_snippet(pos_src)
    pos_ok = False
    if rc_p == 0 and rc_pir == 0:
        try:
            pr = json.loads(out_p).get("proof", {})
            pos_ok = (
                pr.get("proven", 0) >= 2
                and pr.get("elidable_checks", 0) >= 2
                and "Demonstratio: PROVEN divisor != 0 && != -1" in ir_p
            )
        except Exception:
            pos_ok = False
    if pos_ok:
        demo_checks_passed += 1
    else:
        msg = f"Demonstratio positive proof FAIL (rc={rc_p}/{rc_pir}, out={out_p[:120]})"
        details.append(msg)
        hard_failures.append(msg)

    # (2) Negative P0-01: unsafe_min_div (`if b != 0 { a / b }`) MUST retain i64::MIN / -1 overflow guard & not trap!
    unsafe_min_src = '''
@sanctuary
pub fn unsafe_min_div(a: i64, b: i64) -> i64 {
    if b != 0 { a / b } else { 0 }
}
pub fn main() -> u8 {
    let min_i64: i64 = -9223372036854775807 - 1
    let r = unsafe_min_div(min_i64, -1)
    assert r == min_i64
    0
}
'''
    rc_u, ir_u, err_u = emit_llvm_snippet(unsafe_min_src)
    umin_ir_ok = (
        rc_u == 0
        and "PROVEN divisor != 0 && != -1" not in ir_u
        and "-9223372036854775808" in ir_u
        and "icmp eq i64" in ir_u
    )
    umin_run_ok = False
    with tempfile.NamedTemporaryFile("w", suffix=".stone", delete=False, prefix="stone_hc_umin_") as f:
        f.write(unsafe_min_src)
        up = Path(f.name)
    try:
        rc_ur, _, _, _ = run_cmd([str(STONE_BIN), "run", str(up)], timeout=60)
        umin_run_ok = rc_ur == 0
    finally:
        up.unlink(missing_ok=True)
    if umin_ir_ok and umin_run_ok:
        demo_checks_passed += 1
    else:
        msg = f"Demonstratio unsafe_min_div FAIL (ir_ok={umin_ir_ok}, run_ok={umin_run_ok}, err={err_u[:100]})"
        details.append(msg)
        hard_failures.append(msg)

    # (3)-(6) Negative P0-02..P0-05: unsigned wrap, pattern shadow, try mutation, loop mutation must NOT be elided!
    neg_prover_cases = [
        ("unsigned_wrap_div", '''
@sanctuary
pub fn bad_u64(a: u64, b: u64) -> u64 {
    let x = b + 1u64
    a / x
}
pub fn main() -> u8 { 0 }
''', "udiv.zero"),
        ("pattern_shadow_div", '''
@sanctuary
pub fn bad_shadow(a: i64, x: i64) -> i64 {
    if x > 0 {
        let opt: Option<i64> = Option.Some(0)
        return match opt {
            Option.Some(x) => a / x,
            Option.None => 0,
        }
    }
    0
}
pub fn main() -> u8 { 0 }
''', "div.zero"),
        ("try_mutation_div", '''
struct E { c: i64 }
fn boom() -> i64 fails { E } { fail E { c: 1 } }
pub fn bad_try(a: i64) -> i64 {
    let mut d = 5
    if d > 0 {
        let _ = try { d = 0; boom() } catch { E => 0 }
        return a / d
    }
    0
}
pub fn main() -> u8 { 0 }
''', "div.zero"),
        ("loop_mutation_div", '''
@sanctuary
pub fn bad_loop(a: i64) -> i64 {
    let mut d = 5
    if d > 0 {
        let mut i = 0
        while i < 2 { d = 0; i += 1 }
        return a / d
    }
    0
}
pub fn main() -> u8 { 0 }
''', "div.zero"),
    ]
    for cname, csrc, ir_guard_tok in neg_prover_cases:
        rc_c, out_c, _, _ = check_stone_snippet(csrc, ["--prove"])
        rc_ir, ir_c, _ = emit_llvm_snippet(csrc)
        ok_c = False
        if rc_c == 0 and rc_ir == 0:
            try:
                pr = json.loads(out_c).get("proof", {})
                ok_c = (
                    pr.get("proven", -1) == 0
                    and pr.get("elidable_checks", -1) == 0
                    and pr.get("guarded", 0) >= 1
                    and ir_guard_tok in ir_c
                    and "Demonstratio: PROVEN" not in ir_c
                )
            except Exception:
                ok_c = False
        if ok_c:
            demo_checks_passed += 1
        else:
            msg = f"Demonstratio negative soundness FAIL ({cname}): out={out_c[:120]}"
            details.append(msg)
            hard_failures.append(msg)

    # (7) Provable division by zero must be statically rejected!
    div_zero = '''
pub fn bad(x: i64) -> i64 {
    let d = 0
    x / d
}
pub fn main() -> u8 { 0 }
'''
    rc_dz, _, _, _ = check_stone_snippet(div_zero)
    if rc_dz != 0 and rc_dz != 124:
        demo_checks_passed += 1
    else:
        msg = f"provable_div_zero rejected FAIL (rc={rc_dz})"
        details.append(msg)
        hard_failures.append(msg)

    pts += round(8.0 * demo_checks_passed / demo_checks_total, 2)
    details.append(f"Demonstratio positive+negative soundness: {demo_checks_passed}/{demo_checks_total}")

    # 3c. Formal BFS `verify` BOTH positive AND negative (VIOLATED + INCONCLUSIVE) — 8.0 pts
    v_passed = 0
    v_total = 4

    # (1) Positive: tests/stone/verify_models.stone (3/3 verified)
    rc_vp, out_vp, _, _ = run_cmd([str(STONE_BIN), "--json", "verify", str(ROOT / "tests" / "stone" / "verify_models.stone")], timeout=60)
    vp_ok = False
    if rc_vp == 0:
        try:
            jd = json.loads(out_vp)
            vp_ok = jd.get("passed") is True and jd.get("verified") == 3 and jd.get("violated") == 0 and jd.get("inconclusive") == 0
        except Exception:
            vp_ok = False
    if vp_ok:
        v_passed += 1
    else:
        msg = f"verify positive (verify_models.stone) FAIL: rc={rc_vp} out={out_vp[:140]}"
        details.append(msg)
        hard_failures.append(msg)

    # (2)-(4) Negative: violated model + mutating invariant + unsupported expression
    verify_neg_cases = [
        ("violated_model", '''
verify "bad_counter" {
    state n: i64 = 0
    action inc when n < 5 { n += 1 }
    invariant { n <= 2 }
    max_states = 64
}
pub fn main() -> u8 { 0 }
''', "VIOLATED", "violated"),
        ("mutating_invariant", '''
verify "mut_inv" {
    state n: i64 = 0
    action inc when n < 5 { n += 1 }
    invariant (if true { n = 1; true } else { true })
    max_states = 64
}
pub fn main() -> u8 { 0 }
''', "INCONCLUSIVE", "inconclusive"),
        ("unsupported_expr", '''
fn helper(x: i64) -> i64 { x + 1 }
verify "unsupported_call" {
    state n: i64 = 0
    action inc when n < 5 { n = helper(n) }
    invariant { n >= 0 }
    max_states = 64
}
pub fn main() -> u8 { 0 }
''', "INCONCLUSIVE", "inconclusive"),
    ]
    for vname, vsrc, expected_tag, expected_json_field in verify_neg_cases:
        with tempfile.NamedTemporaryFile("w", suffix=".stone", delete=False, prefix=f"stone_hc_v_{vname}_") as f:
            f.write(vsrc)
            vp = Path(f.name)
        try:
            rc_t, out_t, _, _ = run_cmd([str(STONE_BIN), "verify", str(vp)], timeout=60)
            rc_j, out_j, _, _ = run_cmd([str(STONE_BIN), "--json", "verify", str(vp)], timeout=60)
            ok_v = False
            if rc_t != 0 and rc_j != 0 and f"[{expected_tag}]" in out_t and "[VERIFIED]" not in out_t:
                try:
                    jd = json.loads(out_j)
                    ok_v = jd.get("passed") is False and jd.get("verified") == 0 and jd.get(expected_json_field, 0) >= 1
                except Exception:
                    ok_v = False
            if ok_v:
                v_passed += 1
            else:
                msg = f"verify negative ({vname}) FAIL: rc={rc_t}/{rc_j} text={out_t[:120]} json={out_j[:120]}"
                details.append(msg)
                hard_failures.append(msg)
        finally:
            vp.unlink(missing_ok=True)

    pts += round(8.0 * v_passed / v_total, 2)
    details.append(f"BFS verify (3/3 positive + VIOLATED + 2x INCONCLUSIVE): {v_passed}/{v_total}")

    return round(pts, 2), details


def score_perf_and_wasm(hard_failures: List[str]) -> Tuple[float, List[str]]:
    """15 pts: Native -O3 speed, WASM32 build + size, incremental cache latency."""
    pts = 0.0
    details: List[str] = []

    bench_src = '''
@sanctuary
pub fn fib(n: i64) -> i64 {
    if n <= 1 { n } else { fib(n - 1) + fib(n - 2) }
}

@sanctuary
pub fn sum_divs(limit: i64) -> i64 requires { limit > 0 } {
    let mut acc = 0
    let mut i = 1
    while i <= limit {
        acc = acc + (limit / i)
        i = i + 1
    }
    acc
}

pub fn main() -> u8 {
    let f = fib(34)
    let s = sum_divs(200000)
    entrust { LiveStdio } {
        Stdio.println("fib=${f} sum=${s}")
    }
    0
}
'''
    with tempfile.TemporaryDirectory(prefix="stone_hc_perf_") as td:
        td_path = Path(td)
        src_p = td_path / "bench.stone"
        bin_p = td_path / "bench_bin"
        wasm_p = td_path / "bench.wasm"
        src_p.write_text(bench_src, encoding="utf-8")

        # Native release build + execution — 7.0 pts
        rc_b, _, err_b, b_ms = run_cmd([str(STONE_BIN), "--json", "build", "--release", str(src_p), "-o", str(bin_p)])
        if rc_b == 0 and bin_p.exists():
            pts += 3.0
            rc_r, out_r, _, run_ms = run_cmd([str(bin_p)])
            if rc_r == 0 and "fib=5702887" in out_r:
                if run_ms < 80.0:
                    pts += 4.0
                elif run_ms < 200.0:
                    pts += 3.0
                else:
                    pts += 1.5
                details.append(f"native -O3 fib(34)+200k_div: {run_ms:.1f}ms (build {b_ms:.0f}ms, out={out_r.strip()})")
            else:
                msg = f"native run FAIL: rc={rc_r} out={out_r}"
                details.append(msg)
                hard_failures.append(msg)
        else:
            msg = f"native build FAIL: {err_b[:160]}"
            details.append(msg)
            hard_failures.append(msg)

        # WASM32 build — 4.0 pts
        wasm_src = '''
@export
pub fn fib(n: i64) -> i64 {
    if n <= 1 { n } else { fib(n - 1) + fib(n - 2) }
}
@export
pub fn safe_div(a: i64, b: i64) -> i64 requires { b != 0 } {
    a / b
}
'''
        wsrc_p = td_path / "wasm_mod.stone"
        wsrc_p.write_text(wasm_src, encoding="utf-8")
        rc_w, _, err_w, _ = run_cmd([str(STONE_BIN), "--json", "build", "--emit", "wasm", str(wsrc_p), "-o", str(wasm_p)])
        if rc_w == 0 and wasm_p.exists():
            wbytes = wasm_p.read_bytes()
            if wbytes[:4] == b"\x00asm":
                pts += 4.0 if len(wbytes) < 2048 else 2.5
                details.append(f"wasm32 valid binary: {len(wbytes)} bytes")
            else:
                msg = "wasm32 invalid magic bytes"
                details.append(msg)
                hard_failures.append(msg)
        else:
            msg = f"wasm32 build FAIL: {err_w[:160]}"
            details.append(msg)
            hard_failures.append(msg)

        # Incremental cache check latency (verify actual cached=true hit!) — 4.0 pts
        run_cmd([str(STONE_BIN), "check", str(src_p)])
        rc_c, out_c, _, cached_ms = run_cmd([str(STONE_BIN), "--json", "check", str(src_p)])
        cache_hit = False
        try:
            cache_hit = bool(json.loads(out_c).get("cached", False))
        except Exception:
            cache_hit = False
        if rc_c == 0 and cache_hit:
            if cached_ms < 30.0:
                pts += 4.0
            elif cached_ms < 80.0:
                pts += 3.0
            else:
                pts += 1.5
            details.append(f"incremental cached check (cached=true): {cached_ms:.1f}ms")
        else:
            msg = f"incremental cached check MISS/FAIL (rc={rc_c}, cached={cache_hit})"
            details.append(msg)
            hard_failures.append(msg)

    return round(pts, 2), details


def score_canon_pkg_and_suites(hard_failures: List[str]) -> Tuple[float, List[str]]:
    """20 pts: ALL 5/5 canon/, ALL 63/63 pkg/ (incl. openssl & awslc + engine3d submodules), 8 native suites + 5 bench tests."""
    pts = 0.0
    details: List[str] = []

    # 5a. ALL canon/*.stone (>= 5) — 4.0 pts
    canon_files = sorted(p for p in (ROOT / "canon").glob("*.stone") if p.is_file())
    if len(canon_files) < 5:
        msg = f"canon count too low: found {len(canon_files)}, expected >= 5"
        details.append(msg)
        hard_failures.append(msg)
    else:
        t0 = time.perf_counter()
        cn_pass, cn_fail = run_test_batch(canon_files, timeout=180)
        cn_ms = (time.perf_counter() - t0) * 1000.0
        if cn_pass == len(canon_files):
            pts += 4.0
            details.append(f"canon/ sweep: PASS ({cn_pass}/{len(canon_files)}, {cn_ms:.0f}ms)")
        else:
            pts += round(4.0 * cn_pass / len(canon_files), 2)
            msg = f"canon/ sweep FAIL ({cn_pass}/{len(canon_files)}): {cn_fail}"
            details.append(msg)
            hard_failures.append(msg)

    # 5b. ALL pkg/<name>/<name>.stone (>= 63, incl. openssl & awslc) + pkg/engine3d submodules — 12.0 pts
    pkg_dir = ROOT / "pkg"
    pkg_entries = sorted(
        d / f"{d.name}.stone"
        for d in sorted(pkg_dir.iterdir())
        if d.is_dir() and (d / f"{d.name}.stone").is_file()
    )
    required_pkgs = {pkg_dir / "openssl" / "openssl.stone", pkg_dir / "awslc" / "awslc.stone"}
    missing_req = [str(p.relative_to(ROOT)) for p in sorted(required_pkgs) if p not in pkg_entries]
    extra_submods = sorted(
        p for p in (pkg_dir / "engine3d").glob("*.stone")
        if p.is_file() and p not in pkg_entries
    ) if (pkg_dir / "engine3d").is_dir() else []
    all_pkg_targets = pkg_entries + extra_submods

    if len(pkg_entries) < 63 or missing_req:
        msg = f"pkg/ discovery FAIL: found {len(pkg_entries)} packages (expected >= 63), missing required={missing_req}"
        details.append(msg)
        hard_failures.append(msg)
    else:
        t0 = time.perf_counter()
        pk_pass, pk_fail = run_test_batch(all_pkg_targets, timeout=180)
        pk_ms = (time.perf_counter() - t0) * 1000.0
        if pk_pass == len(all_pkg_targets):
            pts += 12.0
            details.append(
                f"pkg/ full sweep: PASS ({len(pkg_entries)}/{len(pkg_entries)} packages incl. openssl+awslc, "
                f"+{len(extra_submods)} engine3d submodules, {pk_ms:.0f}ms)"
            )
        else:
            pts += round(12.0 * pk_pass / len(all_pkg_targets), 2)
            msg = f"pkg/ sweep FAIL ({pk_pass}/{len(all_pkg_targets)}): {pk_fail[:8]}"
            details.append(msg)
            hard_failures.append(msg)

    # 5c. Native product suites (test + --release build) + 5/5 bench Stone tests — 4.0 pts
    suite_targets = [
        ROOT / "suites" / "cathedral-cli" / "scribe.stone",
        ROOT / "suites" / "cathedral-cli" / "cantor.stone",
        ROOT / "suites" / "cathedral-cli" / "mason.stone",
        ROOT / "suites" / "scriptorium" / "breviary.stone",
        ROOT / "suites" / "scriptorium" / "codex.stone",
        ROOT / "suites" / "scriptorium" / "vellum.stone",
        ROOT / "suites" / "basilica-net" / "basilica.stone",
        ROOT / "engine" / "petra" / "games" / "lapis" / "main.stone",
        ROOT / "engine" / "petra" / "games" / "pilgrims_quest" / "main.stone",
    ]
    bench_tests = [
        ROOT / "bench" / "1brc" / "stone_1brc.stone",
        ROOT / "bench" / "head_to_head" / "stone_search.stone",
        ROOT / "bench" / "head_to_head" / "stone_json.stone",
        ROOT / "bench" / "head_to_head" / "stone_compute.stone",
        ROOT / "bench" / "head_to_head" / "stone_kv.stone",
    ]
    total_sb = len(suite_targets) + len(bench_tests)
    sb_pass = 0
    sb_fail: List[str] = []
    t0 = time.perf_counter()
    with tempfile.TemporaryDirectory(prefix="stone_hc_suites_") as td:
        td_path = Path(td)

        def _check_suite(p: Path) -> Tuple[str, bool, str]:
            rel = str(p.relative_to(ROOT))
            if not p.is_file():
                return rel, False, "MISSING"
            rc_t, out_t, err_t, _ = run_cmd([str(STONE_BIN), "test", str(p)], timeout=180)
            out_bin = td_path / (rel.replace("/", "_") + ".bin")
            rc_b, out_b, err_b, _ = run_cmd([str(STONE_BIN), "build", "--release", str(p), "-o", str(out_bin)], timeout=180)
            if rc_t == 0 and rc_b == 0 and out_bin.is_file():
                return rel, True, "ok"
            return rel, False, f"test={rc_t} build={rc_b} {(err_b or err_t or out_b or out_t)[:100]}"

        with concurrent.futures.ThreadPoolExecutor(max_workers=min(4, MAX_WORKERS)) as ex:
            for rel, ok, info in ex.map(_check_suite, suite_targets):
                if ok:
                    sb_pass += 1
                else:
                    sb_fail.append(f"{rel} ({info})")

    bt_pass, bt_fail = run_test_batch(bench_tests, timeout=180)
    sb_pass += bt_pass
    sb_fail.extend(bt_fail)
    sb_ms = (time.perf_counter() - t0) * 1000.0
    if sb_pass == total_sb:
        pts += 4.0
        details.append(f"product suites ({len(suite_targets)}/{len(suite_targets)} test+release) + bench tests ({len(bench_tests)}/{len(bench_tests)}): PASS ({sb_ms:.0f}ms)")
    else:
        pts += round(4.0 * sb_pass / total_sb, 2)
        msg = f"suites+bench FAIL ({sb_pass}/{total_sb}): {sb_fail}"
        details.append(msg)
        hard_failures.append(msg)

    return round(pts, 2), details


def main():
    t_start = time.perf_counter()
    print(f"=== Stone 0.2.0 Strict Fitness & Verification Scorecard ({STONE_BIN}) ===")
    if not STONE_BIN.is_file():
        print(f"FATAL: Stone compiler binary not found at {STONE_BIN}", file=sys.stderr)
        sys.exit(1)

    hard_failures: List[str] = []
    s1, d1 = score_compiler_and_gates(hard_failures)
    s2, d2 = score_soundness(hard_failures)
    s3, d3 = score_effects_and_proofs(hard_failures)
    s4, d4 = score_perf_and_wasm(hard_failures)
    s5, d5 = score_canon_pkg_and_suites(hard_failures)
    total = round(s1 + s2 + s3 + s4 + s5, 2)
    elapsed_s = round(time.perf_counter() - t_start, 2)

    report: Dict[str, Any] = {
        "compiler_gates": s1,
        "soundness": s2,
        "effects_proofs_verify": s3,
        "perf_wasm": s4,
        "canon_pkg_suites": s5,
        "total": total,
        "elapsed_s": elapsed_s,
        "hard_failures": hard_failures,
        "details": {
            "compiler_gates": d1,
            "soundness": d2,
            "effects_proofs_verify": d3,
            "perf_wasm": d4,
            "canon_pkg_suites": d5,
        },
    }
    print(f"  1. Compiler, Suites, ASan, Bare-Metal, MCP & 6/6 Seeds : {s1:5.2f} / 25.00  | {d1}")
    print(f"  2. Ownership, Borrowing & Linear Soundness             : {s2:5.2f} / 20.00  | {d2}")
    print(f"  3. Effects, Demonstratio (+/-) & BFS verify (+/-)      : {s3:5.2f} / 20.00  | {d3}")
    print(f"  4. Native -O3, WASM32 & Incremental Cache              : {s4:5.2f} / 15.00  | {d4}")
    print(f"  5. Full canon/ (5), Full pkg/ (63) & Suites/Bench      : {s5:5.2f} / 20.00  | {d5}")
    print("  -------------------------------------------------------------------------")
    print(f"  TOTAL FITNESS SCORE                                    : {total:5.2f} / 100.00 ({elapsed_s:.1f}s)")
    if hard_failures:
        print("  HARD GATE FAILURES (FAIL-CLOSED):", file=sys.stderr)
        for hf in hard_failures:
            print(f"    - {hf}", file=sys.stderr)
    if "--json" in sys.argv:
        print(json.dumps(report, indent=2))
    if hard_failures or total < 100.0:
        sys.exit(1)


if __name__ == "__main__":
    main()
