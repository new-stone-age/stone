"""Rebuild the three proof examples and six native images in a local scratch directory.

Run from any working directory. Uses Python's standard library. No network calls.
"""
from __future__ import annotations

import argparse
import base64
from hashlib import sha256
import json
from pathlib import Path
import platform
import re
from statistics import median
import subprocess
import tempfile

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parents[1]
REFERENCE = ROOT / "target/release/stone"
SELF = ROOT / "bootstrap/bin/stonec"
HELLO = ROOT / "compiler-stone/examples/native_hello.stone"
SNAPSHOT = HERE / "index.html"
SCRIPT = '<script id="evidence" type="application/json">'
TEMPLATE = """@sanctuary
pub fn quotient(n: i64, d: i64) -> i64
%s{
    n / d
}

pub fn main() -> i64 {
    quotient(144, 12) - 12
}
"""
CASES = {"open": "", "nonzero": "d != 0", "positive": "d > 0"}
SIZES = {"elf": (1050, 1080), "pe": (2048, 2048), "macho": (4294, 4244)}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def call(folder, *cmd, empty=False):
    proc = subprocess.run(cmd, cwd=folder, capture_output=True, text=True,
                          env={} if empty else None)
    if proc.returncode:
        raise RuntimeError(f"{cmd} returned {proc.returncode}\n{proc.stdout}\n{proc.stderr}")
    return proc.stdout


def prove(folder):
    """Capture actual Intel-syntax instructions at the division site."""
    print(call(folder, REFERENCE, "--version").strip())
    cases = {}
    for name, predicate in CASES.items():
        source = TEMPLATE % (f"    requires {{ {predicate} }}\n" if predicate else "")
        src = folder / f"{name}.stone"
        src.write_text(source)
        target = folder / f"{name}.elf"
        report = json.loads(call(folder, REFERENCE, "--json", "check", "--prove", src))["proof"]
        output = call(folder, REFERENCE, "build", "--emit", "elf", src, "-o", target, empty=True)
        count = int(re.search(r"(\d+) proven check elisions", output)[1])
        data = target.read_bytes()
        expected = {"open": (0, 1, 0, 269), "nonzero": (1, 1, 0, 269), "positive": (2, 0, 1, 219)}
        require((report["proven"], report["guarded"], count, len(data)) == expected[name],
                f"{name} changed. Review counts, copy and disassembly before publishing.")
        listing = call(folder, "objdump", "-D", "-b", "binary", "-m", "i386:x86-64",
                       "-M", "intel", "--insn-width=16", "--start-address=120", target)
        lines = []
        for line in listing.splitlines():
            match = re.match(r"^\s*([0-9a-f]+):\s+((?:[a-f0-9]{2}\s+)+)(\S.*)$", line)
            if not match:
                continue
            offset, opcodes, mnemonic = (v.strip() for v in match.groups())
            if int(offset, 16) < 0xa7:
                continue
            lines.append([offset, opcodes, " ".join(mnemonic.split())])
            if mnemonic.startswith("idiv"):
                break
        require(lines and lines[-1][2] == "idiv rcx", "Expected an x86-64 signed divide")
        require(len(lines) == (2 if count else 9), "Unexpected instruction span")
        require(bytes.fromhex(" ".join(i[1] for i in lines)) == data[0xa7:int(lines[-1][0], 16)+3],
                "Disassembly did not match the captured binary")
        cases[name] = dict(source=source, report=report, elided=count, size=len(data),
                           sha256=sha256(data).hexdigest(), asm=lines)
        print(f"\n{name}   {len(data)} B   {report['proven']} proven   "
              f"{report['guarded']} guarded   {count} division sites elided")
        for address, opcodes, instruction in lines:
            print(f"  {address}  {opcodes:31}  {instruction}")
        if is_linux_x64():
            call(folder, target)
    require(cases["open"]["sha256"] == cases["nonzero"]["sha256"], "Those ELF files now differ")
    return cases


def is_linux_x64():
    return platform.system() == "Linux" and platform.machine() == "x86_64"


def check_boundaries(folder, cases):
    """Test only inputs admitted by the chosen precondition."""
    if not is_linux_x64():
        return
    low = "(-9223372036854775807 - 1)"
    rows = [
        ("open", "1", "0", 101),
        ("open", low, "-1", 101),
        ("nonzero", low, "-1", 101),
        ("open", "12", "-3", 0),
        ("nonzero", "12", "-3", 0),
    ]
    for key, n, d, expected in rows:
        file = folder / "boundary.stone"
        target = folder / "boundary.elf"
        check = " + 4" if expected == 0 else ""
        expression = f"quotient({n}, {d}){check}"
        file.write_text(cases[key]["source"].replace("quotient(144, 12) - 12", expression))
        call(folder, REFERENCE, "build", "--emit", "elf", file, "-o", target, empty=True)
        status = subprocess.run([target], cwd=folder, timeout=5).returncode
        require(status == expected, f"{expression} under {key} returned {status}, expected {expected}")
    print("Five native boundary checks passed, including zero division and signed overflow (exit 101).")


