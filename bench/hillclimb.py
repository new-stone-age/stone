#!/usr/bin/env python3
"""
Stone Language Automated Hill-Climbing Fitness & Benchmark Harness.
Measures objective compiler correctness, soundness, Demonstratio static proofs,
native/WASM performance, and product-suite + Petra engine integration out of 100 pts.
"""

import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STONE_BIN = Path(os.environ.get("STONE_BIN", str(ROOT / "bootstrap" / "bin" / "stone")))
if not STONE_BIN.exists():
    STONE_BIN = ROOT / "bootstrap" / "bin" / "stonec"

ENV = os.environ.copy()


def run_cmd(cmd, cwd=ROOT, timeout=180):
    t0 = time.perf_counter()
    try:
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


def check_stone_snippet(src: str, extra_args=None):
    extra_args = extra_args or []
    with tempfile.NamedTemporaryFile("w", suffix=".stone", delete=False) as f:
        f.write(src)
        path = Path(f.name)
    try:
        rc, out, err, ms = run_cmd([str(STONE_BIN), "--json", "check", "--no-cache", *extra_args, str(path)])
        return rc, out, err, ms
    finally:
        path.unlink(missing_ok=True)


def score_correctness():
    """20 pts: Pure-Stone compiler & core regression suites + end-to-end check/test/run/fmt/lint smoke."""
    pts = 0.0
    details = []
    suites = [
        "compiler-stone/fmt.stone",
        "compiler-stone/lint.stone",
        "compiler-stone/lsp.stone",
        "compiler-stone/driver.stone",
        "compiler-stone/arm64.stone",
        "compiler-stone/main.stone",
        "tests/stone/core_language.stone",
        "tests/stone/algebraic_effects.stone",
        "tests/stone/crypto_tls_zstd.stone",
        "tests/stone/memory_and_perf.stone",
        "tests/stone/verify_models.stone",
    ]
    t0 = time.perf_counter()
    passed_suites = 0
    failed_suites = []
    for rel in suites:
        rc, out, err, _ = run_cmd([str(STONE_BIN), "test", str(ROOT / rel)], timeout=180)
        if rc == 0:
            passed_suites += 1
        else:
            failed_suites.append(f"{rel} (rc={rc}: {(err or out)[:80]})")
    rc_v, _, _, _ = run_cmd([str(STONE_BIN), "verify", str(ROOT / "tests/stone/verify_models.stone")], timeout=60)
    ms = (time.perf_counter() - t0) * 1000.0
    if passed_suites == len(suites) and rc_v == 0:
        pts += 14.0
        details.append(f"pure-Stone regression suite PASS ({passed_suites}/{len(suites)} suites + BFS verify, {ms:.0f}ms)")
    else:
        pts += round(14.0 * passed_suites / len(suites), 2)
        details.append(f"pure-Stone regression suite FAIL ({passed_suites}/{len(suites)}, verify={rc_v}): {failed_suites}")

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
    with tempfile.NamedTemporaryFile("w", suffix=".stone", delete=False) as f:
        f.write(smoke)
        p = Path(f.name)
    try:
        rc1, _, _, _ = run_cmd([str(STONE_BIN), "check", "--no-cache", str(p)])
        rc2, _, _, _ = run_cmd([str(STONE_BIN), "test", str(p)])
        rc3, _, _, _ = run_cmd([str(STONE_BIN), "run", str(p)])
        if rc1 == 0:
            pts += 2.0
        if rc2 == 0:
            pts += 2.0
        if rc3 == 0:
            pts += 2.0
        details.append(f"e2e smoke: check={rc1} test={rc2} run={rc3}")
    finally:
        p.unlink(missing_ok=True)
    return round(pts, 2), details


def score_soundness():
    """25 pts: 12 must-reject unsound programs + 6 must-accept ergonomic programs."""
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
    failures = []
    for name, src in must_reject:
        rc, _, _, _ = check_stone_snippet(src)
        if rc != 0 and rc != 124:
            rej_pass += 1
        elif rc == 124:
            failures.append(f"TIMEOUT ON NEGATIVE CASE: {name}")
        else:
            failures.append(f"SOUNDNESS HOLE: accepted {name}")
    for name, src in must_accept:
        rc, out, err, _ = check_stone_snippet(src)
        if rc == 0:
            acc_pass += 1
        else:
            failures.append(f"FALSE REJECT: rejected {name}: {out[:160]} {err[:160]}")

    pts = (rej_pass / len(must_reject)) * 18.0 + (acc_pass / len(must_accept)) * 7.0
    details = [f"must-reject: {rej_pass}/{len(must_reject)}, must-accept: {acc_pass}/{len(must_accept)}"] + failures
    return round(pts, 2), details


