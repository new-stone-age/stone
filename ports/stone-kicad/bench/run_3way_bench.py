#!/usr/bin/env python3
"""
Automated, Reproducible 3-Way KiCad 10 Benchmark & Oracle Parity Runner.

Compares:
  - Stone-KiCad (`stone-kicad`: 1T, 16T, `--no-cycle-gc`, and `libstone_kicad.so` FFI host)
  - Native C++20 Reference Engine (`cpp-kicad-ref`: `-O3 -march=native` 1T & 16T)
  - Upstream `kicad-cli` (auto-detected or via `--kicad-cli`, gracefully marked
    "not installed on host" if absent)
  - `kicad-blood` (auto-detected or via `--kicad-blood`, gracefully marked
    "not installed on host" if absent)

Measures all 7 scorecard dimensions from `docs/PORTING_READINESS_KICAD.md` AND
enforces 100% Oracle Parity across DRC (T1/T2/T3), ERC (T4), `pcb fmt`,
`pcb save-edit`, Gerber/Drill/SVG exports, and 100 malformed fuzz boards.

Usage:
    python3 run_3way_bench.py --out results.json [--kicad-cli PATH] [--kicad-blood PATH]
"""

import argparse
import difflib
import json
import os
import platform
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple


# ============================================================================
# Subprocess & Timing Helpers
# ============================================================================


def run_cmd(
    cmd: List[str],
    *,
    cwd: Optional[Path] = None,
    timeout: float = 300.0,
    env: Optional[Dict[str, str]] = None,
) -> subprocess.CompletedProcess:
    return subprocess.run(
        cmd,
        cwd=str(cwd) if cwd else None,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        timeout=timeout,
        env=env,
    )


def bench_cold_ms(
    cmd: List[str],
    *,
    warmups: int = 2,
    runs: int = 7,
    allowed_rcs: Tuple[int, ...] = (0, 5),
    timeout: float = 120.0,
) -> Dict[str, Any]:
    """Measure cold CLI wall-clock ms (median of `runs` after `warmups`)."""
    for _ in range(warmups):
        res = run_cmd(cmd, timeout=timeout)
        if res.returncode not in allowed_rcs:
            return {
                "ok": False,
                "error": f"warmup rc={res.returncode}: {res.stderr.strip()[:300]}",
                "cmd": cmd,
            }

    samples_ms: List[float] = []
    for _ in range(runs):
        t0 = time.perf_counter_ns()
        res = run_cmd(cmd, timeout=timeout)
        t1 = time.perf_counter_ns()
        if res.returncode not in allowed_rcs:
            return {
                "ok": False,
                "error": f"run rc={res.returncode}: {res.stderr.strip()[:300]}",
                "cmd": cmd,
            }
        samples_ms.append((t1 - t0) / 1e6)

    samples_ms.sort()
    return {
        "ok": True,
        "median_ms": round(statistics.median(samples_ms), 3),
        "min_ms": round(samples_ms[0], 3),
        "max_ms": round(samples_ms[-1], 3),
        "mean_ms": round(statistics.mean(samples_ms), 3),
        "samples_ms": [round(x, 3) for x in samples_ms],
    }


def measure_peak_rss_mb(
    cmd: List[str],
    *,
    allowed_rcs: Tuple[int, ...] = (0, 5),
    timeout: float = 180.0,
) -> Dict[str, Any]:
    """Measure Peak Memory RSS (MB) via `/usr/bin/time -v`."""
    time_bin = shutil.which("/usr/bin/time") or shutil.which("time")
    if not time_bin or not Path(time_bin).exists():
        return {"ok": False, "error": "/usr/bin/time not available"}

    res = run_cmd([time_bin, "-v"] + cmd, timeout=timeout)
    if res.returncode not in allowed_rcs:
        return {
            "ok": False,
            "error": f"rc={res.returncode}: {res.stderr.strip()[-300:]}",
        }
    m = re.search(r"Maximum resident set size \(kbytes\):\s*(\d+)", res.stderr)
    if not m:
        return {"ok": False, "error": "could not parse Max RSS from /usr/bin/time -v"}
    kb = int(m.group(1))
    return {"ok": True, "rss_kb": kb, "rss_mb": round(kb / 1024.0, 2)}


def inspect_artifact(path: Path, work_dir: Path) -> Dict[str, Any]:
    """Measure unstripped bytes, stripped bytes (on temp copy), and `ldd` shared lib count."""
    if not path.exists():
        return {"ok": False, "error": f"missing artifact {path}"}
    raw_bytes = path.stat().st_size
    stripped_bytes = raw_bytes
    strip_bin = shutil.which("strip")
    if strip_bin:
        tmp_copy = work_dir / f"stripped_{path.name}_{os.getpid()}"
        shutil.copy2(path, tmp_copy)
        r = run_cmd([strip_bin, "--strip-unneeded", str(tmp_copy)])
        if r.returncode != 0:
            run_cmd([strip_bin, str(tmp_copy)])
        if tmp_copy.exists():
            stripped_bytes = tmp_copy.stat().st_size
            tmp_copy.unlink(missing_ok=True)

    ldd_libs: List[str] = []
    ldd_bin = shutil.which("ldd")
    if ldd_bin:
        r = run_cmd([ldd_bin, str(path)])
        if r.returncode == 0:
            for line in r.stdout.splitlines():
                s = line.strip()
                if not s or "statically linked" in s:
                    continue
                if "linux-vdso.so" in s:
                    continue
                lib_name = s.split()[0]
                ldd_libs.append(lib_name)

    return {
        "ok": True,
        "path": str(path),
        "raw_bytes": raw_bytes,
        "stripped_bytes": stripped_bytes,
        "stripped_kb": round(stripped_bytes / 1024.0, 1),
        "ldd_count": len(ldd_libs),
        "ldd_libs": ldd_libs,
    }


def parse_kv_or_json(stdout: str) -> Dict[str, Any]:
    """Parse structured benchmark stdout accepting either JSON or `key=value` text."""
    text = stdout.strip()
    if not text:
        return {}
    # Try last JSON object line first
    for line in reversed(text.splitlines()):
        line_s = line.strip()
        if line_s.startswith("{") and line_s.endswith("}"):
            try:
                return json.loads(line_s)
            except json.JSONDecodeError:
                pass
    try:
        return json.loads(text)
    except json.JSONDecodeError:
        pass

    # Fallback: extract key=value numeric tokens (e.g., parse_ms=12.3 p50_us=0.5)
    out: Dict[str, Any] = {}
    for k, v in re.findall(r"([A-Za-z0-9_.]+)\s*[:=]\s*([-+]?\d+(?:\.\d+)?)", text):
        key_norm = k.lower().replace(".", "")
        num = float(v) if "." in v else int(v)
        out[k] = num
        if key_norm not in out:
            out[key_norm] = num
    # Normalize stone-kicad bench-warm median aliases (`parse_med_ms` -> `parse_ms`, `drc_med_ms` -> `drc_ms`)
    if "parse_ms" not in out and "parse_med_ms" in out:
        out["parse_ms"] = out["parse_med_ms"]
    if "drc_ms" not in out and "drc_med_ms" in out:
        out["drc_ms"] = out["drc_med_ms"]
    return out


def parse_violations_report(path: Path) -> Tuple[int, Dict[str, int], Optional[str]]:
    """Parse DRC/ERC JSON output across stone-kicad (`rule`), cpp-kicad-ref (`type`),
    and upstream kicad-cli (`violations` + optional `unconnected_items`)."""
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except Exception as exc:
        return -1, {}, f"JSON parse error: {exc}"

    by_rule: Dict[str, int] = {}
    vlist = data.get("violations", [])
    for item in vlist:
        rule = item.get("rule") or item.get("type") or "unknown"
        by_rule[rule] = by_rule.get(rule, 0) + 1

    # Upstream kicad-cli separates unconnected_items into a top-level array
    if "unconnected_items" in data and isinstance(data["unconnected_items"], list):
        unconn_list = data["unconnected_items"]
        if unconn_list and "unconnected_items" not in by_rule:
            by_rule["unconnected_items"] = len(unconn_list)

    # Schematic sheets array in upstream kicad-cli ERC
    if "sheets" in data and isinstance(data["sheets"], list) and not vlist:
        for sh in data["sheets"]:
            for item in sh.get("violations", []):
                rule = item.get("rule") or item.get("type") or "unknown"
                by_rule[rule] = by_rule.get(rule, 0) + 1

    total = sum(by_rule.values())
    return total, by_rule, None