def native(folder):
    """The region boundaries below are file offsets, including any padding."""
    print(call(folder, SELF, "version").strip())
    images = {}
    for fmt, sizes in SIZES.items():
        images[fmt] = {}
        for i, emitter in enumerate(("stone", "stonec")):
            binary = folder / f"{emitter}.{fmt}"
            if emitter == "stone":
                call(folder, REFERENCE, "build", "--emit", fmt, HELLO, "-o", binary, empty=True)
            else:
                call(folder, SELF, "emit-" + fmt, HELLO, binary, empty=True)
            data = binary.read_bytes()
            require(len(data) == sizes[i], f"{binary.name} changed to {len(data)} B")
            if fmt == "elf":
                require(data.startswith(b"\x7fELF"), "ELF header")
                boundaries = [0, 64, 120, data.index(b"Stone self-hosted"), len(data)]
                if is_linux_x64():
                    stdout = call(folder, binary)
                    for value in ["75025", "= 12", "385"]:
                        require(value in stdout, f"ELF output lacks {value}")
            elif fmt == "pe":
                require(data.startswith(b"MZ") and b"PE\x00\x00" in data, "PE header")
                require(b"KERNEL32.dll" in data, "Windows imports")
                boundaries = [0, 512, 1536, len(data)]
            else:
                require(data.startswith(b"\xcf\xfa\xed\xfe"), "Mach-O header")
                boundaries = [0, 720, (1512, 1553)[i], (1645, 1685)[i],
                              data.index(b"\xfa\xde\x0c\xc0"), len(data)]
            digest = sha256(data).hexdigest()
            print(f"{emitter:6}  {fmt:5}  {len(data):,} B   {digest}")
            images[fmt][emitter] = dict(data=base64.b64encode(data).decode(),
                                        offsets=boundaries, sha256=digest)
    return images


def benchmarks():
    raw = json.loads((ROOT / "bench/head_to_head/results.json").read_text())
    require(raw["protocol"]["warmup_runs"] == 1 and raw["protocol"]["timed_runs"] == 5,
            "Timing protocol changed")
    require(raw["tools"]["stone"]["version"].startswith("stone 0.1.0 "), "Version changed")
    result = []
    for group in raw["benchmarks"]:
        build = group["stone_build"]
        rows = group["results"]
        require(group["all_outputs_identical"] and
                all(row["output"] == group["verified_output"] for row in rows), "Output mismatch")
        require(all(len(row["runs_ms"]) == 5 and median(row["runs_ms"]) == row["median_ms"]
                    for row in rows), "Medians differ from timed runs")
        result.append(dict(id=group["id"], output=group["verified_output"],
                           checks=[build["elided_checks"], build["total_checks"]],
                           bytes=build["binary_bytes"], sweeps=group["stone_mem_stats"]["gc_sweeps"],
                           rows=[{key: row[key] for key in ("name", "runs_ms", "median_ms", "peak_rss_mb")}
                                 for row in rows]))
    return result


def snapshot():
    return json.loads(SNAPSHOT.read_text().split(SCRIPT, 1)[1].split("</script>", 1)[0])


def main():
    options = argparse.ArgumentParser(description=__doc__)
    options.add_argument("--proof", action="store_true", help="Only require stone and GNU objdump")
    options.add_argument("--refresh", action="store_true", help="Replace reviewed data inside index.html")
    args = options.parse_args()
    if args.proof and args.refresh:
        options.error("Refresh requires both compilers")
    with tempfile.TemporaryDirectory(dir=HERE, prefix=".replay-") as tmp:
        folder = Path(tmp)
        result = {"proof": prove(folder)}
        check_boundaries(folder, result["proof"])
        if not args.proof:
            result.update(native=native(folder), bench=benchmarks())
    if args.refresh:
        before, after = SNAPSHOT.read_text().split(SCRIPT, 1)
        value = json.dumps(result, separators=(",", ":")).replace("<", r"\u003c")
        SNAPSHOT.write_text(before + SCRIPT + "\n" + value + "\n</script>" + after.split("</script>", 1)[1])
    captured = snapshot()
    for name, value in result.items():
        require(captured[name] == value, f"{name} has changed since capture")
    print("Matched the embedded " + ", ".join(result) + " data.")


if __name__ == "__main__":
    main()
