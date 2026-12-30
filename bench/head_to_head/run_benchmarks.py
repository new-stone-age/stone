#!/usr/bin/env python3
"""
Stone Language — Magnum Opus #3: Reproducible Head-to-Head Systems Benchmark Suite

Pits Stone native `-O3` binaries (with Demonstratio static proof check elision)
directly against real system tools (`grep`, `rg`, `jq`, `python3`, `node`,
`gcc -O3 -march=native` C, `clang -O3 -march=native` C, and `python3 sqlite3`)
on the exact same workloads, verifying 100% identical outputs across every rival.

Outputs:
  - bench/head_to_head/results.json
  - bench/head_to_head/RESULTS.md
"""

from __future__ import annotations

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
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_ROOT = SCRIPT_DIR.parent.parent
STONE_BIN = Path(os.environ.get("STONE_BIN", str(REPO_ROOT / "bootstrap" / "bin" / "stone")))
if not STONE_BIN.exists():
    STONE_BIN = REPO_ROOT / "bootstrap" / "bin" / "stonec"

WARMUP_RUNS = 1
TIMED_RUNS = 5
SEARCH_PATTERN = "CATHEDRAL_FAULT"
TARGET_CORPUS_BYTES = 15 * 1024 * 1024  # 15 MB
JSON_RECORDS = 30_000
SIEVE_LIMIT = 1_000_000
MAT_N = 96
FIB_N = 36
KV_COUNT = 50_000


def get_cmd_version(cmd: List[str]) -> Optional[str]:
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=5)
        out = (p.stdout or p.stderr).strip()
        return out.splitlines()[0].strip() if out else "unknown"
    except Exception:
        return None


def detect_rivals() -> Dict[str, Dict[str, Any]]:
    specs = {
        "stone": ([str(STONE_BIN), "--version"], str(STONE_BIN) if STONE_BIN.exists() else None),
        "grep": (["grep", "--version"], shutil.which("grep")),
        "rg": (["rg", "--version"], shutil.which("rg")),
        "jq": (["jq", "--version"], shutil.which("jq")),
        "python3": ([sys.executable, "--version"], sys.executable),
        "node": (["node", "--version"], shutil.which("node")),
        "gcc": (["gcc", "--version"], shutil.which("gcc")),
        "clang": (["clang", "--version"], shutil.which("clang")),
        "sqlite3": (["sqlite3", "--version"], shutil.which("sqlite3")),
    }
    found: Dict[str, Dict[str, Any]] = {}
    for name, (vcmd, path) in specs.items():
        if path:
            found[name] = {
                "installed": True,
                "path": path,
                "version": get_cmd_version(vcmd) or "installed",
            }
        else:
            found[name] = {
                "installed": False,
                "path": None,
                "version": None,
            }
    return found


