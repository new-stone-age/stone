#!/usr/bin/env python3
"""Render Stone 0.2.0 Obsidian + Cobalt brand assets from the live hero artwork.

Outputs:
  - promo/media-kit/stone_og_card_1200x630.png        (1200x630 Open Graph / Twitter)
  - promo/astra-gtm/assets/astra_og_1200x630.png      (1200x630 Astra GTM OG card)
  - promo/media-kit/stone_github_social_1280x640.png  (1280x640 GitHub Repo Social Preview)
  - promo/media-kit/stone_avatar_1024x1024.png        (1024x1024 GitHub Org / X / Discord avatar)
  - promo/media-kit/stone_x_banner_1500x500.png       (1500x500 X / Twitter header banner)
"""

from __future__ import annotations

import shutil
import subprocess
import tempfile
from pathlib import Path
from PIL import Image, PngImagePlugin

ROOT = Path(__file__).resolve().parents[1]

LOCKUP_SVG = r"""<svg class="lockup-svg" viewBox="0 0 498 100" fill="currentColor" aria-hidden="true">
  <path d="M0 0H59L49 100H10Z"></path>
  <path fill="#002fa7" d="m29.5 20 13 20-13 20-13-20Z"></path>
  <path fill="#080809" d="M25 71h9v19h-9z"></path>
  <path d="M98 0h46l15 15v15h-26v-9h-26v14l40 9 12 12v29l-15 15H96L81 85V70h26v9h26V65l-40-9-12-12V17Z"></path>
  <path d="M165 0h78v23h-26v77h-26V23h-26Z"></path>
  <path fill-rule="evenodd" d="M265 0h48l17 17v66l-17 17h-48l-17-17V17ZM278 22l-4 4v48l4 4h22l4-4V26l-4-4Z"></path>
  <path d="M340 0h25l30 52V0h24v100h-25l-30-52v52h-24Z"></path>
  <path d="M430 0h68v22h-42v17h36v21h-36v18h42v22h-68Z"></path>
</svg>"""