def count_sanctuary_functions(src_dir: Path) -> Dict[str, Any]:
    """Count `@sanctuary` functions vs total `fn` definitions in ports/stone-kicad/src/*.stone."""
    total_fns = 0
    sanctuary_fns = 0
    per_file: Dict[str, Dict[str, int]] = {}
    for f in sorted(src_dir.glob("*.stone")):
        if not f.is_file() or f.name.startswith("."):
            continue
        lines = f.read_text(encoding="utf-8", errors="ignore").splitlines()
        f_total = 0
        f_sanc = 0
        pending_sanctuary = False
        for line in lines:
            st = line.strip()
            if not st or st.startswith("//"):
                continue
            if st.startswith("@sanctuary"):
                pending_sanctuary = True
                continue
            if st.startswith("@"):
                continue
            if re.match(r"^(?:pub\s+)?fn\s+[A-Za-z_][A-Za-z0-9_]*", st):
                f_total += 1
                if pending_sanctuary:
                    f_sanc += 1
            pending_sanctuary = False
        total_fns += f_total
        sanctuary_fns += f_sanc
        per_file[f.name] = {"sanctuary": f_sanc, "total_fn": f_total}

    pct = round(100.0 * sanctuary_fns / total_fns, 1) if total_fns > 0 else 0.0
    return {
        "sanctuary_fns": sanctuary_fns,
        "total_fns": total_fns,
        "sanctuary_pct": pct,
        "per_file": per_file,
    }


def validate_gerber_dir(gdir: Path) -> Tuple[bool, str]:
    files = sorted(gdir.glob("*.gbr"))
    if not files:
        return False, "no .gbr files generated"
    for gf in files:
        txt = gf.read_text(encoding="utf-8", errors="ignore")
        for req in ("%FSLAX46Y46*%", "%MOMM*%", "M02*"):
            if req not in txt:
                return False, f"{gf.name} missing required RS-274X token '{req}'"
    return True, f"{len(files)} valid RS-274X .gbr files"


def validate_drill_output(target: Path) -> Tuple[bool, str]:
    drl_files = [target] if target.is_file() else sorted(target.glob("*.drl"))
    if not drl_files:
        return False, "no .drl file generated"
    txt = drl_files[0].read_text(encoding="utf-8", errors="ignore")
    for req in ("M48", "METRIC", "%", "M30"):
        if req not in txt:
            return False, f"{drl_files[0].name} missing Excellon token '{req}'"
    if not re.search(r"T\d+C\d", txt):
        return False, f"{drl_files[0].name} missing tool definition T<n>C<d>"
    return True, f"valid Excellon drill ({drl_files[0].stat().st_size} bytes)"


def validate_svg_file(svg_path: Path) -> Tuple[bool, str]:
    if not svg_path.exists():
        return False, "SVG file missing"
    try:
        tree = ET.fromstring(svg_path.read_text(encoding="utf-8"))
    except Exception as exc:
        return False, f"XML parse error: {exc}"
    if not tree.tag.endswith("svg"):
        return False, f"unexpected root tag {tree.tag}"
    elem_cnt = sum(1 for _ in tree.iter())
    if elem_cnt < 10:
        return False, f"SVG has too few elements ({elem_cnt})"
    return True, f"valid SVG 1.1 ({elem_cnt} elements, {svg_path.stat().st_size} bytes)"


CLEAN_FUZZ_EXIT_CODES = frozenset({0, 1, 5})


def run_fuzz_suite(
    binary: Path,
    fuzz_dir: Path,
    expected_count: int = 100,
    timeout_s: float = 10.0,
) -> Dict[str, Any]:
    files = sorted(fuzz_dir.glob("*.kicad_pcb"))
    survived = 0
    crashes: List[Dict[str, Any]] = []
    timeouts: List[str] = []
    t0 = time.perf_counter()
    for f in files:
        try:
            r = run_cmd([str(binary), "pcb", "drc", "--format", "json", str(f)], timeout=timeout_s)
            if r.returncode not in CLEAN_FUZZ_EXIT_CODES:
                crashes.append({"file": f.name, "rc": r.returncode})
            else:
                survived += 1
        except subprocess.TimeoutExpired:
            timeouts.append(f.name)
    elapsed_ms = round((time.perf_counter() - t0) * 1000.0, 1)
    count_ok = expected_count > 0 and len(files) == expected_count
    return {
        "expected": expected_count,
        "total": len(files),
        "survived": survived,
        "crashes": len(crashes),
        "timeouts": len(timeouts),
        "crash_details": crashes[:10],
        "timeout_details": timeouts[:10],
        "elapsed_ms": elapsed_ms,
        "pass": count_ok and len(crashes) == 0 and len(timeouts) == 0 and survived == len(files),
    }


def parse_ffi_bench_output(stdout: str) -> Dict[str, Any]:
    """Parse `ffi_host/bench_ffi.c` stdout into structured metrics."""
    res: Dict[str, Any] = {"raw_stdout": stdout.strip()}
    m_abi = re.search(r"ABI version=(\d+)", stdout)
    if m_abi:
        res["abi_version"] = int(m_abi.group(1))
    m_drc = re.search(
        r"synthetic DRC \((\d+) tracks\):\s*1T=(\d+) violations \(([\d.]+) ms\),\s*16T=(\d+) violations \(([\d.]+) ms\)",
        stdout,
    )
    if m_drc:
        res["synthetic_tracks"] = int(m_drc.group(1))
        res["drc_1t_violations"] = int(m_drc.group(2))
        res["drc_1t_ms"] = float(m_drc.group(3))
        res["drc_16t_violations"] = int(m_drc.group(4))
        res["drc_16t_ms"] = float(m_drc.group(5))
    m_eng = re.search(
        r"in-engine edits \((\d+) tracks, (\d+) edits\):\s*total=([\d.]+) ms,\s*mean=([\d.]+) us/edit",
        stdout,
    )
    if m_eng:
        res["in_engine_total_ms"] = float(m_eng.group(3))
        res["in_engine_mean_us"] = float(m_eng.group(4))
    m_lat = re.search(
        r"(\d+) interactive FFI edits.*?p50=([\d.]+) us,\s*p99=([\d.]+) us,\s*p99\.9=([\d.]+) us,\s*max=([\d.]+) us",
        stdout,
    )
    if m_lat:
        res["edits"] = int(m_lat.group(1))
        res["p50_us"] = float(m_lat.group(2))
        res["p99_us"] = float(m_lat.group(3))
        res["p999_us"] = float(m_lat.group(4))
        res["max_us"] = float(m_lat.group(5))
    return res


# ============================================================================
# Markdown Report Generator
# ============================================================================