def score_effects_and_proofs():
    """15 pts: effect/sanctuary soundness + Demonstratio static proofs + verify model checker."""
    pts = 0.0
    details = []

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
        elif rc == 124:
            details.append(f"EFFECT TIMEOUT: {name}")
        else:
            details.append(f"EFFECT HOLE: accepted {name}")
    pts += (eff_ok / len(effect_rejects)) * 5.0
    details.append(f"effect-rejects: {eff_ok}/{len(effect_rejects)}")

    # Demonstratio static proof & zero-false-proof check
    proof_src = '''
@sanctuary
pub fn proven_div(a: i64, b: i64) -> i64
    requires { b > 0 }
{
    a / b
}

@sanctuary
pub fn guarded_div(a: i64, b: i64) -> i64 {
    if a >= 0 && b != 0 { a / b } else { 0 }
}

@sanctuary
pub fn unsafe_min_div(a: i64, b: i64) -> i64 {
    if b != 0 { a / b } else { 0 }
}

@sanctuary
pub fn sum_arr(n: i64) -> i64 requires { n > 0 } {
    let mut s = 0
    for i in 0..n {
        s = s + i
    }
    s
}

pub fn main() -> u8 { 0 }
'''
    rc, out, _, _ = check_stone_snippet(proof_src, ["--prove"])
    if rc == 0:
        try:
            data = json.loads(out)
            proven = data.get("proof", {}).get("proven", 0)
            elidable = data.get("proof", {}).get("elidable_checks", 0)
            if proven >= 2 and elidable >= 2:
                pts += 4.0
            elif proven >= 1:
                pts += 2.0
            details.append(f"Demonstratio: proven={proven}, elidable={elidable}")
        except Exception as e:
            details.append(f"proof json parse err: {e}")

    # Must reject provable division by zero!
    div_zero = '''
pub fn bad(x: i64) -> i64 {
    let d = 0
    x / d
}
pub fn main() -> u8 { 0 }
'''
    rc_dz, _, _, _ = check_stone_snippet(div_zero)
    if rc_dz != 0 and rc_dz != 124:
        pts += 2.0
        details.append("provable_div_zero rejected: PASS")
    else:
        details.append(f"provable_div_zero rejected: FAIL (rc={rc_dz})")

    # Verify finite-state model checker (both safe and counterexample)
    verify_src = '''
verify "safe_lock" {
    state locked: i64 = 0
    action acquire when locked == 0 { locked = 1 }
    action release when locked == 1 { locked = 0 }
    invariant { locked >= 0 && locked <= 1 }
}
pub fn main() -> u8 { 0 }
'''
    with tempfile.NamedTemporaryFile("w", suffix=".stone", delete=False) as f:
        f.write(verify_src)
        vp = Path(f.name)
    try:
        rc_v, out_v, _, _ = run_cmd([str(STONE_BIN), "--json", "verify", str(vp)])
        if rc_v == 0 and '"passed":true' in out_v:
            pts += 4.0
            details.append("verify BFS model checker: PASS")
        else:
            details.append(f"verify BFS model checker: FAIL ({out_v[:120]})")
    finally:
        vp.unlink(missing_ok=True)

    return round(pts, 2), details


def score_perf_and_wasm():
    """20 pts: Native -O3 speed, WASM32 build + size, incremental cache latency."""
    pts = 0.0
    details = []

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
    with tempfile.TemporaryDirectory() as td:
        td_path = Path(td)
        src_p = td_path / "bench.stone"
        bin_p = td_path / "bench_bin"
        wasm_p = td_path / "bench.wasm"
        src_p.write_text(bench_src)

        # Native release build
        rc_b, out_b, err_b, b_ms = run_cmd([str(STONE_BIN), "--json", "build", "--release", str(src_p), "-o", str(bin_p)])
        if rc_b == 0 and bin_p.exists():
            pts += 5.0
            rc_r, out_r, _, run_ms = run_cmd([str(bin_p)])
            if rc_r == 0 and "fib=5702887" in out_r:
                # Expect fast native execution (< 150ms for fib(34) + 200k divs at -O3!)
                if run_ms < 80.0:
                    pts += 6.0
                elif run_ms < 200.0:
                    pts += 4.5
                else:
                    pts += 2.5
                details.append(f"native -O3 fib(34)+200k_div: {run_ms:.1f}ms (build {b_ms:.0f}ms, out={out_r.strip()})")
            else:
                details.append(f"native run FAIL: rc={rc_r} out={out_r}")
        else:
            details.append(f"native build FAIL: {err_b[:160]}")

        # WASM32 build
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
        wsrc_p.write_text(wasm_src)
        rc_w, out_w, err_w, _ = run_cmd([str(STONE_BIN), "--json", "build", "--emit", "wasm", str(wsrc_p), "-o", str(wasm_p)])
        if rc_w == 0 and wasm_p.exists():
            wbytes = wasm_p.read_bytes()
            if wbytes[:4] == b"\x00asm":
                pts += 5.0 if len(wbytes) < 2048 else 3.5
                details.append(f"wasm32 valid binary: {len(wbytes)} bytes")
            else:
                details.append("wasm32 invalid magic bytes")
        else:
            details.append(f"wasm32 build FAIL: {err_w[:160]}")

        # Incremental cache check latency (verify actual cached=true hit!)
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
            details.append(f"incremental cached check MISS/FAIL (rc={rc_c}, cached={cache_hit})")

    return round(pts, 2), details