RELIEF_JS = r"""
(function() {
  var cv = document.getElementById("cvHero");
  var W = 660, H = 454, density = 2;
  cv.width = W * density; cv.height = H * density;
  var C = { bg: "#080809", ink2: "#8f8f96", blueHi: "#5b84ff" };
  function layer(paint) {
    var surface = document.createElement("canvas");
    surface.width = cv.width; surface.height = cv.height;
    var c = surface.getContext("2d"); c.scale(density, density); paint(c, C); return surface;
  }
  function polygon(c, path, fill, line, width) {
    c.beginPath(); for (var i = 0; i < path.length; i += 2) c.lineTo(path[i], path[i + 1]);
    c.closePath(); c.fillStyle = fill; c.fill();
    if (line) { c.lineWidth = width || 1; c.strokeStyle = line; c.stroke(); }
  }
  function disk(c, x, y, r, fill, stroke, width) {
    c.beginPath(); c.arc(x, y, r, 0, Math.PI * 2);
    if (fill) { c.fillStyle = fill; c.fill(); }
    if (stroke) { c.lineWidth = width || 1; c.strokeStyle = stroke; c.stroke(); }
  }
  function horizon(c, C) {
    var blue = c.createLinearGradient(0, 64, 0, 352);
    blue.addColorStop(0, "#1344d8"); blue.addColorStop(1, "#002fa7");
    disk(c, 334, 220, 154, blue);
    c.globalAlpha = .56; disk(c, 334, 220, 161, null, C.blueHi, .85);
    c.globalAlpha = .6; c.setLineDash([1.5, 6]);
    disk(c, 334, 220, 189, null, C.ink2, 1); c.setLineDash([]);
    c.beginPath();
    for (var i = 0; i < 72; i++) {
      var theta = i * Math.PI / 36, x = Math.cos(theta), y = Math.sin(theta);
      var radius = i % 9 ? 172 : 182;
      c.moveTo(334 + x * 168, 220 + y * 168); c.lineTo(334 + x * radius, 220 + y * radius);
    }
    c.lineWidth = .85; c.strokeStyle = C.ink2; c.stroke();
    for (var sx of [89, 579]) {
      for (var sy of [95, 220]) {
        c.beginPath(); c.moveTo(sx - 5, sy); c.lineTo(sx + 5, sy);
        c.moveTo(sx, sy - 5); c.lineTo(sx, sy + 5); c.stroke();
      }
    }
    c.globalAlpha = .32;
    c.beginPath(); c.moveTo(36, 220); c.lineTo(170, 220); c.moveTo(498, 220); c.lineTo(632, 220); c.stroke();
  }
  function quarry() {
    var stone = document.createElement("canvas"), seed = 476;
    var w = stone.width = 420, h = stone.height = 688;
    var c = stone.getContext("2d"), img = c.createImageData(w, h);
    var heights = new Float32Array(w * h);
    function random() { seed = Math.imul(seed, 1664525) + 1013904223 | 0; return (seed >>> 0) / 4294967296; }
    for (var level = 7; level >= 0; level--) {
      var k = 1 << level, mask = k - 1, amplitude = Math.pow(k, .52);
      var cols = Math.ceil(w / k) + 1;
      var grid = new Float32Array(cols * (Math.ceil(h / k) + 1));
      for (var i = 0; i < grid.length; i++) grid[i] = (random() - .5) * amplitude;
      for (var y = 0; y < h; y++) {
        var row = (y >> level) * cols, fy = (y & mask) / k;
        for (var x = 0; x < w; x++) {
          var id = row + (x >> level), fx = (x & mask) / k;
          var a = grid[id] * (1 - fx) + grid[id + 1] * fx;
          var b = grid[id + cols] * (1 - fx) + grid[id + cols + 1] * fx;
          heights[y * w + x] += a * (1 - fy) + b * fy;
        }
      }
    }
    for (var i = 0; i < heights.length; i++) {
      var slope = heights[i] - (heights[i - w - 1] || 0);
      var shade = 132 + heights[i] * 5 + slope * 71 + (random() - .5) * 46;
      img.data[i * 4] = img.data[i * 4 + 1] = shade; img.data[i * 4 + 2] = shade + 3; img.data[i * 4 + 3] = 255;
    }
    c.putImageData(img, 0, 0); return stone;
  }
  var texture = quarry();
  function monolith(c, C) {
    var face = [238,75,264,69,265,70,299,61,353,49,355,50,400,40,385,348,271,367,256,235,257,233,247,152,246,150];
    var side = [400,40,444,66,415,336,385,348];
    function rock(points, shade, edge) {
      c.save(); polygon(c, points, "#8f8f96"); c.clip();
      c.drawImage(texture, 235, 38, 210, 344);
      c.fillStyle = shade; c.fillRect(235, 38, 210, 344);
      c.strokeStyle = edge; c.lineWidth = 3; c.stroke(); c.restore();
    }
    var tint = c.createLinearGradient(264, 64, 350, 364);
    tint.addColorStop(0, "rgba(244,244,246,.45)");
    tint.addColorStop(.5, "rgba(14,14,16,.16)");
    tint.addColorStop(1, "rgba(8,8,9,.82)");
    rock(face, tint, "rgba(244,244,246,.5)");
    var sideTint = c.createLinearGradient(413, 54, 397, 343);
    sideTint.addColorStop(0, "rgba(14,14,16,.71)"); sideTint.addColorStop(1, "rgba(8,8,9,.95)");
    rock(side, sideTint, "#242428");
    polygon(c, [400,40,444,66,415,336,385,348], "rgba(0,47,167,.29)");
    polygon(c, [238,75,400,40,396,44,243,78,271,367], "rgba(244,244,246,.56)");
    polygon(c, [400,40,385,348,382,348,396,45], "rgba(8,8,9,.48)");
    polygon(c, [323,107,370,166,326,236,279,181], "#080809", "#d6d6dc", .9);
    polygon(c, [323,111,368,166,326,231,286,182], "#002fa7", "#5b84ff", 1.4);
    polygon(c, [323,111,324,175,286,182], "#5b84ff");
    polygon(c, [323,111,368,166,324,175], "#1344d8");
    polygon(c, [324,175,286,182,326,231], "#1344d8");
    polygon(c, [279,181,323,107,323,113,286,182], "#242428");
    polygon(c, [313,263,338,259,338,320,314,324], "#080809", "#8f8f96", .8);
    polygon(c, [313,263,318,266,319,323,314,324], "#242428");
    polygon(c, [318,266,338,262,338,265,318,269], "#002fa7");
  }
  function ground(c, C, front) {
    for (var row = front ? 34 : 0; row < (front ? 58 : 34); row++) {
      c.beginPath(); c.moveTo(0, H);
      var z = row / 58, height = Math.pow(1 - z, 1.8);
      for (var x = 0; x <= W; x += 2) {
        var u = x + row * .9;
        var hills = 65 * Math.exp(-Math.pow((u - 142) / 70, 2)) + 81 * Math.exp(-Math.pow((u - 545) / 83, 2));
        var crags = Math.sin(u / 15 + z * 2) * 10 + Math.cos(u / 7 - z * 3) * 5 + Math.sin(u / 3.4 - z * 5) * 2.3;
        var y = 307 + row * 2.24 - (hills + crags) * height
          + Math.sin(x * .019 - z * 6) * 7 + Math.cos(u * .011 + z * 4) * 5;
        if (front) y -= Math.exp(-Math.pow((x - 328) / 112, 2)) * (1 - z) * 66;
        c.lineTo(x, y);
      }
      c.lineTo(W, H); c.fillStyle = C.bg; c.fill();
      c.strokeStyle = row % 7 === 0 ? C.blueHi : C.ink2;
      c.globalAlpha = row % 7 === 0 ? .87 : .56;
      c.lineWidth = row % 7 === 0 ? 1.35 : .78; c.stroke(); c.globalAlpha = 1;
    }
  }
  var ctx = cv.getContext("2d");
  ctx.clearRect(0, 0, cv.width, cv.height);
  [
    layer(function (c, C) { horizon(c, C); ground(c, C, false); }),
    layer(monolith),
    layer(function (c, C) { ground(c, C, true); })
  ].forEach(function (surface) { ctx.drawImage(surface, 0, 0); });
})();
"""