def render_markdown_summary(report: Dict[str, Any]) -> str:
    lines: List[str] = []
    meta = report["meta"]
    lines.append("# Stone-KiCad 3-Way Benchmark & Oracle Parity Scorecard")
    lines.append("")
    lines.append(
        f"**Host:** `{meta['cpu_cores']}` cores · `{meta['platform']}` · "
        f"`{meta['clang_version']}` · **Corpus:** KiCad 10 (`T1` 500 segs, `T2` 15k segs, "
        f"`T3` 100k segs / {meta['t3_mb']:.2f} MB, `T4` 20 sheets / {meta['t4_pins']} pins)"
    )
    lines.append(
        f"**External Engines:** `kicad-cli`: `{report['external_engines']['kicad_cli']['status']}` · "
        f"`kicad-blood`: `{report['external_engines']['kicad_blood']['status']}`"
    )
    lines.append("")

    # Dimension 1: Cold CLI
    n_runs = meta.get("runs", 7)
    n_warmups = meta.get("warmups", 2)
    lines.append(f"## 1. Cold CLI Wall-Clock (ms, median of {n_runs} runs after {n_warmups} warmups)")
    lines.append("")
    lines.append("| Workload | `stone-kicad` (1T) | `stone-kicad` (16T) | `stone-kicad` (`--no-cycle-gc` 16T) | `cpp-kicad-ref` (1T) | `cpp-kicad-ref` (16T) | `kicad-cli` | `kicad-blood` |")
    lines.append("|---|---:|---:|---:|---:|---:|---:|---:|")

    def fmt_ms(d: Optional[Dict[str, Any]]) -> str:
        if not d:
            return "—"
        if d.get("status") == "not installed on host":
            return "not installed"
        if not d.get("ok"):
            return "ERR"
        return f"{d['median_ms']:.2f} ms"

    d1 = report["dim1_cold_cli_ms"]
    for wl in ("version_startup", "t1_drc", "t2_drc", "t3_drc", "t4_erc"):
        if wl not in d1:
            continue
        row = d1.get(wl, {})
        lines.append(
            f"| **{wl.upper()}** "
            f"| {fmt_ms(row.get('stone_1t'))} "
            f"| {fmt_ms(row.get('stone_16t'))} "
            f"| {fmt_ms(row.get('stone_nogc_16t'))} "
            f"| {fmt_ms(row.get('cpp_1t'))} "
            f"| {fmt_ms(row.get('cpp_16t'))} "
            f"| {fmt_ms(row.get('kicad_cli'))} "
            f"| {fmt_ms(row.get('kicad_blood'))} |"
        )
    lines.append("")

    # Dimension 2: Warm Engine Throughput
    d2 = report["dim2_warm_throughput"]
    lines.append("## 2. Warm Engine Throughput (T3 100k Segments + T4 ERC + T2 Exports)")
    lines.append("")
    lines.append("| Metric | `stone-kicad` | `stone-kicad` (`--no-cycle-gc`) | `cpp-kicad-ref` (`-O3`) |")
    lines.append("|---|---:|---:|---:|")

    def fmt_val(obj: Optional[Dict[str, Any]], key: str, unit: str = "") -> str:
        if not obj or not obj.get("ok") or key not in obj:
            return "—"
        return f"{obj[key]:.2f}{unit}"

    lines.append(
        f"| **T3 Parse Throughput (MB/s)** "
        f"| {fmt_val(d2.get('stone_t3_1t'), 'parse_mb_s', ' MB/s')} "
        f"| {fmt_val(d2.get('stone_nogc_t3_1t'), 'parse_mb_s', ' MB/s')} "
        f"| {fmt_val(d2.get('cpp_t3_1t'), 'parse_mb_s', ' MB/s')} |"
    )
    lines.append(
        f"| **T3 Parse Latency (ms)** "
        f"| {fmt_val(d2.get('stone_t3_1t'), 'parse_ms', ' ms')} "
        f"| {fmt_val(d2.get('stone_nogc_t3_1t'), 'parse_ms', ' ms')} "
        f"| {fmt_val(d2.get('cpp_t3_1t'), 'parse_ms', ' ms')} |"
    )
    lines.append(
        f"| **T3 DRC 1-Thread (ms)** "
        f"| {fmt_val(d2.get('stone_t3_1t'), 'drc_ms', ' ms')} "
        f"| {fmt_val(d2.get('stone_nogc_t3_1t'), 'drc_ms', ' ms')} "
        f"| {fmt_val(d2.get('cpp_t3_1t'), 'drc_ms', ' ms')} |"
    )
    lines.append(
        f"| **T3 DRC 16-Thread (ms)** "
        f"| {fmt_val(d2.get('stone_t3_16t'), 'drc_ms', ' ms')} "
        f"| {fmt_val(d2.get('stone_nogc_t3_16t'), 'drc_ms', ' ms')} "
        f"| {fmt_val(d2.get('cpp_t3_16t'), 'drc_ms', ' ms')} |"
    )
    lines.append("")
    lines.append("### T2 Manufacturing Exports (15,000 Segments — median of 5 runs)")
    lines.append("")
    lines.append("| Export | `stone-kicad` | `stone-kicad` (`--no-cycle-gc`) | `cpp-kicad-ref` (`-O3`) | `kicad-cli` | `kicad-blood` |")
    lines.append("|---|---:|---:|---:|---:|---:|")
    for exp_key, label in (
        ("t2_gerbers", "T2 Gerber Export (ms)"),
        ("t2_drill", "T2 Excellon Drill Export (ms)"),
        ("t2_svg", "T2 SVG 1.1 Export (ms)"),
    ):
        ex = d2.get("exports", {}).get(exp_key, {})
        lines.append(
            f"| **{label}** "
            f"| {fmt_ms(ex.get('stone'))} "
            f"| {fmt_ms(ex.get('stone_nogc'))} "
            f"| {fmt_ms(ex.get('cpp'))} "
            f"| {fmt_ms(ex.get('kicad_cli'))} "
            f"| {fmt_ms(ex.get('kicad_blood'))} |"
        )
    lines.append("")

    # Dimension 3: Interactive Tail Latency
    d3 = report["dim3_interactive_tail_us"]
    lines.append("## 3. Interactive Tail Latency (1,000 Incremental Edits — µs)")
    lines.append("")
    lines.append("| Engine / Mode | Parse (ms) | P50 (µs) | P99 (µs) | P99.9 (µs) | Max (µs) |")
    lines.append("|---|---:|---:|---:|---:|---:|")
    for label, key in (
        ("`stone-kicad` CLI `bench-edits` (T3)", "stone_cli_t3"),
        ("`stone-kicad --no-cycle-gc` CLI `bench-edits` (T3)", "stone_nogc_cli_t3"),
        ("`cpp-kicad-ref` CLI `bench-edits` (T3)", "cpp_cli_t3"),
        ("`libstone_kicad.so` `dlopen` C-ABI host (16-neighbor)", "stone_ffi_host"),
    ):
        r = d3.get(key, {})
        if r and r.get("ok"):
            pms = f"{r['parse_ms']:.2f}" if "parse_ms" in r else "—"
            lines.append(
                f"| **{label}** | {pms} | {r.get('p50_us', 0):.3f} | {r.get('p99_us', 0):.3f} "
                f"| {r.get('p999_us', 0):.3f} | {r.get('max_us', 0):.3f} |"
            )
        else:
            lines.append(f"| **{label}** | — | — | — | — | — |")
    lines.append("")

    # Dimension 4 & 5: Memory RSS & Artifact Footprint
    d4 = report["dim4_peak_rss_mb"]
    d5 = report["dim5_artifacts"]
    lines.append("## 4 & 5. Peak Memory RSS (T3 100k Segs) & Artifact Footprint")
    lines.append("")
    lines.append("| Binary / Library | T3 Peak RSS (1T) | T3 Peak RSS (16T) | Stripped Size | `ldd` Shared Libs |")
    lines.append("|---|---:|---:|---:|---:|")

    def fmt_rss(x: Optional[Dict[str, Any]]) -> str:
        return f"{x['rss_mb']:.2f} MB" if x and x.get("ok") else "—"

    def fmt_art(x: Optional[Dict[str, Any]]) -> Tuple[str, str]:
        if not x or not x.get("ok"):
            return "—", "—"
        return f"{x['stripped_kb']:.1f} KB ({x['stripped_bytes']:,} B)", str(x["ldd_count"])

    for label, rss1, rss16, art_key in (
        ("`stone-kicad`", "stone_1t", "stone_16t", "stone_kicad"),
        ("`stone-kicad` (`--no-cycle-gc`)", "stone_nogc_1t", "stone_nogc_16t", "stone_kicad_nogc"),
        ("`libstone_kicad.so`", None, None, "libstone_kicad_so"),
        ("`cpp-kicad-ref` (`-O3`)", "cpp_1t", "cpp_16t", "cpp_kicad_ref"),
        ("`blood-kicad-cli` (KiCad Blood)", "kicad_blood", "kicad_blood", "kicad_blood"),
        ("`libkicad_blood.so` (KiCad Blood FFI)", None, None, "libkicad_blood_so"),
        ("`kicad-cli` (Upstream KiCad 10)", "kicad_cli", "kicad_cli", None),
    ):
        if art_key is None and not (rss1 and d4.get(rss1, {}).get("ok")):
            continue
        if art_key in ("kicad_blood", "libkicad_blood_so") and not d5.get(art_key, {}).get("ok"):
            continue
        sz, ldd_n = fmt_art(d5.get(art_key)) if art_key else ("Flatpak bundle", "—")
        lines.append(
            f"| **{label}** | {fmt_rss(d4.get(rss1)) if rss1 else '—'} "
            f"| {fmt_rss(d4.get(rss16)) if rss16 else '—'} | {sz} | {ldd_n} |"
        )
    lines.append("")

    # Dimension 6: Build Ergonomics
    d6 = report["dim6_build_ergonomics"]
    lines.append("## 6. Build Ergonomics")
    lines.append("")
    lines.append("| Build Task | Wall-Clock (s) | Status |")
    lines.append("|---|---:|---|")
    for k, label in (
        ("stone_clean_release", "`stone build --release` (clean)"),
        ("stone_incremental_1file", "`stone build --release --incremental` (1-file edit)"),
        ("stone_shared_lib", "`stone build --release --emit shared` (`libstone_kicad.so`)"),
        ("cpp_clean_release", "`clang++ -std=c++20 -O3 -march=native` (`cpp_kicad_ref`)"),
    ):
        b = d6.get(k, {})
        if b.get("ok"):
            lines.append(f"| **{label}** | {b['elapsed_s']:.2f} s | OK |")
        else:
            lines.append(f"| **{label}** | — | {b.get('error', 'skipped')[:60]} |")
    lines.append("")

    # Dimension 7: Formal Safety & Fuzzing Ledger
    d7 = report["dim7_formal_safety"]
    lines.append("## 7. Formal Safety & Fuzzing Ledger (Stone-Unique Differentiator)")
    lines.append("")
    prove = d7.get("demonstratio", {})
    sanc = d7.get("sanctuary", {})
    ver = d7.get("verify_bfs", {})
    fz_s = d7.get("fuzz_stone", {})
    fz_c = d7.get("fuzz_cpp", {})
    lines.append("| Guarantee | `stone-kicad` | `cpp-kicad-ref` |")
    lines.append("|---|---|---|")
    lines.append(
        f"| **`Demonstratio` Static Proofs / Elidable Checks** "
        f"| {prove.get('proven', 0)} proven / {prove.get('elidable_checks', 0)} elidable ({prove.get('disproven', 0)} disproven) "
        f"| N/A (unchecked C++) |"
    )
    lines.append(
        f"| **`@sanctuary` Pure Effect-Isolated Functions** "
        f"| {sanc.get('sanctuary_fns', 0)} / {sanc.get('total_fns', 0)} ({sanc.get('sanctuary_pct', 0)}%) "
        f"| N/A (ambient IO/UB) |"
    )
    lines.append(
        f"| **`verify --all` Exhaustive BFS Models** "
        f"| {ver.get('passed', 0)} verified ({ver.get('violated', 0)} violated), {ver.get('total_states_explored', 0):,} states "
        f"| N/A |"
    )
    lines.append(
        f"| **Malformed `.kicad_pcb` Fuzz Survival (100 inputs)** "
        f"| {fz_s.get('survived', 0)}/{fz_s.get('total', 100)} survived ({fz_s.get('crashes', 0)} crashes) "
        f"| {fz_c.get('survived', 0)}/{fz_c.get('total', 100)} survived ({fz_c.get('crashes', 0)} crashes) |"
    )
    lines.append("")

    # Oracle Parity Ledger
    par = report["oracle_parity"]
    lines.append("## Oracle Parity Verification Ledger")
    lines.append("")
    lines.append("| Check | Status | Details |")
    lines.append("|---|---|---|")
    for name, item in par.get("checks", {}).items():
        badge = "PASS" if item.get("pass") else "FAIL"
        lines.append(f"| **{name}** | **{badge}** | {item.get('detail', '')} |")
    lines.append("")
    lines.append(f"**Overall Oracle Parity:** `{'PASS (100%)' if par.get('all_passed') else 'FAIL'}`")
    lines.append("")
    return "\n".join(lines)


