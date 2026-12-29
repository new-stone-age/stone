#!/usr/bin/env python3
"""Re-encode all 10 showcase PNGs into crisp WebP data URIs inside `site/index.html`
and validate balanced HTML, unique IDs, JSON-LD, and JS syntax across `site/`.

Usage:
    python3 site/refresh-inline-media.py
"""
from __future__ import annotations

import base64
import io
import json
import re
import subprocess
from html.parser import HTMLParser
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]

MEDIA_SPEC = {
    "solstice_night": ("assets/showcase/solstice3d_night.png", 960, 84),
    "solstice_dusk":  ("assets/showcase/solstice3d_dusk.png",  960, 84),
    "solstice_day":   ("assets/showcase/solstice3d_day.png",   960, 84),
    "kicad_2d":       ("assets/showcase/kicad_gui_t3_2d.png",  960, 82),
    "kicad_3d":       ("assets/showcase/kicad_gui_t2_3d.png",  960, 82),
    "kicad_sch":      ("assets/showcase/kicad_gui_t4_sch.png", 960, 82),
    "petra_3d":       ("assets/showcase/petra_terrain_3d.png", 640, 80),
    "petra_25d":      ("assets/showcase/petra_raycast_25d.png",640, 80),
    "petra_2d":       ("assets/showcase/petra_orbital_2d.png", 640, 80),
    "film_poster":    ("promo/stone_commercial_poster.png",    960, 80),
}

VOID = set("area base br col embed hr img input link meta param source track wbr".split())


class PageCheck(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.stack: list[str] = []
        self.ids: set[str] = set()
        self.scripts: list[list[str]] = []
        self.tags = 0

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        self.tags += 1
        d = dict(attrs)
        if "id" in d and d["id"] is not None:
            uid = d["id"]
            if uid in self.ids:
                raise ValueError(f"Duplicate id: {uid}")
            self.ids.add(uid)
        if tag not in VOID:
            self.stack.append(tag)
        if tag == "script":
            self.scripts.append([d.get("type") or "js", ""])

    def handle_endtag(self, tag: str) -> None:
        if not self.stack or self.stack[-1] != tag:
            raise ValueError(f"Mismatched </{tag}> inside {self.stack[-3:]}")
        self.stack.pop()

    def handle_data(self, data: str) -> None:
        if self.stack and self.stack[-1] == "script":
            self.scripts[-1][1] += data


def main() -> None:
    encoded: dict[str, str] = {}
    tot = 0
    for key, (rel, maxw, q) in MEDIA_SPEC.items():
        im = Image.open(ROOT / rel).convert("RGB")
        if im.width > maxw:
            im = im.resize((maxw, round(im.height * maxw / im.width)), Image.Resampling.LANCZOS)
        buf = io.BytesIO()
        im.save(buf, format="WEBP", quality=q, method=6)
        uri = "data:image/webp;base64," + base64.b64encode(buf.getvalue()).decode("ascii")
        encoded[key] = uri
        tot += len(uri)
        print(f"  {key:16s} {im.size[0]}x{im.size[1]}  {len(buf.getvalue()) // 1024:3d} KB webp")

    index_path = ROOT / "site" / "index.html"
    html = index_path.read_text(encoding="utf-8")
    payload = "var INLINE_MEDIA = " + json.dumps(encoded) + ";"
    new_html, n = re.subn(r"var INLINE_MEDIA = \{.*?\};", lambda _: payload, html, count=1, flags=re.S)
    if n != 1:
        raise RuntimeError("Could not find `var INLINE_MEDIA = {...};` in site/index.html")
    index_path.write_text(new_html, encoding="utf-8")
    print(f"Refreshed site/index.html ({len(new_html) // 1024} KB total, {tot // 1024} KB inline WebP)")

    for rel_html in ["site/index.html", "site/getting-started.html", "site/charter.html"]:
        fp = ROOT / rel_html
        if not fp.is_file():
            continue
        ck = PageCheck()
        ck.feed(fp.read_text(encoding="utf-8"))
        ck.close()
        if ck.stack:
            raise ValueError(f"{rel_html}: unclosed tags {ck.stack}")
        for kind, body in ck.scripts:
            if kind == "application/ld+json":
                json.loads(body)
            elif body.strip():
                subprocess.run(["node", "--check"], input=body, text=True, check=True)
        print(f"OK {rel_html}: {ck.tags} tags balanced, {len(ck.ids)} unique IDs, {len(ck.scripts)} scripts valid")


if __name__ == "__main__":
    main()
