#!/usr/bin/env python3
"""Embed real zero-import Stone WASM binaries into site/index.html and validate all site pages.

Usage:
    python3 site/refresh-inline-media.py
"""
from __future__ import annotations

import base64
from html.parser import HTMLParser
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / "site"

WASM_ASSETS = {
    "WASM_FIRST_LIGHT_B64": ROOT / "opus/astra-opus/web/first_light.wasm",
    "WASM_LITHOPHONE_B64":  ROOT / "opus/lithophone/web/lithophone_kernel.wasm",
}

VOID = set("area base br col embed hr img input link meta param source track wbr".split())


class PageValidator(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.stack: list[str] = []
        self.ids: set[str] = set()
        self.scripts: list[tuple[str, str]] = []
        self.tags = 0

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        props = dict(attrs)
        self.tags += 1
        if "id" in props and props["id"]:
            if props["id"] in self.ids:
                raise ValueError(f"Duplicate id: {props['id']}")
            self.ids.add(props["id"])
        if tag not in VOID:
            self.stack.append(tag)
        if tag == "script":
            self.scripts.append((props.get("type") or "js", ""))

    def handle_endtag(self, tag: str) -> None:
        if not self.stack or self.stack[-1] != tag:
            raise ValueError(f"Mismatched </{tag}> at {self.getpos()} inside {self.stack[-3:]}")
        self.stack.pop()

    def handle_data(self, data: str) -> None:
        if self.stack and self.stack[-1] == "script":
            kind, prev = self.scripts[-1]
            self.scripts[-1] = (kind, prev + data)


def validate_html(path: Path) -> None:
    text = path.read_text(encoding="utf-8")
    p = PageValidator()
    p.feed(text)
    p.close()
    if p.stack:
        raise ValueError(f"{path.name}: unclosed tags {p.stack}")
    for kind, src in p.scripts:
        if kind == "application/ld+json":
            json.loads(src)
        else:
            subprocess.run(["node", "--check"], input=src, text=True, check=True)
    print(f"OK {path.name}: {p.tags} tags balanced, {len(p.ids)} unique IDs, {len(p.scripts)} scripts valid")


def main() -> None:
    index_path = SITE / "index.html"
    html = index_path.read_text(encoding="utf-8")

    for var_name, wasm_path in WASM_ASSETS.items():
        if not wasm_path.is_file():
            raise FileNotFoundError(f"Missing Stone WASM asset: {wasm_path}")
        raw = wasm_path.read_bytes()
        b64 = base64.b64encode(raw).decode("ascii")
        pat = re.compile(rf'(var\s+{re.escape(var_name)}\s*=\s*")[^"]*(")')
        if not pat.search(html):
            raise RuntimeError(f"Could not locate {var_name} declaration in site/index.html")
        html = pat.sub(lambda m: m.group(1) + b64 + m.group(2), html, count=1)
        print(f"Embedded {var_name}: {wasm_path.relative_to(ROOT)} ({len(raw):,} B -> {len(b64):,} B b64)")

    index_path.write_text(html, encoding="utf-8")
    print(f"Updated {index_path.relative_to(ROOT)} ({index_path.stat().st_size:,} B total)")

    for name in ("index.html", "getting-started.html", "charter.html"):
        validate_html(SITE / name)

    # Verify both embedded WASM binaries instantiate cleanly with zero host imports in Node
    subprocess.run(
        [
            "node",
            "-e",
            """
const fs = require("fs");
const html = fs.readFileSync("site/index.html", "utf8");
async function run() {
  for (const k of ["WASM_FIRST_LIGHT_B64", "WASM_LITHOPHONE_B64"]) {
    const m = html.match(new RegExp("var\\\\s+" + k + '\\\\s*=\\\\s*"([^"]+)"'));
    if (!m) throw new Error("Missing " + k);
    const bytes = Buffer.from(m[1], "base64");
    const { module, instance } = await WebAssembly.instantiate(bytes, {});
    const imps = WebAssembly.Module.imports(module).length;
    if (imps !== 0) throw new Error(k + " has non-zero imports: " + imps);
    console.log("WASM OK:", k, bytes.length, "B, 0 imports,", Object.keys(instance.exports).length, "exports");
  }
}
run().catch(e => { console.error(e); process.exit(1); });
""",
        ],
        check=True,
    )


if __name__ == "__main__":
    main()