def collect_system_info() -> Dict[str, Any]:
    cpu_model = platform.processor() or "unknown"
    try:
        with open("/proc/cpuinfo", "r", encoding="utf-8") as f:
            for line in f:
                if line.startswith("model name"):
                    cpu_model = line.split(":", 1)[1].strip()
                    break
    except Exception:
        pass

    mem_gb = None
    try:
        with open("/proc/meminfo", "r", encoding="utf-8") as f:
            for line in f:
                if line.startswith("MemTotal:"):
                    kb = int(line.split()[1])
                    mem_gb = round(kb / (1024.0 * 1024.0), 1)
                    break
    except Exception:
        pass

    return {
        "os": f"{platform.system()} {platform.release()}",
        "arch": platform.machine(),
        "cpu_model": cpu_model,
        "cpu_cores": os.cpu_count() or 1,
        "ram_gb": mem_gb,
        "timestamp_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    }


def run_timed_direct(
    cmd: List[str],
    env_extra: Optional[Dict[str, str]] = None,
    timeout: int = 120,
) -> Tuple[int, str, str, float]:
    """Runs command directly (no wrapper overhead) and returns (rc, stdout, stderr, wall_ms)."""
    env = os.environ.copy()
    if env_extra:
        env.update(env_extra)
    t0 = time.perf_counter()
    p = subprocess.run(cmd, capture_output=True, text=True, env=env, timeout=timeout)
    wall_ms = (time.perf_counter() - t0) * 1000.0
    return p.returncode, p.stdout.strip(), p.stderr.strip(), wall_ms


def measure_rss_and_mem(
    cmd: List[str],
    tmpdir: Path,
    env_extra: Optional[Dict[str, str]] = None,
    timeout: int = 120,
) -> Tuple[int, str, str, float]:
    """
    Measures true per-process Peak RSS in MB using `/usr/bin/time -f "%M" -o <file>`
    (avoiding Linux fork() parent-RSS inheritance), falling back to wait4 if unavailable.
    """
    env = os.environ.copy()
    if env_extra:
        env.update(env_extra)
    gnu_time = shutil.which("/usr/bin/time") or ("/usr/bin/time" if Path("/usr/bin/time").exists() else None)
    if gnu_time:
        rss_file = tmpdir / f"rss_{os.getpid()}_{time.perf_counter_ns()}.txt"
        try:
            p = subprocess.run(
                [gnu_time, "-f", "%M", "-o", str(rss_file), *cmd],
                capture_output=True,
                text=True,
                env=env,
                timeout=timeout,
            )
            kb = 0
            if rss_file.exists():
                for line in rss_file.read_text(encoding="utf-8").splitlines():
                    line = line.strip()
                    if line.isdigit():
                        kb = int(line)
            return p.returncode, p.stdout.strip(), p.stderr.strip(), kb / 1024.0
        finally:
            rss_file.unlink(missing_ok=True)
    # Fallback: direct wait4
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
    out_b, err_b = proc.communicate(timeout=timeout)
    return proc.returncode or 0, out_b.decode("utf-8", "replace").strip(), err_b.decode("utf-8", "replace").strip(), 0.0


def parse_stone_mem_stats(stderr: str) -> Optional[Dict[str, int]]:
    m = re.search(
        r"stone_mem:\s+det_drops=(\d+)\s+gc_sweeps=(\d+)\s+peak_live_bytes=(\d+)",
        stderr,
    )
    if not m:
        return None
    return {
        "det_drops": int(m.group(1)),
        "gc_sweeps": int(m.group(2)),
        "peak_live_bytes": int(m.group(3)),
    }


def compile_stone_program(stone_file: Path, out_bin: Path) -> Dict[str, Any]:
    # 1. Verify `stone check --prove`
    chk_p = subprocess.run(
        [str(STONE_BIN), "--json", "check", "--no-cache", "--prove", str(stone_file)],
        cwd=str(REPO_ROOT),
        capture_output=True,
        text=True,
        timeout=60,
    )
    if chk_p.returncode != 0:
        raise RuntimeError(f"stone check --prove failed on {stone_file}:\n{chk_p.stdout}\n{chk_p.stderr}")
    chk_json = json.loads(chk_p.stdout)

    # 2. Verify `stone test`
    tst_p = subprocess.run(
        [str(STONE_BIN), "test", str(stone_file)],
        cwd=str(REPO_ROOT),
        capture_output=True,
        text=True,
        timeout=60,
    )
    if tst_p.returncode != 0:
        raise RuntimeError(f"stone test failed on {stone_file}:\n{tst_p.stdout}\n{tst_p.stderr}")

    # 3. Compile native release binary with `stone --json build --release`
    t0 = time.perf_counter()
    bld_p = subprocess.run(
        [str(STONE_BIN), "--json", "build", "--release", str(stone_file), "-o", str(out_bin)],
        cwd=str(REPO_ROOT),
        capture_output=True,
        text=True,
        timeout=120,
    )
    wall_compile_ms = (time.perf_counter() - t0) * 1000.0
    if bld_p.returncode != 0:
        raise RuntimeError(f"stone build --release failed on {stone_file}:\n{bld_p.stdout}\n{bld_p.stderr}")
    bld_json = json.loads(bld_p.stdout)

    proof_info = chk_json.get("proof", chk_json.get("proofs", {}))
    bin_bytes = int(bld_json.get("bytes", out_bin.stat().st_size))
    stripped_bytes = bin_bytes
    strip_tool = shutil.which("strip")
    if strip_tool:
        stripped_copy = out_bin.with_name(out_bin.name + ".stripped")
        try:
            shutil.copy2(out_bin, stripped_copy)
            sp = subprocess.run([strip_tool, str(stripped_copy)], capture_output=True, text=True, timeout=30)
            if sp.returncode == 0 and stripped_copy.exists():
                stripped_bytes = stripped_copy.stat().st_size
        finally:
            stripped_copy.unlink(missing_ok=True)

    elided = int(bld_json.get("elided_checks", proof_info.get("elidable_checks", 0)))
    guarded = int(proof_info.get("guarded", proof_info.get("runtime_guarded", 0)))
    total_checks = int(bld_json.get("total_checks", elided + guarded))
    return {
        "source": stone_file.name,
        "binary_bytes": bin_bytes,
        "binary_kb": round(bin_bytes / 1024.0, 1),
        "stripped_bytes": stripped_bytes,
        "stripped_kb": round(stripped_bytes / 1024.0, 1),
        "compile_ms": round(float(bld_json.get("elapsed_ms", wall_compile_ms)), 1),
        "elided_checks": elided,
        "total_checks": total_checks,
        "static_proofs_proven": int(proof_info.get("proven", 0)),
        "static_proofs_guarded": guarded,
        "static_proofs_disproven": int(proof_info.get("disproven", 0)),
    }


def generate_text_corpus(path: Path) -> Dict[str, Any]:
    """Generates a deterministic >=15 MB realistic structured server log corpus."""
    services = ["gateway", "ledger", "authsvc", "indexer", "storage", "planner", "metrics", "router"]
    levels = ["INFO", "INFO", "INFO", "DEBUG", "WARN", "INFO", "INFO", "INFO"]
    chunks: List[str] = []
    total_bytes = 0
    line_num = 0
    expected_matches = 0

    while total_bytes < TARGET_CORPUS_BYTES:
        svc = services[line_num % len(services)]
        lvl = levels[line_num % len(levels)]
        req_id = 1000000 + line_num
        latency = (line_num * 17 + 31) % 450
        if line_num % 19 == 7:
            # ~5.26% matching lines; every 10th match repeats the token twice on the same line
            if line_num % 190 == 7:
                line = (
                    f"2026-12-24T12:{(line_num // 60) % 60:02d}:{line_num % 60:02d}Z "
                    f"ERROR {svc} req={req_id} {SEARCH_PATTERN} retry={SEARCH_PATTERN} lat={latency}ms\n"
                )
            else:
                line = (
                    f"2026-12-24T12:{(line_num // 60) % 60:02d}:{line_num % 60:02d}Z "
                    f"ERROR {svc} req={req_id} code=503 msg={SEARCH_PATTERN} lat={latency}ms\n"
                )
            expected_matches += 1
        else:
            line = (
                f"2026-12-24T12:{(line_num // 60) % 60:02d}:{line_num % 60:02d}Z "
                f"{lvl} {svc} req={req_id} status=200 bytes={(line_num * 97) % 8192} lat={latency}ms\n"
            )
        chunks.append(line)
        total_bytes += len(line)
        line_num += 1

    path.write_text("".join(chunks), encoding="utf-8")
    actual_bytes = path.stat().st_size
    return {
        "bytes": actual_bytes,
        "mb": round(actual_bytes / (1024.0 * 1024.0), 2),
        "lines": line_num,
        "expected_matches": expected_matches,
    }


def generate_jsonl_corpus(path: Path) -> Dict[str, Any]:
    """Generates 30,000 deterministic JSON-lines telemetry/order records."""
    regions = ["eu-west", "us-east", "us-west", "ap-south"]
    lines: List[str] = []
    for i in range(JSON_RECORDS):
        rec_id = 100001 + i
        region = regions[i % 4]
        category = (i * 7 + 3) % 12
        # Include occasional negative adjustments to exercise signed integer parsing
        raw_amount = ((i * 53 + 101) % 9500) - (500 if i % 23 == 0 else 0)
        fee = (i * 19 + 5) % 250
        active = "true" if (i % 3 != 0) else "false"
        if i % 5 == 0:
            # Reordered keys + escaped quote in tag to prove genuine JSON parsing
            line = (
                f'{{"tag":"cathedral-\\"v1\\"-{rec_id}","active":{active},"fee":{fee},'
                f'"amount":{raw_amount},"category":{category},"region":"{region}","id":{rec_id}}}\n'
            )
        else:
            line = (
                f'{{"id":{rec_id},"region":"{region}","category":{category},'
                f'"amount":{raw_amount},"fee":{fee},"active":{active},"tag":"order-{rec_id}"}}\n'
            )
        lines.append(line)

    path.write_text("".join(lines), encoding="utf-8")
    actual_bytes = path.stat().st_size
    return {
        "records": JSON_RECORDS,
        "bytes": actual_bytes,
        "mb": round(actual_bytes / (1024.0 * 1024.0), 2),
    }


def write_rival_programs(tmpdir: Path, rivals: Dict[str, Dict[str, Any]]) -> Dict[str, Path]:
    paths: Dict[str, Path] = {}

    # --- Benchmark 1 Rivals: Search ---
    py_search = tmpdir / "py_search.py"
    py_search.write_text(
        """import sys
pat = sys.argv[1].encode("utf-8")
path = sys.argv[2]
count = 0
with open(path, "rb") as f:
    for line in f:
        if pat in line:
            count += 1
print(count)
""",
        encoding="utf-8",
    )
    paths["py_search"] = py_search

    node_search = tmpdir / "node_search.js"
    node_search.write_text(
        """const fs = require("fs");
const pat = process.argv[2];
const path = process.argv[3];
const data = fs.readFileSync(path, "utf8");
const lines = data.split("\\n");
let count = 0;
for (let i = 0; i < lines.length; i++) {
  if (lines[i].indexOf(pat) !== -1) count++;
}
console.log(count);
""",
        encoding="utf-8",
    )
    paths["node_search"] = node_search

    # --- Benchmark 2 Rivals: JSON-Lines ---
    py_json = tmpdir / "py_json.py"
    py_json.write_text(
        """import json, sys
path = sys.argv[1]
records = 0
active = 0
net_sum = 0
eu_sum = 0
checksum = 0
with open(path, "r", encoding="utf-8") as f:
    for line in f:
        line = line.strip()
        if not line:
            continue
        obj = json.loads(line)
        records += 1
        if obj.get("active"):
            active += 1
            amt = obj["amount"]
            net = amt - obj["fee"]
            net_sum += net
            if obj.get("region") == "eu-west":
                eu_sum += net
            checksum += (obj["id"] % 997) + (obj["category"] + 1) * amt
print(f"records={records} active={active} net_sum={net_sum} eu_sum={eu_sum} checksum={checksum}")
""",
        encoding="utf-8",
    )
    paths["py_json"] = py_json

    node_json = tmpdir / "node_json.js"
    node_json.write_text(
        """const fs = require("fs");
const lines = fs.readFileSync(process.argv[2], "utf8").split("\\n");
let records = 0, active = 0, netSum = 0, euSum = 0, checksum = 0;
for (let i = 0; i < lines.length; i++) {
  const s = lines[i].trim();
  if (!s) continue;
  const obj = JSON.parse(s);
  records++;
  if (obj.active) {
    active++;
    const amt = obj.amount;
    const net = amt - obj.fee;
    netSum += net;
    if (obj.region === "eu-west") euSum += net;
    checksum += (obj.id % 997) + (obj.category + 1) * amt;
  }
}
console.log(`records=${records} active=${active} net_sum=${netSum} eu_sum=${euSum} checksum=${checksum}`);
""",
        encoding="utf-8",
    )
    paths["node_json"] = node_json

    jq_filter = tmpdir / "agg.jq"
    jq_filter.write_text(
        """reduce .[] as $o (
  {records: 0, active: 0, net_sum: 0, eu_sum: 0, checksum: 0};
  .records += 1
  | if $o.active then
      ($o.amount - $o.fee) as $net
      | .active += 1
      | .net_sum += $net
      | .eu_sum += (if $o.region == "eu-west" then $net else 0 end)
      | .checksum += (($o.id % 997) + ($o.category + 1) * $o.amount)
    else . end
)
| "records=\\(.records) active=\\(.active) net_sum=\\(.net_sum) eu_sum=\\(.eu_sum) checksum=\\(.checksum)"
""",
        encoding="utf-8",
    )
    paths["jq_filter"] = jq_filter

    # --- Benchmark 3 Rivals: Compute (C -O3 -march=native, Node V8, Python3) ---
    c_compute_src = tmpdir / "c_compute.c"
    c_compute_src.write_text(
        """#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void sieve_primes(int64_t limit, int64_t *out_count, int64_t *out_sum) {
    int64_t clen = limit + 1;
    uint8_t *comp = (uint8_t *)calloc((size_t)clen, 1);
    comp[0] = 1;
    comp[1] = 1;
    for (int64_t p = 2; p * p < clen; p++) {
        if (comp[p] == 0) {
            for (int64_t j = p * p; j < clen; j += p) {
                comp[j] = 1;
            }
        }
    }
    int64_t count = 0, sum = 0;
    for (int64_t k = 2; k < clen; k++) {
        if (comp[k] == 0) {
            count++;
            sum += k;
        }
    }
    free(comp);
    *out_count = count;
    *out_sum = sum;
}

static int64_t dense_matmul_checksum(int64_t n) {
    int64_t total = n * n;
    int64_t *a = (int64_t *)malloc((size_t)total * sizeof(int64_t));
    int64_t *bt = (int64_t *)malloc((size_t)total * sizeof(int64_t));
    for (int64_t i = 0; i < n; i++) {
        for (int64_t j = 0; j < n; j++) {
            a[i * n + j] = (i * 17 + j * 31 + 7) % 97;
            bt[i * n + j] = (j * 13 + i * 29 + 11) % 89;
        }
    }
    int64_t chk = 0;
    for (int64_t row = 0; row < n; row++) {
        int64_t row_a = row * n;
        for (int64_t col = 0; col < n; col++) {
            int64_t row_b = col * n;
            int64_t acc = 0;
            for (int64_t k = 0; k < n; k++) {
                acc += a[row_a + k] * bt[row_b + k];
            }
            int64_t idx = row_a + col;
            chk += acc * ((idx % 7) + 1);
        }
    }
    free(a);
    free(bt);
    return chk;
}

static int64_t fib(int64_t n) {
    if (n <= 1) return n;
    return fib(n - 1) + fib(n - 2);
}

int main(int argc, char **argv) {
    int64_t limit = argc >= 2 ? atoll(argv[1]) : 1000000;
    int64_t mat_n = argc >= 3 ? atoll(argv[2]) : 96;
    int64_t fib_n = argc >= 4 ? atoll(argv[3]) : 36;
    int64_t pcount = 0, psum = 0;
    sieve_primes(limit, &pcount, &psum);
    int64_t mchk = dense_matmul_checksum(mat_n);
    int64_t f = fib(fib_n);
    printf("primes=%lld prime_sum=%lld mat_chk=%lld fib=%lld\\n",
           (long long)pcount, (long long)psum, (long long)mchk, (long long)f);
    return 0;
}
""",
        encoding="utf-8",
    )
    if rivals["gcc"]["installed"]:
        c_compute_bin = tmpdir / "c_compute_gcc"
        p = subprocess.run(
            ["gcc", "-O3", "-march=native", str(c_compute_src), "-o", str(c_compute_bin)],
            capture_output=True,
            text=True,
            timeout=30,
        )
        if p.returncode != 0:
            raise RuntimeError(f"gcc compile failed: {p.stderr}")
        paths["c_compute_gcc"] = c_compute_bin
    if rivals.get("clang", {}).get("installed"):
        c_compute_clang_bin = tmpdir / "c_compute_clang"
        p = subprocess.run(
            ["clang", "-O3", "-march=native", str(c_compute_src), "-o", str(c_compute_clang_bin)],
            capture_output=True,
            text=True,
            timeout=30,
        )
        if p.returncode != 0:
            raise RuntimeError(f"clang compile failed: {p.stderr}")
        paths["c_compute_clang"] = c_compute_clang_bin

    node_compute = tmpdir / "node_compute.js"
    node_compute.write_text(
        """function sievePrimes(limit) {
  const clen = limit + 1;
  const comp = new Uint8Array(clen);
  comp[0] = 1;
  comp[1] = 1;
  for (let p = 2; p * p < clen; p++) {
    if (comp[p] === 0) {
      for (let j = p * p; j < clen; j += p) {
        comp[j] = 1;
      }
    }
  }
  let count = 0, sum = 0;
  for (let k = 2; k < clen; k++) {
    if (comp[k] === 0) {
      count++;
      sum += k;
    }
  }
  return { count, sum };
}

function denseMatmulChecksum(n) {
  const total = n * n;
  const a = new Int32Array(total);
  const bt = new Int32Array(total);
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < n; j++) {
      a[i * n + j] = (i * 17 + j * 31 + 7) % 97;
      bt[i * n + j] = (j * 13 + i * 29 + 11) % 89;
    }
  }
  let chk = 0;
  for (let row = 0; row < n; row++) {
    const rowA = row * n;
    for (let col = 0; col < n; col++) {
      const rowB = col * n;
      let acc = 0;
      for (let k = 0; k < n; k++) {
        acc += a[rowA + k] * bt[rowB + k];
      }
      const idx = rowA + col;
      chk += acc * ((idx % 7) + 1);
    }
  }
  return chk;
}

function fib(n) {
  if (n <= 1) return n;
  return fib(n - 1) + fib(n - 2);
}

const limit = parseInt(process.argv[2] || "1000000", 10);
const matN = parseInt(process.argv[3] || "96", 10);
const fibN = parseInt(process.argv[4] || "36", 10);
const sr = sievePrimes(limit);
const mchk = denseMatmulChecksum(matN);
const f = fib(fibN);
console.log(`primes=${sr.count} prime_sum=${sr.sum} mat_chk=${mchk} fib=${f}`);
""",
        encoding="utf-8",
    )
    paths["node_compute"] = node_compute

    py_compute = tmpdir / "py_compute.py"
    py_compute.write_text(
        """import sys

def sieve_primes(limit):
    clen = limit + 1
    comp = bytearray(clen)
    comp[0] = 1
    comp[1] = 1
    p = 2
    while p * p < clen:
        if comp[p] == 0:
            for j in range(p * p, clen, p):
                comp[j] = 1
        p += 1
    count = 0
    total = 0
    for k in range(2, clen):
        if comp[k] == 0:
            count += 1
            total += k
    return count, total

def dense_matmul_checksum(n):
    a = [(i * 17 + j * 31 + 7) % 97 for i in range(n) for j in range(n)]
    bt = [(j * 13 + i * 29 + 11) % 89 for i in range(n) for j in range(n)]
    chk = 0
    for row in range(n):
        row_a = row * n
        for col in range(n):
            row_b = col * n
            acc = 0
            for k in range(n):
                acc += a[row_a + k] * bt[row_b + k]
            idx = row_a + col
            chk += acc * ((idx % 7) + 1)
    return chk

def fib(n):
    if n <= 1:
        return n
    return fib(n - 1) + fib(n - 2)

limit = int(sys.argv[1]) if len(sys.argv) >= 2 else 1000000
mat_n = int(sys.argv[2]) if len(sys.argv) >= 3 else 96
fib_n = int(sys.argv[3]) if len(sys.argv) >= 4 else 36
pcount, psum = sieve_primes(limit)
mchk = dense_matmul_checksum(mat_n)
f = fib(fib_n)
print(f"primes={pcount} prime_sum={psum} mat_chk={mchk} fib={f}")
""",
        encoding="utf-8",
    )
    paths["py_compute"] = py_compute

    # --- Benchmark 4 Rivals: Keyed Map (python3 dict, python3 sqlite3 :memory:) ---
    py_kv_dict = tmpdir / "py_kv_dict.py"
    py_kv_dict.write_text(
        """import sys
n = int(sys.argv[1]) if len(sys.argv) >= 2 else 50000
store = {}
for i in range(n):
    k = ((i * 104729) ^ 1515870810) + 17
    v = (i * 137 + 19) % 10000
    store[k] = v

total_sum = 0
filtered_count = 0
filtered_sum = 0
for q in range(n):
    idx = (q * 19997 + 13) % n
    k = ((idx * 104729) ^ 1515870810) + 17
    val = store[k]
    total_sum += val
    if val >= 5000 and (val % 3 == 0):
        filtered_count += 1
        filtered_sum += val

print(f"inserted={len(store)} lookups={n} total_sum={total_sum} filtered_count={filtered_count} filtered_sum={filtered_sum}")
""",
        encoding="utf-8",
    )
    paths["py_kv_dict"] = py_kv_dict

    py_kv_sqlite = tmpdir / "py_kv_sqlite.py"
    py_kv_sqlite.write_text(
        """import sqlite3, sys
n = int(sys.argv[1]) if len(sys.argv) >= 2 else 50000
conn = sqlite3.connect(":memory:")
cur = conn.cursor()
cur.execute("CREATE TABLE kv (k INTEGER PRIMARY KEY, v INTEGER NOT NULL)")
rows = [(((i * 104729) ^ 1515870810) + 17, (i * 137 + 19) % 10000) for i in range(n)]
cur.executemany("INSERT INTO kv (k, v) VALUES (?, ?)", rows)
conn.commit()
inserted = cur.execute("SELECT COUNT(*) FROM kv").fetchone()[0]

total_sum = 0
filtered_count = 0
filtered_sum = 0
for q in range(n):
    idx = (q * 19997 + 13) % n
    k = ((idx * 104729) ^ 1515870810) + 17
    val = cur.execute("SELECT v FROM kv WHERE k = ?", (k,)).fetchone()[0]
    total_sum += val
    if val >= 5000 and (val % 3 == 0):
        filtered_count += 1
        filtered_sum += val

conn.close()
print(f"inserted={inserted} lookups={n} total_sum={total_sum} filtered_count={filtered_count} filtered_sum={filtered_sum}")
""",
        encoding="utf-8",
    )
    paths["py_kv_sqlite"] = py_kv_sqlite

    return paths


def benchmark_target(
    label: str,
    cmd: List[str],
    tmpdir: Path,
    is_stone: bool = False,
) -> Dict[str, Any]:
    mem_stats: Optional[Dict[str, int]] = None
    expected_out: Optional[str] = None
    peak_rss_mb: float = 0.0

    # Warmup pass via `/usr/bin/time` (also captures STONE_MEM_STATS=1 + true Peak RSS)
    for _ in range(WARMUP_RUNS):
        env_extra = {"STONE_MEM_STATS": "1"} if is_stone else None
        rc, out, err, rss_mb = measure_rss_and_mem(cmd, tmpdir, env_extra=env_extra)
        if rc != 0:
            raise RuntimeError(f"[{label}] warmup failed (rc={rc}): stdout={out!r} stderr={err!r}")
        expected_out = out
        peak_rss_mb = rss_mb
        if is_stone:
            mem_stats = parse_stone_mem_stats(err)

    # 5 pure timed runs (no wrapper overhead)
    times_ms: List[float] = []
    for run_idx in range(TIMED_RUNS):
        rc, out, err, wall_ms = run_timed_direct(cmd)
        if rc != 0:
            raise RuntimeError(f"[{label}] timed run {run_idx + 1} failed (rc={rc}): {err}")
        if out != expected_out:
            raise RuntimeError(f"[{label}] non-deterministic output: {out!r} != {expected_out!r}")
        times_ms.append(wall_ms)

    result: Dict[str, Any] = {
        "name": label,
        "is_stone": is_stone,
        "output": expected_out,
        "median_ms": round(statistics.median(times_ms), 2),
        "min_ms": round(min(times_ms), 2),
        "max_ms": round(max(times_ms), 2),
        "mean_ms": round(statistics.mean(times_ms), 2),
        "runs_ms": [round(t, 2) for t in times_ms],
        "peak_rss_mb": round(peak_rss_mb, 2),
    }
    if is_stone and mem_stats is not None:
        result["stone_mem_stats"] = mem_stats
    return result


def run_suite() -> Dict[str, Any]:
    rivals = detect_rivals()
    sys_info = collect_system_info()

    if not rivals["stone"]["installed"]:
        raise RuntimeError(f"Stone binary not found at {STONE_BIN}")

    print("=== Stone Head-to-Head Systems Performance Benchmark Suite ===")
    print(f"Host: {sys_info['cpu_model']} ({sys_info['cpu_cores']} cores) | {sys_info['os']} ({sys_info['arch']})")
    installed_list = [k for k, v in rivals.items() if v["installed"]]
    missing_list = [k for k, v in rivals.items() if not v["installed"]]
    print(f"Detected tools: {', '.join(installed_list)}" + (f" (not installed: {', '.join(missing_list)})" if missing_list else ""))
    print()

    tmpdir = Path(tempfile.mkdtemp(prefix="stone_head_to_head_"))
    try:
        # 1. Compile all 4 Stone programs
        stone_programs = {
            "search": SCRIPT_DIR / "stone_search.stone",
            "json": SCRIPT_DIR / "stone_json.stone",
            "compute": SCRIPT_DIR / "stone_compute.stone",
            "kv": SCRIPT_DIR / "stone_kv.stone",
        }
        stone_bins: Dict[str, Path] = {}
        stone_builds: Dict[str, Dict[str, Any]] = {}
        print("[1/3] Compiling & statically proving all 4 Stone programs (`--release` + `--prove` + `test`)...")
        for key, src in stone_programs.items():
            out_bin = tmpdir / f"stone_{key}"
            info = compile_stone_program(src, out_bin)
            stone_bins[key] = out_bin
            stone_builds[key] = info
            print(
                f"  {info['source']:20s} -> {info['binary_kb']:5.1f} KB | "
                f"compile {info['compile_ms']:6.1f} ms | "
                f"Demonstratio: {info['elided_checks']}/{info['total_checks']} checks elided "
                f"({info['static_proofs_proven']} static proofs)"
            )
        print()

        # 2. Generate corpora & rival scripts in /tmp
        print("[2/3] Generating deterministic corpora (15 MB log + 30,000 JSONL) & compiling C rival...")
        corpus_log = tmpdir / "corpus_15mb.log"
        corpus_jsonl = tmpdir / "records_30k.jsonl"
        log_meta = generate_text_corpus(corpus_log)
        jsonl_meta = generate_jsonl_corpus(corpus_jsonl)
        rival_paths = write_rival_programs(tmpdir, rivals)
        print(f"  Text corpus : {log_meta['mb']} MB ({log_meta['lines']:,} lines, {log_meta['expected_matches']:,} matching lines)")
        print(f"  JSONL corpus: {jsonl_meta['mb']} MB ({jsonl_meta['records']:,} records)")
        print()

        # 3. Execute all 4 head-to-head benchmarks
        print(f"[3/3] Running benchmarks ({WARMUP_RUNS} warmup + {TIMED_RUNS} timed runs each)...")
        benchmarks: List[Dict[str, Any]] = []

        # --- Benchmark 1: 15 MB Text Search ---
        b1_targets: List[Tuple[str, List[str], bool]] = [
            ("Stone -O3 (SIMD)", [str(stone_bins["search"]), SEARCH_PATTERN, str(corpus_log)], True),
        ]
        if rivals["grep"]["installed"]:
            b1_targets.append(("GNU grep -c", ["grep", "-c", SEARCH_PATTERN, str(corpus_log)], False))
        if rivals["rg"]["installed"]:
            b1_targets.append(("ripgrep (rg -c)", ["rg", "-c", SEARCH_PATTERN, str(corpus_log)], False))
        b1_targets.append(("Python 3", [sys.executable, str(rival_paths["py_search"]), SEARCH_PATTERN, str(corpus_log)], False))
        if rivals["node"]["installed"]:
            b1_targets.append(("Node.js V8", ["node", str(rival_paths["node_search"]), SEARCH_PATTERN, str(corpus_log)], False))

        benchmarks.append(
            run_benchmark_group(
                bench_id="text_search",
                title="1. Substring & Line-Count Search (15 MB Corpus)",
                workload_desc=f"{log_meta['mb']} MB text log ({log_meta['lines']:,} lines), pattern `{SEARCH_PATTERN}`",
                stone_build=stone_builds["search"],
                targets=b1_targets,
                tmpdir=tmpdir,
                expected_override=str(log_meta["expected_matches"]),
            )
        )

        # --- Benchmark 2: 30,000 JSON-Lines Parse & Aggregate ---
        b2_targets: List[Tuple[str, List[str], bool]] = [
            ("Stone -O3 (Streaming)", [str(stone_bins["json"]), str(corpus_jsonl)], True),
        ]
        if rivals["node"]["installed"]:
            b2_targets.append(("Node.js JSON.parse", ["node", str(rival_paths["node_json"]), str(corpus_jsonl)], False))
        b2_targets.append(("Python 3 json", [sys.executable, str(rival_paths["py_json"]), str(corpus_jsonl)], False))
        if rivals["jq"]["installed"]:
            b2_targets.append(("jq -r -s", ["jq", "-r", "-s", "-f", str(rival_paths["jq_filter"]), str(corpus_jsonl)], False))

        benchmarks.append(
            run_benchmark_group(
                bench_id="json_aggregate",
                title="2. Structured JSON-Lines Parse & Aggregation (30,000 Records)",
                workload_desc=f"{jsonl_meta['records']:,} JSONL records ({jsonl_meta['mb']} MB), 5-field filtered aggregation",
                stone_build=stone_builds["json"],
                targets=b2_targets,
                tmpdir=tmpdir,
            )
        )

        # --- Benchmark 3: Pure @sanctuary Compute Kernel ---
        b3_args = [str(SIEVE_LIMIT), str(MAT_N), str(FIB_N)]
        b3_targets: List[Tuple[str, List[str], bool]] = [
            ("Stone -O3 (@sanctuary)", [str(stone_bins["compute"]), *b3_args], True),
        ]
        if "c_compute_gcc" in rival_paths:
            b3_targets.append(("C (gcc -O3 -march=native)", [str(rival_paths["c_compute_gcc"]), *b3_args], False))
        if "c_compute_clang" in rival_paths:
            b3_targets.append(("C (clang -O3 -march=native)", [str(rival_paths["c_compute_clang"]), *b3_args], False))
        if rivals["node"]["installed"]:
            b3_targets.append(("Node.js V8 JIT", ["node", str(rival_paths["node_compute"]), *b3_args], False))
        b3_targets.append(("Python 3", [sys.executable, str(rival_paths["py_compute"]), *b3_args], False))

        benchmarks.append(
            run_benchmark_group(
                bench_id="compute_kernel",
                title="3. Pure @sanctuary Compute Kernel (Sieve 1M + 96x96 MatMul + fib(36))",
                workload_desc=f"Sieve({SIEVE_LIMIT:,}) + {MAT_N}x{MAT_N} dense i64 MatMul + recursive fib({FIB_N})",
                stone_build=stone_builds["compute"],
                targets=b3_targets,
                tmpdir=tmpdir,
            )
        )

        # --- Benchmark 4: Keyed SipHash-1-3 Map + Indexed Aggregation ---
        b4_args = [str(KV_COUNT)]
        b4_targets: List[Tuple[str, List[str], bool]] = [
            ("Stone -O3 (SipHash-1-3 Map)", [str(stone_bins["kv"]), *b4_args], True),
            ("Python 3 dict", [sys.executable, str(rival_paths["py_kv_dict"]), *b4_args], False),
            ("Python 3 sqlite3 (:memory:)", [sys.executable, str(rival_paths["py_kv_sqlite"]), *b4_args], False),
        ]

        benchmarks.append(
            run_benchmark_group(
                bench_id="kv_siphash",
                title="4. Keyed SipHash-1-3 Map + Indexed Aggregation (50k + 50k ops)",
                workload_desc=f"{KV_COUNT:,} inserts + {KV_COUNT:,} random lookups + filtered sum",
                stone_build=stone_builds["kv"],
                targets=b4_targets,
                tmpdir=tmpdir,
            )
        )

        payload = {
            "suite": "Stone Head-to-Head Systems Performance Benchmark Suite",
            "protocol": {
                "warmup_runs": WARMUP_RUNS,
                "timed_runs": TIMED_RUNS,
                "timing_metric": "median_wall_clock_ms",
                "rss_metric": "peak_rss_mb_gnu_time",
            },
            "system": sys_info,
            "tools": rivals,
            "corpora": {
                "text_15mb": log_meta,
                "jsonl_30k": jsonl_meta,
            },
            "stone_builds": stone_builds,
            "benchmarks": benchmarks,
        }
        return payload
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)