# ============================================================================
# Main Runner
# ============================================================================


def main() -> int:
    ap = argparse.ArgumentParser(description="Stone-KiCad 3-Way Benchmark & Oracle Parity Runner")
    ap.add_argument("--out", required=True, help="Output JSON results file path")
    ap.add_argument("--markdown-out", default="", help="Optional output Markdown summary path")
    ap.add_argument("--kicad-cli", default="", help="Optional path to upstream kicad-cli binary")
    ap.add_argument("--kicad-blood", default="", help="Optional path to kicad-blood binary")
    ap.add_argument("--stone", default="", help="Path to pure-Stone compiler binary (default: bootstrap/bin/stone)")
    ap.add_argument("--corpus-dir", default="", help="Existing corpus dir (otherwise auto-generated in temp)")
    ap.add_argument("--work-dir", default="", help="Scratch build/output directory (default: temp dir)")
    ap.add_argument("--runs", type=int, default=7, help="Cold CLI measurement runs (default: 7)")
    ap.add_argument("--warmups", type=int, default=2, help="Cold CLI warmup runs (default: 2)")
    ap.add_argument("--keep-work-dir", action="store_true", help="Keep temporary work directory")
    args = ap.parse_args()

    bench_dir = Path(__file__).resolve().parent
    port_dir = bench_dir.parent
    repo_root = port_dir.parent.parent

    stone_bin = Path(args.stone).resolve() if args.stone else (repo_root / "bootstrap" / "bin" / "stone")
    if not stone_bin.exists():
        found = shutil.which("stone")
        if found:
            stone_bin = Path(found).resolve()

    kicad_cli_path = args.kicad_cli or shutil.which("kicad-cli") or ""
    kicad_blood_path = args.kicad_blood or shutil.which("kicad-blood") or ""

    owned_tmpdir = False
    if args.work_dir:
        work_dir = Path(args.work_dir).resolve()
        work_dir.mkdir(parents=True, exist_ok=True)
    else:
        work_dir = Path(tempfile.mkdtemp(prefix="stone_kicad_3way_"))
        owned_tmpdir = True

    try:
        return run_benchmark_suite(
            args=args,
            bench_dir=bench_dir,
            port_dir=port_dir,
            repo_root=repo_root,
            stone_bin=stone_bin,
            kicad_cli_path=kicad_cli_path,
            kicad_blood_path=kicad_blood_path,
            work_dir=work_dir,
        )
    finally:
        if owned_tmpdir and not args.keep_work_dir:
            shutil.rmtree(work_dir, ignore_errors=True)


