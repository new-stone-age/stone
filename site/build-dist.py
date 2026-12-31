#!/usr/bin/env python3
"""Assemble the publish-ready static Stone website into `_pages/`.

Works with GitHub Pages, Cloudflare Pages, Netlify, or any static host.
Automatically detects `site/CNAME` (when you attach a custom domain) and
rewrites canonical URLs in HTML JSON-LD, `robots.txt`, and `sitemap.xml`.

Usage:
    python3 site/build-dist.py [output_dir]
"""

from __future__ import annotations

import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BASE = "https://new-stone-age.github.io/stone"


def main() -> None:
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "_pages"
    if not out.is_absolute():
        out = (ROOT / out).resolve()
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True, exist_ok=True)

    for d in ["site", "assets", "promo", "docs", "opus", "examples"]:
        shutil.copytree(
            ROOT / d,
            out / d,
            ignore=shutil.ignore_patterns("solstice3d", "stone-kicad*", "*.o", "*.bc", "*.ll", "*.tmp"),
        )
    # Mirror self-contained site/ sub-bundles (solstice/, media/) at the publish root
    # so `./solstice/...` and `./media/...` work identically from both `_pages/index.html`
    # and `site/index.html`.
    for sub in ["solstice", "media"]:
        src_sub = ROOT / "site" / sub
        if src_sub.is_dir():
            shutil.copytree(src_sub, out / sub)

    for f in ["SKILL.md", "AGENTS.md", "SECURITY.md", "README.md", "LICENSE", "LICENSE-MIT", "LICENSE-APACHE"]:
        src = ROOT / f
        if src.is_file():
            shutil.copy2(src, out / f)

    cname_file = ROOT / "site" / "CNAME"
    if cname_file.is_file() and cname_file.read_text(encoding="utf-8").strip():
        domain = cname_file.read_text(encoding="utf-8").strip().splitlines()[0].strip()
        base_url = f"https://{domain}"
        shutil.copy2(cname_file, out / "CNAME")
    else:
        base_url = DEFAULT_BASE

    for html_name in ["index.html", "getting-started.html", "examples.html", "charter.html"]:
        src = ROOT / "site" / html_name
        if not src.is_file():
            continue
        text = src.read_text(encoding="utf-8")
        for prefix in ["assets/", "promo/", "opus/", "docs/", "SECURITY.md", "SKILL.md", "AGENTS.md"]:
            text = text.replace(f"../{prefix}", f"./{prefix}")
        text = text.replace(DEFAULT_BASE, base_url)
        (out / html_name).write_text(text, encoding="utf-8")

    for txt_name in ["llms.txt", "llms-full.txt", "robots.txt", "sitemap.xml", "install.sh"]:
        src = ROOT / "site" / txt_name
        if not src.is_file():
            continue
        text = src.read_text(encoding="utf-8").replace(DEFAULT_BASE, base_url)
        (out / txt_name).write_text(text, encoding="utf-8")

    (out / ".nojekyll").write_text("", encoding="utf-8")
    print(f"Built static site bundle at {out} (base URL: {base_url})")


if __name__ == "__main__":
    main()