def hero_card_html(w: int, h: int) -> str:
    pad_left = 72 if w >= 1260 else 68
    hero_w = 660 if w >= 1260 else 630
    hero_right = -52 if w >= 1260 else -58
    title_sz = 42 if w >= 1260 else 40
    lead_sz = 25 if w >= 1260 else 24
    lockup_w = 486 if w >= 1260 else 468
    return f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><style>
  * {{ box-sizing: border-box; }}
  html, body {{ margin: 0; padding: 0; width: {w}px; height: {h}px; overflow: hidden;
    background: #080809; color: #d6d6dc; -webkit-font-smoothing: antialiased; }}
  .card {{ position: relative; width: {w}px; height: {h}px; background: #080809; overflow: hidden; }}
  .glow {{ position: absolute; right: -60px; top: 50%; transform: translateY(-52%);
    width: 700px; height: 700px; pointer-events: none;
    background: radial-gradient(circle, rgba(0, 47, 167, 0.24) 0%, rgba(19, 68, 216, 0.08) 38%, rgba(8, 8, 9, 0) 70%); }}
  .hero-field {{ position: absolute; right: {hero_right}px; top: 50%; transform: translateY(-49%);
    width: {hero_w}px; z-index: 1; pointer-events: none; }}
  #cvHero {{ display: block; width: 100%; height: auto; aspect-ratio: 660 / 454;
    -webkit-mask-image: linear-gradient(to right, transparent 0%, black 19%, black 88%, transparent 100%),
      linear-gradient(to bottom, black 74%, transparent 98%);
    -webkit-mask-composite: source-in; }}
  .content {{ position: relative; z-index: 2; width: 660px; height: {h}px;
    padding: 64px 0 60px {pad_left}px; display: flex; flex-direction: column; justify-content: center; }}
  .lockup-svg {{ display: block; width: {lockup_w}px; height: auto; color: #f4f4f6; }}
  .ver-row {{ display: flex; align-items: center; gap: 18px; margin-top: 22px; }}
  .ver-pill {{ display: inline-block; padding: 7px 14px; background: #002fa7; color: #f4f4f6;
    font: 700 18px/1 "Fira Code", "Adwaita Mono", "Liberation Mono", monospace; letter-spacing: 0.02em; }}
  .ver-meta {{ color: #8f8f96;
    font: 500 18px/1 "Fira Code", "Adwaita Mono", "Liberation Mono", monospace; letter-spacing: 0.04em; }}
  .hero-title {{ margin: 46px 0 18px;
    font: 700 {title_sz}px/1.12 "Adwaita Sans", "Liberation Sans", "Helvetica Neue", Helvetica, Arial, sans-serif;
    letter-spacing: -0.036em; color: #f4f4f6; white-space: nowrap; }}
  .hero-lead {{ margin: 0; max-width: 550px;
    font: 400 {lead_sz}px/1.50 "Adwaita Sans", "Liberation Sans", "Helvetica Neue", Helvetica, Arial, sans-serif;
    letter-spacing: -0.012em; color: #d6d6dc; }}
  .nowrap {{ white-space: nowrap; }}
  .stamp {{ color: #f4f4f6; text-decoration: underline; text-decoration-color: #5b84ff;
    text-decoration-thickness: 2px; text-underline-offset: 5px; white-space: nowrap; }}
</style></head><body>
<div class="card">
  <div class="glow"></div>
  <div class="hero-field"><canvas id="cvHero" width="1320" height="908"></canvas></div>
  <div class="content">
    {LOCKUP_SVG}
    <div class="ver-row">
      <span class="ver-pill">0.2.0</span>
      <span class="ver-meta">0 .rs &middot; 0 .c &middot; 0 .h</span>
    </div>
    <p class="hero-title">Welcome to the New Stone Age.</p>
    <p class="hero-lead">A self-hosted systems language with <span class="nowrap">compile-time</span> <span class="stamp">memory safety</span>, <span class="stamp">typed effects</span> and <span class="stamp">static proofs</span>.</p>
  </div>
</div>
<script>{RELIEF_JS}</script>
</body></html>"""


def avatar_html() -> str:
    return f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><style>
  * {{ box-sizing: border-box; }}
  html, body {{ margin: 0; padding: 0; width: 1024px; height: 1024px; overflow: hidden;
    background: #080809; -webkit-font-smoothing: antialiased; }}
  .card {{ position: relative; width: 1024px; height: 1024px; background: #080809; overflow: hidden;
    display: grid; place-items: center; }}
  .glow {{ position: absolute; left: 50%; top: 50%; transform: translate(-50%, -52%);
    width: 960px; height: 960px; pointer-events: none;
    background: radial-gradient(circle, rgba(0, 47, 167, 0.30) 0%, rgba(19, 68, 216, 0.10) 42%, rgba(8, 8, 9, 0) 72%); }}
  .hero-field {{ position: relative; z-index: 1; width: 1180px; transform: translate(-34px, 34px); }}
  #cvHero {{ display: block; width: 100%; height: auto; aspect-ratio: 660 / 454;
    -webkit-mask-image:
      radial-gradient(ellipse 46% 48% at 51.8% 48%, black 66%, transparent 98%); }}
</style></head><body>
<div class="card">
  <div class="glow"></div>
  <div class="hero-field"><canvas id="cvHero" width="1320" height="908"></canvas></div>
</div>
<script>{RELIEF_JS}</script>
</body></html>"""


def x_banner_html() -> str:
    # X/Twitter overlays the circular avatar on bottom-left (approx x=24..250, y=310..500).
    # Keep bottom-left completely clear and anchor the lockup cleanly in the upper-left/center-left safe zone.
    return f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><style>
  * {{ box-sizing: border-box; }}
  html, body {{ margin: 0; padding: 0; width: 1500px; height: 500px; overflow: hidden;
    background: #080809; color: #d6d6dc; -webkit-font-smoothing: antialiased; }}
  .card {{ position: relative; width: 1500px; height: 500px; background: #080809; overflow: hidden; }}
  .glow {{ position: absolute; right: 20px; top: 50%; transform: translateY(-50%);
    width: 680px; height: 680px; pointer-events: none;
    background: radial-gradient(circle, rgba(0, 47, 167, 0.28) 0%, rgba(19, 68, 216, 0.09) 40%, rgba(8, 8, 9, 0) 70%); }}
  .hero-field {{ position: absolute; right: -20px; top: 50%; transform: translateY(-48%);
    width: 640px; z-index: 1; pointer-events: none; }}
  #cvHero {{ display: block; width: 100%; height: auto; aspect-ratio: 660 / 454;
    -webkit-mask-image: linear-gradient(to right, transparent 0%, black 18%, black 88%, transparent 100%),
      linear-gradient(to bottom, black 74%, transparent 98%);
    -webkit-mask-composite: source-in; }}
  .content {{ position: relative; z-index: 2; height: 500px;
    padding: 46px 0 54px 290px; display: flex; flex-direction: column; justify-content: center; }}
  .lockup-svg {{ display: block; width: 460px; height: auto; color: #f4f4f6; }}
  .ver-row {{ display: flex; align-items: center; gap: 18px; margin-top: 20px; }}
  .ver-pill {{ display: inline-block; padding: 6px 13px; background: #002fa7; color: #f4f4f6;
    font: 700 17px/1 "Fira Code", "Adwaita Mono", "Liberation Mono", monospace; letter-spacing: 0.02em; }}
  .ver-meta {{ color: #8f8f96;
    font: 500 17px/1 "Fira Code", "Adwaita Mono", "Liberation Mono", monospace; letter-spacing: 0.04em; }}
  .hero-title {{ margin: 34px 0 12px;
    font: 700 38px/1.12 "Adwaita Sans", "Liberation Sans", "Helvetica Neue", Helvetica, Arial, sans-serif;
    letter-spacing: -0.036em; color: #f4f4f6; white-space: nowrap; }}
  .hero-lead {{ margin: 0; max-width: 560px;
    font: 400 21px/1.48 "Adwaita Sans", "Liberation Sans", "Helvetica Neue", Helvetica, Arial, sans-serif;
    letter-spacing: -0.012em; color: #d6d6dc; }}
  .nowrap {{ white-space: nowrap; }}
  .stamp {{ color: #f4f4f6; text-decoration: underline; text-decoration-color: #5b84ff;
    text-decoration-thickness: 2px; text-underline-offset: 4px; white-space: nowrap; }}
</style></head><body>
<div class="card">
  <div class="glow"></div>
  <div class="hero-field"><canvas id="cvHero" width="1320" height="908"></canvas></div>
  <div class="content">
    {LOCKUP_SVG}
    <div class="ver-row">
      <span class="ver-pill">0.2.0</span>
      <span class="ver-meta">0 .rs &middot; 0 .c &middot; 0 .h</span>
    </div>
    <p class="hero-title">Welcome to the New Stone Age.</p>
    <p class="hero-lead">A self-hosted systems language with <span class="nowrap">compile-time</span> <span class="stamp">memory safety</span>, <span class="stamp">typed effects</span> and <span class="stamp">static proofs</span>.</p>
  </div>
</div>
<script>{RELIEF_JS}</script>
</body></html>"""


def find_browser_cmd(tmp_dir: Path, raw_png: Path, html_path: Path, w: int, h: int, scale: int = 2) -> list[str]:
    flags = [
        "--headless=new",
        "--disable-gpu",
        "--no-sandbox",
        f"--force-device-scale-factor={scale}",
        f"--window-size={w},{h}",
        f"--screenshot={raw_png}",
        html_path.as_uri(),
    ]
    for bin_name in ("chromium", "chromium-browser", "google-chrome", "google-chrome-stable"):
        exe = shutil.which(bin_name)
        if exe:
            return [exe, *flags]
    if shutil.which("flatpak"):
        return ["flatpak", "run", f"--filesystem={tmp_dir}", "org.chromium.Chromium", *flags]
    raise RuntimeError("No Chromium/Chrome binary found to render the Stone hero brand assets.")


def render_asset(tmp: Path, name: str, html: str, w: int, h: int, outputs: list[Path], scale: int = 2) -> None:
    html_path = tmp / f"{name}.html"
    raw_png = tmp / f"{name}_raw.png"
    html_path.write_text(html, encoding="utf-8")
    cmd = find_browser_cmd(tmp, raw_png, html_path, w, h, scale=scale)
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    im = Image.open(raw_png).convert("RGB")
    if im.size != (w, h):
        im = im.resize((w, h), Image.Resampling.LANCZOS)
    meta = PngImagePlugin.PngInfo()
    meta.add_text(
        "Description",
        "Stone 0.2.0 — Welcome to the New Stone Age. Pure self-hosted systems language (0 .rs, 0 .c, 0 .h). "
        "Honest disclosure: pure-Stone cryptography passes NIST KATs, live HTTPS interop, and sanitizers; "
        "an independent third-party human cryptographic audit is pending (SECURITY.md).",
    )
    for out in outputs:
        out.parent.mkdir(parents=True, exist_ok=True)
        im.save(out, format="PNG", pnginfo=meta, optimize=True)
        print(f"Wrote {out.relative_to(ROOT)} ({im.size[0]}x{im.size[1]} RGB, {out.stat().st_size} B)")


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="stone-brand-") as td:
        tmp = Path(td)
        render_asset(
            tmp,
            "og_1200x630",
            hero_card_html(1200, 630),
            1200,
            630,
            [
                ROOT / "promo/media-kit/stone_og_card_1200x630.png",
                ROOT / "promo/astra-gtm/assets/astra_og_1200x630.png",
            ],
        )
        render_asset(
            tmp,
            "github_social_1280x640",
            hero_card_html(1280, 640),
            1280,
            640,
            [ROOT / "promo/media-kit/stone_github_social_1280x640.png"],
        )
        render_asset(
            tmp,
            "avatar_1024x1024",
            avatar_html(),
            1024,
            1024,
            [ROOT / "promo/media-kit/stone_avatar_1024x1024.png"],
            scale=1,
        )
        render_asset(
            tmp,
            "x_banner_1500x500",
            x_banner_html(),
            1500,
            500,
            [ROOT / "promo/media-kit/stone_x_banner_1500x500.png"],
        )


if __name__ == "__main__":
    main()