def run_benchmark_suite(
    *,
    args: argparse.Namespace,
    bench_dir: Path,
    port_dir: Path,
    repo_root: Path,
    stone_bin: Path,
    kicad_cli_path: str,
    kicad_blood_path: str,
    work_dir: Path,
) -> int:
    # ------------------------------------------------------------------------
    # 0. Generate or Load Corpus
    # ------------------------------------------------------------------------
    if args.corpus_dir:
        corpus_dir = Path(args.corpus_dir).resolve()
    else:
        corpus_dir = work_dir / "corpus"
        gen_script = bench_dir / "generate_corpus.py"
        print(f"[0/7] Generating KiCad 10 corpus into {corpus_dir} ...")
        r = run_cmd([sys.executable, str(gen_script), str(corpus_dir)])
        if r.returncode != 0:
            print(f"ERROR generating corpus:\n{r.stderr}", file=sys.stderr)
            return 1

    manifest = json.loads((corpus_dir / "manifest.json").read_text(encoding="utf-8"))
    t1_pcb = corpus_dir / "t1_small.kicad_pcb"
    t2_pcb = corpus_dir / "t2_medium.kicad_pcb"
    t3_pcb = corpus_dir / "t3_large.kicad_pcb"
    t4_sch = corpus_dir / "t4_hierarchical.kicad_sch"
    fuzz_dir = corpus_dir / "fuzz_malformed"

    clang_ver = "unknown"
    r_cv = run_cmd(["clang++", "--version"])
    if r_cv.returncode == 0 and r_cv.stdout:
        clang_ver = r_cv.stdout.splitlines()[0].strip()

    report: Dict[str, Any] = {
        "meta": {
            "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "platform": f"{platform.system()} {platform.machine()}",
            "cpu_cores": os.cpu_count() or 1,
            "clang_version": clang_ver,
            "stone_bin": str(stone_bin),
            "runs": args.runs,
            "warmups": args.warmups,
            "t3_mb": round(t3_pcb.stat().st_size / (1024 * 1024), 2),
            "t4_pins": manifest["tiers"]["t4_hierarchical"]["counts"]["pins"],
            "corpus_manifest_sha256": {
                k: v["sha256"] for k, v in manifest["tiers"].items()
            },
        },
        "external_engines": {
            "kicad_cli": {
                "installed": bool(kicad_cli_path),
                "path": kicad_cli_path or None,
                "status": kicad_cli_path if kicad_cli_path else "not installed on host",
            },
            "kicad_blood": {
                "installed": bool(kicad_blood_path),
                "path": kicad_blood_path or None,
                "status": kicad_blood_path if kicad_blood_path else "not installed on host",
            },
        },
        "dim1_cold_cli_ms": {},
        "dim2_warm_throughput": {"exports": {}},
        "dim3_interactive_tail_us": {},
        "dim4_peak_rss_mb": {},
        "dim5_artifacts": {},
        "dim6_build_ergonomics": {},
        "dim7_formal_safety": {},
        "oracle_parity": {"checks": {}, "all_passed": False},
    }

    # ------------------------------------------------------------------------
    # 1. Build Engines & Measure Dimension 6 (Build Ergonomics)
    # ------------------------------------------------------------------------
    print("[1/7] Building C++20 reference engine and stone-kicad artifacts ...")
    cpp_src = bench_dir / "cpp_kicad_ref.cpp"
    cpp_bin = work_dir / "cpp_kicad_ref"
    t0 = time.perf_counter()
    r_cpp = run_cmd(
        ["clang++", "-std=c++20", "-O3", "-march=native", "-pthread", str(cpp_src), "-o", str(cpp_bin)]
    )
    if r_cpp.returncode != 0:
        r_cpp = run_cmd(
            ["clang++", "-std=c++20", "-O3", "-pthread", str(cpp_src), "-o", str(cpp_bin)]
        )
    cpp_build_s = round(time.perf_counter() - t0, 3)
    report["dim6_build_ergonomics"]["cpp_clean_release"] = (
        {"ok": True, "elapsed_s": cpp_build_s}
        if r_cpp.returncode == 0
        else {"ok": False, "error": r_cpp.stderr.strip()[:300]}
    )
    if r_cpp.returncode != 0:
        print(f"ERROR compiling cpp_kicad_ref.cpp:\n{r_cpp.stderr}", file=sys.stderr)
        return 1

    main_entry = port_dir / "src" / "main.stone"
    ffi_entry = (port_dir / "src" / "ffi.stone") if (port_dir / "src" / "ffi.stone").exists() else main_entry
    stone_kicad_bin = work_dir / "stone-kicad"
    stone_kicad_nogc_bin = work_dir / "stone-kicad-nogc"
    stone_so_path = work_dir / "libstone_kicad.so"
    ffi_host_bin = work_dir / "bench_ffi"

    have_stone_bin = False
    have_stone_nogc = False
    have_stone_so = False

    if stone_bin.exists() and main_entry.exists():
        # Clean release build of stone-kicad
        t0 = time.perf_counter()
        r_sb = run_cmd([str(stone_bin), "build", str(main_entry), "--release", "-o", str(stone_kicad_bin)])
        sb_s = round(time.perf_counter() - t0, 3)
        if r_sb.returncode == 0 and stone_kicad_bin.exists():
            have_stone_bin = True
            report["dim6_build_ergonomics"]["stone_clean_release"] = {"ok": True, "elapsed_s": sb_s}
        else:
            report["dim6_build_ergonomics"]["stone_clean_release"] = {
                "ok": False,
                "error": (r_sb.stderr or r_sb.stdout).strip()[:400],
            }

        # Optional `--no-cycle-gc` build (gracefully skipped if flag unsupported)
        r_nogc = run_cmd(
            [str(stone_bin), "build", str(main_entry), "--release", "--no-cycle-gc", "-o", str(stone_kicad_nogc_bin)]
        )
        if r_nogc.returncode == 0 and stone_kicad_nogc_bin.exists():
            have_stone_nogc = True
            report["dim6_build_ergonomics"]["stone_no_cycle_gc"] = {"ok": True}
        else:
            report["dim6_build_ergonomics"]["stone_no_cycle_gc"] = {
                "ok": False,
                "error": (r_nogc.stderr or r_nogc.stdout).strip()[:200],
            }

        # Shared library `libstone_kicad.so` + C FFI host
        t0 = time.perf_counter()
        r_so = run_cmd(
            [str(stone_bin), "build", str(ffi_entry), "--release", "--emit", "shared", "-o", str(stone_so_path)]
        )
        so_s = round(time.perf_counter() - t0, 3)
        if r_so.returncode == 0 and stone_so_path.exists():
            have_stone_so = True
            report["dim6_build_ergonomics"]["stone_shared_lib"] = {"ok": True, "elapsed_s": so_s}
            ffi_c = port_dir / "ffi_host" / "bench_ffi.c"
            if ffi_c.exists():
                r_fc = run_cmd(["clang", "-O3", str(ffi_c), "-ldl", "-pthread", "-o", str(ffi_host_bin)])
                if r_fc.returncode != 0:
                    ffi_host_bin.unlink(missing_ok=True)
        else:
            report["dim6_build_ergonomics"]["stone_shared_lib"] = {
                "ok": False,
                "error": (r_so.stderr or r_so.stdout).strip()[:300],
            }

        # 1-file incremental edit rebuild benchmark in an isolated scratch copy (never touches repo!)
        inc_proj = work_dir / "inc_stone_kicad"
        shutil.copytree(port_dir / "src", inc_proj / "src")
        if (port_dir / "package.stone").exists():
            shutil.copy2(port_dir / "package.stone", inc_proj / "package.stone")
        inc_entry = inc_proj / "src" / "main.stone"
        inc_out = inc_proj / "stone-kicad-inc"
        # Prime incremental cache
        r_prime = run_cmd(
            [str(stone_bin), "build", str(inc_entry), "--release", "--incremental", "-o", str(inc_out)],
            cwd=inc_proj,
        )
        if r_prime.returncode == 0:
            edit_mod = inc_proj / "src" / "geom.stone"
            if not edit_mod.exists():
                edit_mod = inc_entry
            with edit_mod.open("a", encoding="utf-8") as fh:
                fh.write("\n// incremental rebuild benchmark touch\n")
            t0 = time.perf_counter()
            r_inc = run_cmd(
                [str(stone_bin), "build", str(inc_entry), "--release", "--incremental", "-o", str(inc_out)],
                cwd=inc_proj,
            )
            inc_s = round(time.perf_counter() - t0, 3)
            report["dim6_build_ergonomics"]["stone_incremental_1file"] = (
                {"ok": True, "elapsed_s": inc_s}
                if r_inc.returncode == 0
                else {"ok": False, "error": (r_inc.stderr or r_inc.stdout).strip()[:200]}
            )
        else:
            report["dim6_build_ergonomics"]["stone_incremental_1file"] = {
                "ok": False,
                "error": (r_prime.stderr or r_prime.stdout).strip()[:200],
            }
    else:
        report["dim6_build_ergonomics"]["stone_clean_release"] = {
            "ok": False,
            "error": f"stone ({stone_bin}) or entry ({main_entry}) not found",
        }

    # Fail closed immediately if the Stone binary failed to build or compiler is unavailable
    if not have_stone_bin:
        build_err = report["dim6_build_ergonomics"].get("stone_clean_release", {}).get(
            "error", f"stone compiler unavailable or failed ({stone_bin})"
        )
        print(f"ERROR: stone-kicad failed to compile or is unavailable: {build_err}", file=sys.stderr)
        report["oracle_parity"]["checks"]["stone_build"] = {
            "pass": False,
            "detail": f"stone-kicad binary unavailable: {build_err}",
        }
        report["oracle_parity"]["all_passed"] = False
        out_json = Path(args.out).resolve()
        out_json.parent.mkdir(parents=True, exist_ok=True)
        out_json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        if args.markdown_out:
            md_path = Path(args.markdown_out).resolve()
            md_path.parent.mkdir(parents=True, exist_ok=True)
            md_path.write_text(render_markdown_summary(report), encoding="utf-8")
        return 1

    # ------------------------------------------------------------------------
    # 2. Oracle Parity Suite (100% Parity Verification)
    # ------------------------------------------------------------------------
    print("[2/7] Verifying 100% Oracle Parity across DRC, ERC, fmt, save-edit, exports ...")
    checks = report["oracle_parity"]["checks"]
    parity_dir = work_dir / "parity"
    parity_dir.mkdir(parents=True, exist_ok=True)

    # DRC parity on T1, T2, T3
    for tier_key, pcb_file in (("t1_small", t1_pcb), ("t2_medium", t2_pcb), ("t3_large", t3_pcb)):
        exp_drc = {k: v for k, v in manifest["tiers"][tier_key]["expected_drc_violations"].items() if k != "total"}
        exp_total = manifest["tiers"][tier_key]["expected_drc_violations"]["total"]

        cpp_1t_json = parity_dir / f"{tier_key}_cpp_1t.json"
        cpp_16t_json = parity_dir / f"{tier_key}_cpp_16t.json"
        rc_c1 = run_cmd([str(cpp_bin), "pcb", "drc", "--format", "json", "--exit-code-violations", "--threads", "1", "-o", str(cpp_1t_json), str(pcb_file)]).returncode
        rc_c16 = run_cmd([str(cpp_bin), "pcb", "drc", "--format", "json", "--exit-code-violations", "--threads", "16", "-o", str(cpp_16t_json), str(pcb_file)]).returncode
        c1_tot, c1_rules, c1_err = parse_violations_report(cpp_1t_json)
        c16_tot, c16_rules, c16_err = parse_violations_report(cpp_16t_json)

        if have_stone_bin:
            st_1t_json = parity_dir / f"{tier_key}_stone_1t.json"
            st_16t_json = parity_dir / f"{tier_key}_stone_16t.json"
            rc_s1 = run_cmd([str(stone_kicad_bin), "pcb", "drc", "--format", "json", "--exit-code-violations", "--threads", "1", "-o", str(st_1t_json), str(pcb_file)]).returncode
            rc_s16 = run_cmd([str(stone_kicad_bin), "pcb", "drc", "--format", "json", "--exit-code-violations", "--threads", "16", "-o", str(st_16t_json), str(pcb_file)]).returncode
            s1_tot, s1_rules, s1_err = parse_violations_report(st_1t_json)
            s16_tot, s16_rules, s16_err = parse_violations_report(st_16t_json)
            ok = (
                c1_err is None and c16_err is None and s1_err is None and s16_err is None
                and c1_tot == c16_tot == s1_tot == s16_tot == exp_total
                and c1_rules == c16_rules == s1_rules == s16_rules == exp_drc
                and rc_c1 == 5 and rc_c16 == 5 and rc_s1 == 5 and rc_s16 == 5
            )
            detail = (
                f"expected={exp_total}, stone(1T/16T)={s1_tot}/{s16_tot} (rc={rc_s1}/{rc_s16}), "
                f"cpp(1T/16T)={c1_tot}/{c16_tot} (rc={rc_c1}/{rc_c16})"
            )
            if not ok:
                detail += f" | stone_rules={s1_rules} cpp_rules={c1_rules} exp={exp_drc}"
            checks[f"drc_{tier_key}"] = {"pass": ok, "detail": detail}
        else:
            checks[f"drc_{tier_key}"] = {
                "pass": False,
                "detail": f"FAIL: stone-kicad binary unavailable (cpp(1T/16T)={c1_tot}/{c16_tot}, expected={exp_total})",
            }

    # ERC parity on T4
    exp_erc = {k: v for k, v in manifest["tiers"]["t4_hierarchical"]["expected_erc_violations"].items() if k != "total"}
    exp_erc_tot = manifest["tiers"]["t4_hierarchical"]["expected_erc_violations"]["total"]
    cpp_erc_json = parity_dir / "t4_cpp_erc.json"
    rc_ce = run_cmd([str(cpp_bin), "sch", "erc", "--format", "json", "--exit-code-violations", "-o", str(cpp_erc_json), str(t4_sch)]).returncode
    ce_tot, ce_rules, ce_err = parse_violations_report(cpp_erc_json)
    if have_stone_bin:
        st_erc_json = parity_dir / "t4_stone_erc.json"
        rc_se = run_cmd([str(stone_kicad_bin), "sch", "erc", "--format", "json", "--exit-code-violations", "-o", str(st_erc_json), str(t4_sch)]).returncode
        se_tot, se_rules, se_err = parse_violations_report(st_erc_json)
        ok = (
            ce_err is None and se_err is None
            and ce_tot == se_tot == exp_erc_tot
            and ce_rules == se_rules == exp_erc
            and rc_ce == 5 and rc_se == 5
        )
        detail = f"expected={exp_erc_tot}, stone={se_tot} (rc={rc_se}), cpp={ce_tot} (rc={rc_ce})"
        if not ok:
            detail += f" | stone_rules={se_rules} cpp_rules={ce_rules} exp={exp_erc}"
        checks["erc_t4_hierarchical"] = {"pass": ok, "detail": detail}
    else:
        checks["erc_t4_hierarchical"] = {
            "pass": False,
            "detail": f"FAIL: stone-kicad binary unavailable (cpp={ce_tot}, expected={exp_erc_tot})",
        }

    # pcb fmt byte-identical roundtrip & pcb save-edit minimal diff
    t1_orig = t1_pcb.read_bytes()
    t1_orig_lines = t1_orig.decode("utf-8").splitlines()
    for eng_name, eng_bin in ([("cpp", cpp_bin)] + ([("stone", stone_kicad_bin)] if have_stone_bin else [])):
        fmt_out = parity_dir / f"t1_fmt_{eng_name}.kicad_pcb"
        r_chk = run_cmd([str(eng_bin), "pcb", "fmt", "--check", str(t1_pcb)])
        r_fmt = run_cmd([str(eng_bin), "pcb", "fmt", "-o", str(fmt_out), str(t1_pcb)])
        fmt_ok = r_chk.returncode == 0 and r_fmt.returncode == 0 and fmt_out.exists() and fmt_out.read_bytes() == t1_orig
        checks[f"pcb_fmt_{eng_name}"] = {
            "pass": fmt_ok,
            "detail": "byte-identical unmodified roundtrip" if fmt_ok else f"chk_rc={r_chk.returncode} fmt_rc={r_fmt.returncode}",
        }

        edit_out = parity_dir / f"t1_edit_{eng_name}.kicad_pcb"
        r_ed = run_cmd([str(eng_bin), "pcb", "save-edit", "5", "1.25", "-0.75", "-o", str(edit_out), str(t1_pcb)])
        if r_ed.returncode == 0 and edit_out.exists():
            ed_lines = edit_out.read_text(encoding="utf-8").splitlines()
            diff = list(difflib.unified_diff(t1_orig_lines, ed_lines, n=0))
            added = [ln for ln in diff if ln.startswith("+") and not ln.startswith("+++")]
            removed = [ln for ln in diff if ln.startswith("-") and not ln.startswith("---")]
            ed_ok = len(added) == 1 and len(removed) == 1 and "(segment" in added[0]
            checks[f"pcb_save_edit_{eng_name}"] = {
                "pass": ed_ok,
                "detail": f"selective span diff: -{len(removed)}/+{len(added)} line(s)",
            }
        else:
            checks[f"pcb_save_edit_{eng_name}"] = {
                "pass": False,
                "detail": f"rc={r_ed.returncode}: {r_ed.stderr.strip()[:120]}",
            }

        # Export validations: Gerbers, Drill, SVG
        gdir = parity_dir / f"gerbers_{eng_name}"
        drl_out = parity_dir / f"t1_{eng_name}.drl"
        svg_out = parity_dir / f"t1_{eng_name}.svg"
        rg = run_cmd([str(eng_bin), "pcb", "export", "gerbers", "-o", str(gdir), str(t1_pcb)])
        rd = run_cmd([str(eng_bin), "pcb", "export", "drill", "-o", str(drl_out), str(t1_pcb)])
        rs = run_cmd([str(eng_bin), "pcb", "export", "svg", "-o", str(svg_out), str(t1_pcb)])
        g_ok, g_msg = validate_gerber_dir(gdir) if rg.returncode == 0 else (False, f"rc={rg.returncode}")
        d_ok, d_msg = validate_drill_output(drl_out) if rd.returncode == 0 else (False, f"rc={rd.returncode}")
        s_ok, s_msg = validate_svg_file(svg_out) if rs.returncode == 0 else (False, f"rc={rs.returncode}")
        checks[f"export_gerbers_{eng_name}"] = {"pass": g_ok, "detail": g_msg}
        checks[f"export_drill_{eng_name}"] = {"pass": d_ok, "detail": d_msg}
        checks[f"export_svg_{eng_name}"] = {"pass": s_ok, "detail": s_msg}

    report["oracle_parity"]["all_passed"] = all(c["pass"] for c in checks.values())

    # ------------------------------------------------------------------------
    # 3. Dimension 1 — Cold CLI Wall-Clock (ms, median of 7 after 2 warmups)
    # ------------------------------------------------------------------------
    print(f"[3/7] Running Dimension 1: Cold CLI Wall-Clock (warmups={args.warmups}, runs={args.runs}) ...")
    ver_row: Dict[str, Any] = {
        "cpp_1t": bench_cold_ms([str(cpp_bin), "--version"], warmups=args.warmups, runs=args.runs),
    }
    ver_row["cpp_16t"] = ver_row["cpp_1t"]
    if have_stone_bin:
        ver_row["stone_1t"] = bench_cold_ms([str(stone_kicad_bin), "--version"], warmups=args.warmups, runs=args.runs)
        ver_row["stone_16t"] = ver_row["stone_1t"]
    if have_stone_nogc:
        ver_row["stone_nogc_16t"] = bench_cold_ms([str(stone_kicad_nogc_bin), "--version"], warmups=args.warmups, runs=args.runs)
    if kicad_cli_path:
        ver_row["kicad_cli"] = bench_cold_ms([kicad_cli_path, "--version"], warmups=args.warmups, runs=args.runs)
        r_kv = run_cmd([kicad_cli_path, "--version"])
        report["external_engines"]["kicad_cli"]["version"] = (r_kv.stdout or r_kv.stderr).strip().splitlines()[-1] if (r_kv.stdout or r_kv.stderr).strip() else "unknown"
    else:
        ver_row["kicad_cli"] = {"ok": False, "status": "not installed on host"}
    if kicad_blood_path:
        ver_row["kicad_blood"] = bench_cold_ms([kicad_blood_path, "--version"], warmups=args.warmups, runs=args.runs)
        r_bv = run_cmd([kicad_blood_path, "--version"])
        report["external_engines"]["kicad_blood"]["version"] = (r_bv.stdout or r_bv.stderr).strip().splitlines()[0] if (r_bv.stdout or r_bv.stderr).strip() else "unknown"
    else:
        ver_row["kicad_blood"] = {"ok": False, "status": "not installed on host"}
    report["dim1_cold_cli_ms"]["version_startup"] = ver_row

    cold_out = work_dir / "cold_out.json"
    workloads = [
        ("t1_drc", ["pcb", "drc", "--format", "json", "-o", str(cold_out), str(t1_pcb)], True),
        ("t2_drc", ["pcb", "drc", "--format", "json", "-o", str(cold_out), str(t2_pcb)], True),
        ("t3_drc", ["pcb", "drc", "--format", "json", "-o", str(cold_out), str(t3_pcb)], True),
        ("t4_erc", ["sch", "erc", "--format", "json", "-o", str(cold_out), str(t4_sch)], False),
    ]
    ext_kc_counts: Dict[str, Any] = {}
    ext_bl_counts: Dict[str, Any] = {}
    for wl_name, base_args, has_threads in workloads:
        entry: Dict[str, Any] = {}
        if has_threads:
            entry["cpp_1t"] = bench_cold_ms([str(cpp_bin)] + base_args[:2] + ["--threads", "1"] + base_args[2:], warmups=args.warmups, runs=args.runs)
            entry["cpp_16t"] = bench_cold_ms([str(cpp_bin)] + base_args[:2] + ["--threads", "16"] + base_args[2:], warmups=args.warmups, runs=args.runs)
        else:
            entry["cpp_1t"] = bench_cold_ms([str(cpp_bin)] + base_args, warmups=args.warmups, runs=args.runs)
            entry["cpp_16t"] = entry["cpp_1t"]

        if have_stone_bin:
            if has_threads:
                entry["stone_1t"] = bench_cold_ms([str(stone_kicad_bin)] + base_args[:2] + ["--threads", "1"] + base_args[2:], warmups=args.warmups, runs=args.runs)
                entry["stone_16t"] = bench_cold_ms([str(stone_kicad_bin)] + base_args[:2] + ["--threads", "16"] + base_args[2:], warmups=args.warmups, runs=args.runs)
            else:
                entry["stone_1t"] = bench_cold_ms([str(stone_kicad_bin)] + base_args, warmups=args.warmups, runs=args.runs)
                entry["stone_16t"] = entry["stone_1t"]

        if have_stone_nogc:
            if has_threads:
                entry["stone_nogc_16t"] = bench_cold_ms([str(stone_kicad_nogc_bin)] + base_args[:2] + ["--threads", "16"] + base_args[2:], warmups=args.warmups, runs=args.runs)
            else:
                entry["stone_nogc_16t"] = bench_cold_ms([str(stone_kicad_nogc_bin)] + base_args, warmups=args.warmups, runs=args.runs)

        if kicad_cli_path:
            kc_runs = min(args.runs, 5) if wl_name == "t3_drc" else args.runs
            kc_warm = 1 if wl_name == "t3_drc" else args.warmups
            entry["kicad_cli"] = bench_cold_ms([kicad_cli_path] + base_args, warmups=kc_warm, runs=kc_runs)
            if entry["kicad_cli"].get("ok") and cold_out.exists():
                tot, by_rule, err = parse_violations_report(cold_out)
                ext_kc_counts[wl_name] = {"total": tot, "by_rule": by_rule, "err": err}
        else:
            entry["kicad_cli"] = {"ok": False, "status": "not installed on host"}

        if kicad_blood_path:
            entry["kicad_blood"] = bench_cold_ms([kicad_blood_path] + base_args, warmups=args.warmups, runs=args.runs)
            if entry["kicad_blood"].get("ok") and cold_out.exists():
                tot, by_rule, err = parse_violations_report(cold_out)
                ext_bl_counts[wl_name] = {"total": tot, "by_rule": by_rule, "err": err}
        else:
            entry["kicad_blood"] = {"ok": False, "status": "not installed on host"}

        report["dim1_cold_cli_ms"][wl_name] = entry
    if ext_kc_counts:
        report["external_engines"]["kicad_cli"]["corpus_counts"] = ext_kc_counts
    if ext_bl_counts:
        report["external_engines"]["kicad_blood"]["corpus_counts"] = ext_bl_counts

    # ------------------------------------------------------------------------
    # 4. Dimension 2 — Warm Engine Throughput & Exports
    # ------------------------------------------------------------------------
    print("[4/7] Running Dimension 2: Warm Engine Throughput (Parse MB/s, 1T/16T DRC, Exports) ...")

    def run_warm(binary: Path, threads: int) -> Dict[str, Any]:
        r = run_cmd([str(binary), "bench-warm", str(t3_pcb), "5", "--threads", str(threads)], timeout=180.0)
        if r.returncode != 0:
            return {"ok": False, "error": (r.stderr or r.stdout).strip()[:300]}
        parsed = parse_kv_or_json(r.stdout)
        parsed["ok"] = True
        return parsed

    report["dim2_warm_throughput"]["cpp_t3_1t"] = run_warm(cpp_bin, 1)
    report["dim2_warm_throughput"]["cpp_t3_16t"] = run_warm(cpp_bin, 16)
    if have_stone_bin:
        report["dim2_warm_throughput"]["stone_t3_1t"] = run_warm(stone_kicad_bin, 1)
        report["dim2_warm_throughput"]["stone_t3_16t"] = run_warm(stone_kicad_bin, 16)
    if have_stone_nogc:
        report["dim2_warm_throughput"]["stone_nogc_t3_1t"] = run_warm(stone_kicad_nogc_bin, 1)
        report["dim2_warm_throughput"]["stone_nogc_t3_16t"] = run_warm(stone_kicad_nogc_bin, 16)

    # Export throughput on T2 (15,000 segments)
    exp_dir = work_dir / "exp_bench"
    exp_dir.mkdir(parents=True, exist_ok=True)
    (exp_dir / "gerbers").mkdir(parents=True, exist_ok=True)
    (exp_dir / "kc_gerbers").mkdir(parents=True, exist_ok=True)
    (exp_dir / "bl_gerbers").mkdir(parents=True, exist_ok=True)
    (exp_dir / "kc_drill").mkdir(parents=True, exist_ok=True)
    (exp_dir / "bl_drill").mkdir(parents=True, exist_ok=True)
    for exp_key, exp_args, ext_kc_args, ext_bl_args in (
        (
            "t2_gerbers",
            ["pcb", "export", "gerbers", "-o", str(exp_dir / "gerbers"), str(t2_pcb)],
            ["pcb", "export", "gerbers", "-o", str(exp_dir / "kc_gerbers"), str(t2_pcb)],
            ["pcb", "export", "gerbers", "-o", str(exp_dir / "bl_gerbers"), str(t2_pcb)],
        ),
        (
            "t2_drill",
            ["pcb", "export", "drill", "-o", str(exp_dir / "t2.drl"), str(t2_pcb)],
            ["pcb", "export", "drill", "-o", str(exp_dir / "kc_drill") + "/", str(t2_pcb)],
            ["pcb", "export", "drill", "-o", str(exp_dir / "bl_drill") + "/", str(t2_pcb)],
        ),
        (
            "t2_svg",
            ["pcb", "export", "svg", "-o", str(exp_dir / "t2.svg"), str(t2_pcb)],
            ["pcb", "export", "svg", "--layers", "F.Cu,B.Cu,Edge.Cuts", "-o", str(exp_dir / "kc_t2.svg"), str(t2_pcb)],
            ["pcb", "export", "svg", "--layers", "F.Cu,B.Cu,Edge.Cuts", "-o", str(exp_dir / "bl_t2.svg"), str(t2_pcb)],
        ),
    ):
        ex_row: Dict[str, Any] = {
            "cpp": bench_cold_ms([str(cpp_bin)] + exp_args, warmups=1, runs=5)
        }
        if have_stone_bin:
            ex_row["stone"] = bench_cold_ms([str(stone_kicad_bin)] + exp_args, warmups=1, runs=5)
        if have_stone_nogc:
            ex_row["stone_nogc"] = bench_cold_ms([str(stone_kicad_nogc_bin)] + exp_args, warmups=1, runs=5)
        if kicad_cli_path:
            ex_row["kicad_cli"] = bench_cold_ms([kicad_cli_path] + ext_kc_args, warmups=1, runs=5)
        if kicad_blood_path:
            ex_row["kicad_blood"] = bench_cold_ms([kicad_blood_path] + ext_bl_args, warmups=1, runs=5)
        report["dim2_warm_throughput"]["exports"][exp_key] = ex_row

    # ------------------------------------------------------------------------
    # 5. Dimension 3 — Interactive Tail Latency (1,000 Edits: CLI + FFI Host)
    # ------------------------------------------------------------------------
    print("[5/7] Running Dimension 3: Interactive Tail Latency (1,000 Edits CLI + FFI dlopen) ...")

    def run_edits_cli(binary: Path, board: Path, n_edits: int = 1000) -> Dict[str, Any]:
        r = run_cmd([str(binary), "bench-edits", str(board), str(n_edits)], timeout=180.0)
        if r.returncode != 0:
            return {"ok": False, "error": (r.stderr or r.stdout).strip()[:300]}
        parsed = parse_kv_or_json(r.stdout)
        parsed["ok"] = True
        return parsed

    report["dim3_interactive_tail_us"]["cpp_cli_t3"] = run_edits_cli(cpp_bin, t3_pcb, 1000)
    if have_stone_bin:
        report["dim3_interactive_tail_us"]["stone_cli_t3"] = run_edits_cli(stone_kicad_bin, t3_pcb, 1000)
    if have_stone_nogc:
        report["dim3_interactive_tail_us"]["stone_nogc_cli_t3"] = run_edits_cli(stone_kicad_nogc_bin, t3_pcb, 1000)
    if have_stone_so and ffi_host_bin.exists():
        r_ffi = run_cmd([str(ffi_host_bin), str(stone_so_path), "2000", "1000"], timeout=120.0)
        if r_ffi.returncode == 0:
            ffi_parsed = parse_ffi_bench_output(r_ffi.stdout)
            ffi_parsed["ok"] = True
            report["dim3_interactive_tail_us"]["stone_ffi_host"] = ffi_parsed
        else:
            report["dim3_interactive_tail_us"]["stone_ffi_host"] = {
                "ok": False,
                "error": (r_ffi.stderr or r_ffi.stdout).strip()[:300],
            }

    # ------------------------------------------------------------------------
    # 6. Dimensions 4 & 5 — Peak Memory RSS (T3) & Artifact Footprint
    # ------------------------------------------------------------------------
    print("[6/7] Measuring Dimensions 4 & 5: T3 Peak Memory RSS & Artifact Footprint ...")
    rss_out = work_dir / "rss_out.json"
    report["dim4_peak_rss_mb"]["cpp_1t"] = measure_peak_rss_mb([str(cpp_bin), "pcb", "drc", "--format", "json", "--threads", "1", "-o", str(rss_out), str(t3_pcb)])
    report["dim4_peak_rss_mb"]["cpp_16t"] = measure_peak_rss_mb([str(cpp_bin), "pcb", "drc", "--format", "json", "--threads", "16", "-o", str(rss_out), str(t3_pcb)])
    if have_stone_bin:
        report["dim4_peak_rss_mb"]["stone_1t"] = measure_peak_rss_mb([str(stone_kicad_bin), "pcb", "drc", "--format", "json", "--threads", "1", "-o", str(rss_out), str(t3_pcb)])
        report["dim4_peak_rss_mb"]["stone_16t"] = measure_peak_rss_mb([str(stone_kicad_bin), "pcb", "drc", "--format", "json", "--threads", "16", "-o", str(rss_out), str(t3_pcb)])
    if have_stone_nogc:
        report["dim4_peak_rss_mb"]["stone_nogc_1t"] = measure_peak_rss_mb([str(stone_kicad_nogc_bin), "pcb", "drc", "--format", "json", "--threads", "1", "-o", str(rss_out), str(t3_pcb)])
        report["dim4_peak_rss_mb"]["stone_nogc_16t"] = measure_peak_rss_mb([str(stone_kicad_nogc_bin), "pcb", "drc", "--format", "json", "--threads", "16", "-o", str(rss_out), str(t3_pcb)])
    if kicad_cli_path:
        # If kicad-cli is launched through a Flatpak wrapper script, measure the real
        # inside-sandbox kicad-cli child process RSS via resource.getrusage(RUSAGE_CHILDREN).
        kc_txt = ""
        try:
            kc_txt = Path(kicad_cli_path).read_text(encoding="utf-8", errors="ignore")[:512]
        except Exception:
            pass
        if "flatpak run" in kc_txt and "org.kicad.KiCad" in kc_txt:
            py_probe = (
                "import subprocess, resource, json; "
                f"r = subprocess.run(['kicad-cli','pcb','drc','--format','json','-o',{str(rss_out)!r},{str(t3_pcb)!r}], "
                "stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); "
                "kb = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss; "
                "print(json.dumps({'ok': r.returncode in (0, 5), 'rss_kb': kb, 'rss_mb': round(kb/1024.0, 2), 'method': 'flatpak_rusage_children'}))"
            )
            r_fp = run_cmd(["flatpak", "run", "--filesystem=host", "--command=python3", "org.kicad.KiCad", "-c", py_probe], timeout=180.0)
            parsed_fp = parse_kv_or_json(r_fp.stdout)
            report["dim4_peak_rss_mb"]["kicad_cli"] = (
                parsed_fp if parsed_fp.get("ok") else measure_peak_rss_mb([kicad_cli_path, "pcb", "drc", "--format", "json", "-o", str(rss_out), str(t3_pcb)])
            )
        else:
            report["dim4_peak_rss_mb"]["kicad_cli"] = measure_peak_rss_mb([kicad_cli_path, "pcb", "drc", "--format", "json", "-o", str(rss_out), str(t3_pcb)])
    if kicad_blood_path:
        report["dim4_peak_rss_mb"]["kicad_blood"] = measure_peak_rss_mb([kicad_blood_path, "pcb", "drc", "--format", "json", "-o", str(rss_out), str(t3_pcb)])

    report["dim5_artifacts"]["cpp_kicad_ref"] = inspect_artifact(cpp_bin, work_dir)
    if have_stone_bin:
        report["dim5_artifacts"]["stone_kicad"] = inspect_artifact(stone_kicad_bin, work_dir)
    if have_stone_nogc:
        report["dim5_artifacts"]["stone_kicad_nogc"] = inspect_artifact(stone_kicad_nogc_bin, work_dir)
    if have_stone_so:
        report["dim5_artifacts"]["libstone_kicad_so"] = inspect_artifact(stone_so_path, work_dir)
    if kicad_blood_path and Path(kicad_blood_path).is_file():
        report["dim5_artifacts"]["kicad_blood"] = inspect_artifact(Path(kicad_blood_path), work_dir)
        sib_so = Path(kicad_blood_path).resolve().parent / "libkicad_blood.so"
        if sib_so.is_file():
            report["dim5_artifacts"]["libkicad_blood_so"] = inspect_artifact(sib_so, work_dir)

    # ------------------------------------------------------------------------
    # 7. Dimension 7 — Formal Safety & Fuzzing Ledger
    # ------------------------------------------------------------------------
    print("[7/7] Measuring Dimension 7: Formal Proofs, @sanctuary, verify --all, 100 Fuzz Boards ...")
    report["dim7_formal_safety"]["sanctuary"] = count_sanctuary_functions(port_dir / "src")

    if stone_bin.exists() and main_entry.exists():
        r_prove = run_cmd([str(stone_bin), "--json", "check", "--prove", "--no-cache", str(main_entry)])
        if r_prove.returncode == 0:
            pj = parse_kv_or_json(r_prove.stdout)
            proof_obj = pj.get("proof", {})
            report["dim7_formal_safety"]["demonstratio"] = {
                "ok": True,
                "proven": proof_obj.get("proven", 0),
                "guarded": proof_obj.get("guarded", 0),
                "disproven": proof_obj.get("disproven", 0),
                "elidable_checks": proof_obj.get("elidable_checks", 0),
                "elapsed_ms": pj.get("elapsed_ms", 0.0),
            }
        else:
            report["dim7_formal_safety"]["demonstratio"] = {
                "ok": False,
                "error": (r_prove.stderr or r_prove.stdout).strip()[:300],
            }

        r_ver = run_cmd([str(stone_bin), "--json", "verify", "--all", str(main_entry)])
        if r_ver.returncode == 0:
            vj = parse_kv_or_json(r_ver.stdout)
            verifs = vj.get("verifications", [])
            total_states = sum(int(v.get("states_explored", 0)) for v in verifs)
            report["dim7_formal_safety"]["verify_bfs"] = {
                "ok": vj.get("ok", False),
                "passed": vj.get("passed", 0),
                "violated": vj.get("violated", 0),
                "inconclusive": vj.get("inconclusive", 0),
                "total_states_explored": total_states,
                "models": [
                    {"name": v.get("name"), "passed": v.get("passed"), "states": v.get("states_explored")}
                    for v in verifs
                ],
            }
        else:
            report["dim7_formal_safety"]["verify_bfs"] = {
                "ok": False,
                "error": (r_ver.stderr or r_ver.stdout).strip()[:300],
            }

    expected_fuzz = int(manifest.get("fuzz_malformed", {}).get("count", 100))
    report["dim7_formal_safety"]["fuzz_cpp"] = run_fuzz_suite(cpp_bin, fuzz_dir, expected_count=expected_fuzz)
    if have_stone_bin:
        report["dim7_formal_safety"]["fuzz_stone"] = run_fuzz_suite(
            stone_kicad_bin, fuzz_dir, expected_count=expected_fuzz
        )
    else:
        report["dim7_formal_safety"]["fuzz_stone"] = {
            "expected": expected_fuzz,
            "total": 0,
            "survived": 0,
            "crashes": 0,
            "timeouts": 0,
            "pass": False,
        }

    # Add fuzz survival into oracle parity summary too
    fc = report["dim7_formal_safety"]["fuzz_cpp"]
    checks["fuzz_100_cpp"] = {
        "pass": fc["pass"],
        "detail": f"{fc['survived']}/{fc['total']} (expected {expected_fuzz}) survived, {fc['crashes']} crashes/bad-rc, {fc['timeouts']} timeouts",
    }
    fs = report["dim7_formal_safety"]["fuzz_stone"]
    checks["fuzz_100_stone"] = {
        "pass": have_stone_bin and fs["pass"],
        "detail": (
            f"{fs['survived']}/{fs['total']} (expected {expected_fuzz}) survived, {fs['crashes']} crashes/bad-rc, {fs['timeouts']} timeouts"
            if have_stone_bin
            else "FAIL: stone-kicad binary unavailable"
        ),
    }
    report["oracle_parity"]["all_passed"] = bool(have_stone_bin and checks and all(c["pass"] for c in checks.values()))

    # ------------------------------------------------------------------------
    # Emit JSON + Markdown Summary
    # ------------------------------------------------------------------------
    out_json = Path(args.out).resolve()
    out_json.parent.mkdir(parents=True, exist_ok=True)
    out_json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    md = render_markdown_summary(report)
    if args.markdown_out:
        md_path = Path(args.markdown_out).resolve()
        md_path.parent.mkdir(parents=True, exist_ok=True)
        md_path.write_text(md, encoding="utf-8")

    print("\n" + md)
    print(f"Wrote full benchmark JSON to: {out_json}")
    return 0 if report["oracle_parity"]["all_passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