def run_benchmark_group(
    bench_id: str,
    title: str,
    workload_desc: str,
    stone_build: Dict[str, Any],
    targets: List[Tuple[str, List[str], bool]],
    tmpdir: Path,
    expected_override: Optional[str] = None,
) -> Dict[str, Any]:
    print(f"--- {title} ---")
    rows: List[Dict[str, Any]] = []
    ref_output: Optional[str] = expected_override

    for label, cmd, is_stone in targets:
        res = benchmark_target(label, cmd, tmpdir=tmpdir, is_stone=is_stone)
        if ref_output is None:
            ref_output = res["output"]
        elif res["output"] != ref_output:
            raise RuntimeError(
                f"CHECKSUM MISMATCH in {bench_id} for {label}!\n"
                f"  expected: {ref_output!r}\n"
                f"  actual  : {res['output']!r}"
            )
        rows.append(res)

    stone_row = next(r for r in rows if r["is_stone"])
    stone_ms = stone_row["median_ms"]
    for r in rows:
        # Speedup of Stone relative to this rival: >1.0x means Stone is faster
        r["stone_speedup_vs_rival"] = round(r["median_ms"] / stone_ms, 2) if stone_ms > 0 else 0.0
        extra = ""
        if r["is_stone"] and "stone_mem_stats" in r:
            ms = r["stone_mem_stats"]
            extra = f" | det_drops={ms['det_drops']} gc_sweeps={ms['gc_sweeps']}"
        speed_label = "baseline" if r["is_stone"] else f"Stone {r['stone_speedup_vs_rival']:.2f}x"
        print(
            f"  {r['name']:28s} | median {r['median_ms']:8.2f} ms | "
            f"RSS {r['peak_rss_mb']:6.2f} MB | {speed_label}{extra}"
        )
    print(f"  Verified identical output across all {len(rows)} engines: `{ref_output}`\n")

    return {
        "id": bench_id,
        "title": title,
        "workload": workload_desc,
        "verified_output": ref_output,
        "all_outputs_identical": True,
        "stone_build": stone_build,
        "stone_median_ms": stone_ms,
        "stone_mem_stats": stone_row.get("stone_mem_stats", {}),
        "results": rows,
    }


