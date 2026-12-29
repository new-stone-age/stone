#!/usr/bin/env python3
"""Embed real zero-import Stone WASM binaries + SOLSTICE 3D WebP renders into site/index.html,
sync self-contained site/solstice + site/media bundles, and validate all site pages & local links.

Usage:
    python3 site/refresh-inline-media.py
"""
from __future__ import annotations

import base64
from html.parser import HTMLParser
from io import BytesIO
import json
from pathlib import Path
import re
import shutil
import subprocess

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SITE = ROOT / "site"

WASM_ASSETS = {
    "WASM_FIRST_LIGHT_B64": ROOT / "opus/astra-opus/web/first_light.wasm",
    "WASM_LITHOPHONE_B64":  ROOT / "opus/lithophone/web/lithophone_kernel.wasm",
}

SOLSTICE_PNGS = {
    "dusk":      ROOT / "assets/showcase/solstice3d_dusk.png",
    "night":     ROOT / "assets/showcase/solstice3d_night.png",
    "day":       ROOT / "assets/showcase/solstice3d_day.png",
    "mammoth":   ROOT / "assets/showcase/solstice3d_mammoth.png",
    "sanctuary": ROOT / "assets/showcase/solstice3d_sanctuary.png",
    "camp":      ROOT / "assets/showcase/solstice3d_camp.png",
}
FILM_POSTER = ROOT / "promo/stone_commercial_poster.png"
SOLSTICE_WEB_FILES = ["index.html", "hud.css", "game.js", "renderer.js", "kernel.js", "models.js"]

VOID = set("area base br col embed hr img input link meta param source track wbr".split())


class PageValidator(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.stack: list[str] = []
        self.ids: set[str] = set()
        self.scripts: list[tuple[str, str]] = []
        self.local_refs: list[str] = []
        self.tags = 0

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        props = dict(attrs)
        self.tags += 1
        if "id" in props and props["id"]:
            if props["id"] in self.ids:
                raise ValueError(f"Duplicate id: {props['id']}")
            self.ids.add(props["id"])
        for attr in ("href", "src"):
            val = props.get(attr)
            if val and not val.startswith(("#", "http://", "https://", "data:", "mailto:", "javascript:")):
                self.local_refs.append(val)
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
    # Enforce self-contained site/ relative paths (no broken `../` escapes when site/ is served as root)
    checked = 0
    for ref in p.local_refs:
        clean = ref.split("#", 1)[0].split("?", 1)[0]
        if not clean:
            continue
        if clean.startswith("../"):
            raise ValueError(f"{path.name}: local reference escapes site/: {ref}")
        target = (path.parent / clean).resolve()
        if not target.exists():
            raise ValueError(f"{path.name}: missing local target for {ref} -> {target}")
        checked += 1
    # Also catch dynamic JS iframe/media `../` assignments
    for m in re.finditer(r"""(?:\.src|\.href)\s*=\s*["'](\.\./[^"']+)["']""", text):
        raise ValueError(f"{path.name}: JS path escapes site/: {m.group(1)}")
    print(f"OK {path.name}: {p.tags} tags balanced, {len(p.ids)} unique IDs, {len(p.scripts)} scripts valid, {checked} local refs verified")


def encode_webp_uri(path: Path, max_w: int = 1280, quality: int = 84) -> str:
    if not path.is_file():
        raise FileNotFoundError(f"Missing showcase image: {path}")
    with Image.open(path) as img:
        img = img.convert("RGB")
        if img.width > max_w:
            h = round(img.height * (max_w / img.width))
            img = img.resize((max_w, h), Image.Resampling.LANCZOS)
        buf = BytesIO()
        img.save(buf, format="WEBP", quality=quality, method=6)
        b64 = base64.b64encode(buf.getvalue()).decode("ascii")
        return f"data:image/webp;base64,{b64}"


def sync_self_contained_bundles() -> None:
    sol_dst = SITE / "solstice"
    sol_dst.mkdir(parents=True, exist_ok=True)
    for fname in SOLSTICE_WEB_FILES:
        src = ROOT / "opus/stone-age-3d/web" / fname
        if src.is_file():
            dst = sol_dst / fname
            if not dst.is_file() or dst.read_bytes() != src.read_bytes():
                shutil.copy2(src, dst)
    media_dst = SITE / "media"
    media_dst.mkdir(parents=True, exist_ok=True)
    vtt_src = ROOT / "promo/astra-commercial/source/narration.en.vtt"
    if vtt_src.is_file():
        vtt_dst = media_dst / "narration.en.vtt"
        if not vtt_dst.is_file() or vtt_dst.read_bytes() != vtt_src.read_bytes():
            shutil.copy2(vtt_src, vtt_dst)


def main() -> None:
    sync_self_contained_bundles()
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

    shots: dict[str, str] = {}
    for key, png_path in SOLSTICE_PNGS.items():
        uri = encode_webp_uri(png_path)
        shots[key] = uri
        print(f"Embedded SOLSTICE_SHOTS.{key}: {png_path.relative_to(ROOT)} ({len(uri):,} B webp URI)")
    shots_json = json.dumps(shots, separators=(",", ":"))
    shot_pat = re.compile(r"(var\s+SOLSTICE_SHOTS\s*=\s*)(?:__SOLSTICE_SHOTS_JSON__|\{[^\n]*\})(;)")
    if not shot_pat.search(html):
        raise RuntimeError("Could not locate SOLSTICE_SHOTS declaration in site/index.html")
    html = shot_pat.sub(lambda m: m.group(1) + shots_json + m.group(2), html, count=1)

    if FILM_POSTER.is_file():
        poster_uri = encode_webp_uri(FILM_POSTER, max_w=1280, quality=82)
        p_pat = re.compile(r'(var\s+FILM_POSTER_URI\s*=\s*")[^"]*(")')
        if not p_pat.search(html):
            raise RuntimeError("Could not locate FILM_POSTER_URI declaration in site/index.html")
        html = p_pat.sub(lambda m: m.group(1) + poster_uri + m.group(2), html, count=1)
        print(f"Embedded FILM_POSTER_URI: {FILM_POSTER.relative_to(ROOT)} ({len(poster_uri):,} B webp URI)")

    index_path.write_text(html, encoding="utf-8")
    print(f"Updated {index_path.relative_to(ROOT)} ({index_path.stat().st_size:,} B total)")

    for name in ("index.html", "getting-started.html", "charter.html"):
        validate_html(SITE / name)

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