def score_suites_and_petra():
    """20 pts: Standard Canon + 24 pkg/ + 3 Suites + Petra Engine + Self-Hosting Bootstrap."""
    targets = [
        ("canon/math.stone", "test", 1.0),
        ("canon/liturgy.stone", "test", 1.0),
        ("pkg/sql/sql.stone", "test", 1.0),
        ("pkg/cbor/cbor.stone", "test", 1.0),
        ("pkg/compress/compress.stone", "test", 1.0),
        ("pkg/crypto/crypto.stone", "test", 1.0),
        ("pkg/regex/regex.stone", "test", 1.0),
        ("pkg/tui/tui.stone", "test", 1.0),
        ("suites/cathedral-cli/scribe.stone", "build", 1.5),
        ("suites/cathedral-cli/cantor.stone", "build", 1.5),
        ("suites/cathedral-cli/mason.stone", "build", 1.5),
        ("suites/scriptorium/breviary.stone", "build", 1.5),
        ("suites/scriptorium/codex.stone", "build", 1.0),
        ("suites/scriptorium/vellum.stone", "build", 1.0),
        ("suites/basilica-net/basilica.stone", "build", 1.5),
        ("engine/petra/games/lapis/main.stone", "build", 1.0),
        ("engine/petra/games/pilgrims_quest/main.stone", "build", 1.0),
        ("compiler-stone/main.stone", "test", 0.5),
    ]
    pts = 0.0
    details = []
    with tempfile.TemporaryDirectory() as td:
        for rel, mode, weight in targets:
            p = ROOT / rel
            if not p.exists():
                details.append(f"MISSING: {rel}")
                continue
            if mode == "test":
                rc, _, err, _ = run_cmd([str(STONE_BIN), "test", str(p)])
                if rc == 0:
                    pts += weight
                    details.append(f"PASS test: {rel}")
                else:
                    details.append(f"FAIL test: {rel} ({err[:100]})")
            else:
                out_bin = Path(td) / p.stem
                rc_t, _, _, _ = run_cmd([str(STONE_BIN), "test", str(p)])
                rc_b, _, err_b, _ = run_cmd([str(STONE_BIN), "build", "--release", str(p), "-o", str(out_bin)])
                if rc_t == 0 and rc_b == 0 and out_bin.exists():
                    pts += weight
                    details.append(f"PASS test+native: {rel}")
                else:
                    details.append(f"FAIL {rel}: test={rc_t} build={rc_b} {err_b[:100]}")
    return round(pts, 2), details


def main():
    print(f"=== Stone Hill-Climbing Fitness Scorecard ({STONE_BIN}) ===")
    s1, d1 = score_correctness()
    s2, d2 = score_soundness()
    s3, d3 = score_effects_and_proofs()
    s4, d4 = score_perf_and_wasm()
    s5, d5 = score_suites_and_petra()
    total = round(s1 + s2 + s3 + s4 + s5, 2)

    report = {
        "correctness": s1,
        "soundness": s2,
        "effects_proofs": s3,
        "perf_wasm": s4,
        "suites_petra": s5,
        "total": total,
        "details": {
            "correctness": d1,
            "soundness": d2,
            "effects_proofs": d3,
            "perf_wasm": d4,
            "suites_petra": d5,
        },
    }
    print(f"  1. Correctness & Front-End : {s1:5.2f} / 20.00  | {d1}")
    print(f"  2. Ownership & Soundness   : {s2:5.2f} / 25.00  | {d2}")
    print(f"  3. Effects & Demonstratio  : {s3:5.2f} / 15.00  | {d3}")
    print(f"  4. Native & WASM Perf      : {s4:5.2f} / 20.00  | {d4}")
    print(f"  5. Suites & Petra Engine   : {s5:5.2f} / 20.00  | {d5}")
    print(f"  ----------------------------------------------------")
    print(f"  TOTAL FITNESS SCORE        : {total:5.2f} / 100.00")
    if "--json" in sys.argv:
        print(json.dumps(report, indent=2))
    if total < 95.0:
        sys.exit(1)


if __name__ == "__main__":
    main()