def render_markdown(data: Dict[str, Any]) -> str:
    sys_info = data["system"]
    tools = data["tools"]
    proto = data["protocol"]
    lines: List[str] = []

    lines.append("# Stone Head-to-Head Systems Performance Benchmarks")
    lines.append("")
    lines.append(
        "Reproducible head-to-head benchmark suite comparing **Stone native `-O3` binaries** "
        "(with **Demonstratio** compile-time static proof check elision and deterministic ownership drops) "
        "directly against real system tools on this machine."
    )
    lines.append("")
    lines.append("## Machine & Environment")
    lines.append("")
    lines.append("| Property | Value |")
    lines.append("|---|---|")
    lines.append(f"| **CPU** | {sys_info['cpu_model']} ({sys_info['cpu_cores']} logical cores) |")
    lines.append(f"| **OS / Arch** | {sys_info['os']} (`{sys_info['arch']}`) |")
    if sys_info.get("ram_gb") is not None:
        lines.append(f"| **RAM** | {sys_info['ram_gb']} GiB |")
    lines.append(f"| **Methodology** | {proto['warmup_runs']} warmup + {proto['timed_runs']} timed runs; median wall-clock ms (unwrapped) & true Peak RSS via `/usr/bin/time -f %M`; 100% verified identical stdout checksums |")
    lines.append(f"| **Timestamp (UTC)** | `{sys_info['timestamp_utc']}` |")
    lines.append("")

    lines.append("### Detected Tool Versions")
    lines.append("")
    lines.append("| Tool | Status | Version |")
    lines.append("|---|---|---|")
    for name, info in tools.items():
        if info["installed"]:
            lines.append(f"| `{name}` | Installed | `{info['version']}` |")
        else:
            lines.append(f"| `{name}` | Not installed | — |")
    lines.append("")

    lines.append("## Stone Native Release Builds & Demonstratio Static Proofs")
    lines.append("")
    has_mem_stats = any(bool(b.get("stone_mem_stats")) for b in data["benchmarks"])
    if has_mem_stats:
        lines.append("| Program | Compile Time (`--release`) | Binary Size (Stripped) | Demonstratio Elided Checks | Static Proofs | `det_drops` | `gc_sweeps` |")
        lines.append("|---|---:|---:|---:|---:|---:|---:|")
    else:
        lines.append("| Program | Compile Time (`--release`) | Binary Size (Unstripped / Stripped) | Demonstratio Elided Checks | Static Proofs |")
        lines.append("|---|---:|---:|---:|---:|")
    mem_by_src = {
        b["stone_build"]["source"]: b.get("stone_mem_stats", {}) for b in data["benchmarks"]
    }
    for key in ["search", "json", "compute", "kv"]:
        b = data["stone_builds"][key]
        ms = mem_by_src.get(b["source"], {})
        elided_pct_str = f"({100.0 * b['elided_checks'] / b['total_checks']:.0f}%)" if b["total_checks"] else "(n/a)"
        stripped_kb = b.get("stripped_kb", b["binary_kb"])
        if has_mem_stats:
            lines.append(
                f"| `{b['source']}` | {b['compile_ms']:.1f} ms | {stripped_kb:.1f} KiB | "
                f"**{b['elided_checks']}/{b['total_checks']}** {elided_pct_str} | "
                f"{b['static_proofs_proven']} proven, {b['static_proofs_guarded']} guarded, {b['static_proofs_disproven']} disproven | "
                f"{ms.get('det_drops', '—')} | **{ms.get('gc_sweeps', '—')}** |"
            )
        else:
            lines.append(
                f"| `{b['source']}` | {b['compile_ms']:.1f} ms | {b['binary_kb']:.1f} KiB / {stripped_kb:.1f} KiB | "
                f"**{b['elided_checks']}/{b['total_checks']}** {elided_pct_str} | "
                f"{b['static_proofs_proven']} proven, {b['static_proofs_guarded']} guarded, {b['static_proofs_disproven']} disproven |"
            )
    lines.append("")

    lines.append("## Executive Head-to-Head Summary")
    lines.append("")
    lines.append("| Benchmark | Engine | Median Time (ms) | Stone vs Rival | Peak RSS (MB) | Verified Output |")
    lines.append("|---|---|---:|---:|---:|---|")
    for b in data["benchmarks"]:
        short_title = b["title"].split(".", 1)[1].strip()
        stone_ms = b["stone_median_ms"]
        for r in b["results"]:
            name_cell = f"**{r['name']}**" if r["is_stone"] else r["name"]
            ms_cell = f"**{r['median_ms']:.2f}**" if r["is_stone"] else f"{r['median_ms']:.2f}"
            if r["is_stone"]:
                sp_cell = "**1.00× (baseline)**"
            else:
                sp = r["stone_speedup_vs_rival"]
                exact_ratio = (r["median_ms"] / stone_ms) if stone_ms > 0 else 0.0
                if abs(exact_ratio - 1.0) < 0.015:
                    sp_cell = f"**{exact_ratio:.2f}× (parity)**"
                elif exact_ratio > 1.0:
                    sp_cell = f"**Stone {exact_ratio:.2f}× faster**"
                elif r["median_ms"] > 0:
                    rival_x = stone_ms / r["median_ms"]
                    sp_cell = f"Rival **{rival_x:.2f}× faster** (Stone {sp:.2f}×)"
                else:
                    sp_cell = "—"
            rss_cell = f"{r['peak_rss_mb']:.2f}"
            chk_cell = "MATCH"
            lines.append(f"| {short_title} | {name_cell} | {ms_cell} | {sp_cell} | {rss_cell} | {chk_cell} |")
    lines.append("")

    lines.append("## Detailed Benchmark Breakdowns")
    lines.append("")
    for b in data["benchmarks"]:
        lines.append(f"### {b['title']}")
        lines.append("")
        lines.append(f"- **Workload**: {b['workload']}")
        lines.append(f"- **Verified Output (100% identical across all engines)**: `{b['verified_output']}`")
        ms = b.get("stone_mem_stats", {})
        if ms:
            lines.append(
                f"- **Stone Runtime Memory (`STONE_MEM_STATS=1`)**: "
                f"`det_drops={ms.get('det_drops')}`, `gc_sweeps={ms.get('gc_sweeps')}`, "
                f"`peak_live_bytes={ms.get('peak_live_bytes'):,}`"
            )
        lines.append("")
        lines.append("| Engine | Median (ms) | Min (ms) | Max (ms) | Stone vs Rival | Peak RSS (MB) |")
        lines.append("|---|---:|---:|---:|---:|---:|")
        stone_ms = b["stone_median_ms"]
        for r in b["results"]:
            name_cell = f"**{r['name']}**" if r["is_stone"] else r["name"]
            sp = r["stone_speedup_vs_rival"]
            exact_ratio = (r["median_ms"] / stone_ms) if stone_ms > 0 else 0.0
            if r["is_stone"]:
                sp_cell = "**1.00×**"
            elif abs(exact_ratio - 1.0) < 0.015:
                sp_cell = f"**{exact_ratio:.2f}× (parity)**"
            elif exact_ratio > 1.0:
                sp_cell = f"**Stone {exact_ratio:.2f}×**"
            elif r["median_ms"] > 0:
                rival_x = stone_ms / r["median_ms"]
                sp_cell = f"Rival **{rival_x:.2f}×** ({sp:.2f}×)"
            else:
                sp_cell = "—"
            lines.append(
                f"| {name_cell} | {r['median_ms']:.2f} | {r['min_ms']:.2f} | {r['max_ms']:.2f} | "
                f"{sp_cell} | {r['peak_rss_mb']:.2f} |"
            )
        lines.append("")

    lines.append("## Fairness & Methodology Notes")
    lines.append("")
    lines.append("- **No C handicaps:** The C compute kernel (`c_compute.c`) uses plain `static int64_t fib(int64_t n)` with zero `__attribute__((noinline))` or artificial compiler barriers, compiled at both `gcc -O3 -march=native` and `clang -O3 -march=native` against `./bootstrap/bin/stone build --release` (LLVM 23 `-O3`).")
    lines.append("- **Workload nuance (Benchmark 2 — JSON-Lines):** `stone_json.stone` implements a schema-specialized single-pass streaming byte scanner that extracts the 6 target fields without materializing full DOM objects, whereas `Node.js JSON.parse`, `Python 3 json`, and `jq` construct full dynamic JSON values per record.")
    lines.append("- **Workload nuance (Benchmark 1 — Substring Search):** `stone_search.stone` streams the 15 MB file in L2-resident 128 KiB chunks and runs a pure-Stone `@sanctuary` 32-byte SIMD two-byte pre-filter (`Bytes.simd_eq_mask_32` + `trailing_zeros`), matching `GNU grep -c`'s single-threaded streaming architecture and low memory footprint.")
    lines.append("- **Honest reporting:** Every result above is measured live by `run_benchmarks.py` with identical verified stdout checksums across all engines; where a rival outperforms Stone, the ratio is reported directly.")
    lines.append("")

    lines.append("## Reproduce Locally")
    lines.append("")
    lines.append("```bash")
    lines.append("python3 bench/head_to_head/run_benchmarks.py")
    lines.append("```")
    lines.append("")
    return "\n".join(lines)


def main() -> int:
    data = run_suite()

    results_json = SCRIPT_DIR / "results.json"
    results_md = SCRIPT_DIR / "RESULTS.md"

    results_json.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    results_md.write_text(render_markdown(data), encoding="utf-8")

    print(f"Wrote structured results -> {results_json}")
    print(f"Wrote Markdown report    -> {results_md}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
