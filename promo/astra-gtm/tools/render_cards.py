"""Render the Stone 0.2.0 editorial visual plates with Pillow and local fonts.

Deterministic 3x supersampled Swiss-editorial plates for Stone 0.2.0.
Outputs all 8 launch/GTM/media-kit PNGs without modifying any .md, .html, .mp4, or .stone files.
"""
from __future__ import annotations

import argparse
from functools import lru_cache
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps, PngImagePlugin

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parents[1]
PROMO = ROOT / "promo"
ASTRA_OUT = HERE / "assets"
MEDIA_OUT = PROMO / "media-kit"
PETRA = ROOT / "assets/showcase"

DEFAULT_BACKDROP = Path(
    "/home/bazzite/.t3/userdata/providers/antigravity/"
    "ac0a3dfd6dddb20962cecff6ee5fe65e19d3923be20e52c5ab52ff877f7e4c32/"
    "antigravity-acp/brain/f20c28cd-6b5b-495e-a981-c73772180501/"
    "stone_hero_background_v2_1798396964502.jpg"
)

FONTS = Path("/usr/share/fonts")
FACES = {
    "serif": "stix-fonts/STIXTwoText-Regular.otf",
    "serif_med": "stix-fonts/STIXTwoText-Medium.otf",
    "serif_semi": "stix-fonts/STIXTwoText-SemiBold.otf",
    "serif_bold": "stix-fonts/STIXTwoText-Bold.otf",
    "italic": "stix-fonts/STIXTwoText-Italic.otf",
    "mono": "adwaita-mono-fonts/AdwaitaMono-Regular.ttf",
    "mono_bold": "adwaita-mono-fonts/AdwaitaMono-Bold.ttf",
    "body": "lato-fonts/Lato-Regular.ttf",
    "body_med": "lato-fonts/Lato-Medium.ttf",
    "body_semi": "lato-fonts/Lato-Semibold.ttf",
    "body_bold": "lato-fonts/Lato-Bold.ttf",
}

# Canonical Stone brand palette (BRAND_GUIDELINES.md)
INK = "#0B0E1D"        # Obsidian Slate
SLATE = "#131830"      # Masonry Slate
SLATE_ALT = "#0F1426"  # Deep Slate inset
MILK = "#F6F1E6"       # Raw Limestone
SAND = "#DFD7C5"       # Carved Stone
GOLD = "#E2B64C"       # Chiseled Gold
AMBER = "#F1CE78"      # Warm Gold highlight
OK = "#5FD394"         # Verified Emerald (factual pass states only)
SUB = "#A7B1C4"        # Secondary cool slate text (WCAG AA+ on INK/SLATE)
DIM = "#768097"        # Drafting ticks / muted labels
HAIR = "#262E46"       # Hairline structural borders
GRID = "#141A2E"       # Subtle drafting grid
GOLD_DIM = "#5E4C28"   # Architectural gold hairline
GOLD_ARC = "#2D271C"   # Subtle drafting compass arc

# Neutral benchmark baseline palette (matte, restrained)
BAR_CPP = "#8695B2"    # C++20 -O3
BAR_BLOOD = "#B98352"  # blood-kicad-cli 10.99
BAR_KICAD = "#5A637A"  # kicad-cli 10.0.9

AUDIT_META = (
    "Stone 0.2.0 (100% pure self-hosted compiler and freestanding runtime, 0 .rs / 0 .c / 0 .h, "
    "double 3-way LLVM 23 IR fixed point). Zero OpenSSL / zero libzstd; 2,695.44 MiB/s AES-NI, "
    "NIST KATs, live PQ-TLS 1.3 interop, 55/55 zstd interop, 1.01 s 1BRC #1, and ASan+LSan+UBSan clean. "
    "Independent third-party human cryptographic audit pending."
)

AA = 3


@lru_cache(maxsize=120)
def face(style: str, size: float) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONTS / FACES[style]), round(size * AA))


def hex_rgb(color: str) -> tuple[int, int, int]:
    c = color.lstrip("#")
    return (int(c[0:2], 16), int(c[2:4], 16), int(c[4:6], 16))


def lerp_rgb(a: str, b: str, t: float) -> tuple[int, int, int]:
    ra, ga, ba = hex_rgb(a)
    rb, gb, bb = hex_rgb(b)
    return (
        round(ra + (rb - ra) * t),
        round(ga + (gb - ga) * t),
        round(ba + (bb - ba) * t),
    )


def smoothstep(edge0: float, edge1: float, x: float) -> float:
    if edge1 == edge0:
        return 1.0 if x >= edge1 else 0.0
    t = max(0.0, min(1.0, (x - edge0) / (edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


class Plate:
    """3x supersampled architectural plate with strict text-box collision checks."""

    def __init__(self, w: int, h: int, bg: str = INK):
        self.w = w
        self.h = h
        self.canvas = Image.new("RGB", (w * AA, h * AA), bg)
        self.draw = ImageDraw.Draw(self.canvas)
        self.labels: list[tuple[str, tuple[float, float, float, float]]] = []
        self.rules: list[tuple[float, float, float]] = []

    def drafting_bg(self, grid_step: int = 80, arcs: bool = True) -> None:
        """Render a matte Obsidian Slate drafting sheet with subtle grid & compass arcs."""
        # Subtle matte vertical tonal lift near top-left (restrained, no neon glow)
        grad = Image.new("RGB", (1, self.h))
        gpx = grad.load()
        for y in range(self.h):
            t = y / max(1, self.h - 1)
            gpx[0, y] = lerp_rgb("#0E1326", INK, min(1.0, t * 1.15))
        self.canvas.paste(grad.resize((self.w * AA, self.h * AA), Image.Resampling.BILINEAR))
        self.draw = ImageDraw.Draw(self.canvas)

        # Hairline architectural grid
        for x in range(grid_step, self.w, grid_step):
            self.draw.line((x * AA, 0, x * AA, self.h * AA), GRID, max(1, AA // 2))
        for y in range(grid_step, self.h, grid_step):
            self.draw.line((0, y * AA, self.w * AA, y * AA), GRID, max(1, AA // 2))

        # Subtle drafting registration ticks at selected intersections
        tick = 4
        for x in range(grid_step * 2, self.w - grid_step, grid_step * 4):
            for y in range(grid_step * 2, self.h - grid_step, grid_step * 4):
                self.draw.line(((x - tick) * AA, y * AA, (x + tick) * AA, y * AA), "#202840", AA)
                self.draw.line((x * AA, (y - tick) * AA, x * AA, (y + tick) * AA), "#202840", AA)

        if arcs:
            # Subtle hairline compass arcs in top-right and bottom-left corners
            cx, cy = self.w - 40, -20
            for r in (220, 340):
                box = ((cx - r) * AA, (cy - r) * AA, (cx + r) * AA, (cy + r) * AA)
                self.draw.ellipse(box, outline=GOLD_ARC, width=AA)
            bx, by = 40, self.h + 40
            for r in (200, 310):
                box = ((bx - r) * AA, (by - r) * AA, (bx + r) * AA, (by + r) * AA)
                self.draw.ellipse(box, outline="#181F36", width=AA)

    def apply_keystone_backdrop(
        self,
        backdrop_path: Path,
        shift_x: int,
        fade_start: float,
        fade_end: float,
        right_opacity: float = 0.88,
    ) -> None:
        """Composite the architectural limestone keystone backdrop onto Obsidian Slate."""
        if not backdrop_path.is_file():
            self.drafting_bg()
            return

        src = Image.open(backdrop_path).convert("RGB")
        sw, sh = src.size
        target_h = self.h * AA
        target_w = round(sw * (target_h / sh))
        scaled = src.resize((target_w, target_h), Image.Resampling.LANCZOS)

        # Paste shifted left on Obsidian Slate canvas
        self.canvas.paste(scaled, (round(shift_x * AA), 0))

        # Build smooth horizontal + subtle top/bottom edge veil into INK (#0B0E1D)
        # so text on the right plane has >15:1 contrast with no visible photo edge.
        photo_right_edge = (shift_x + target_w / AA) / self.w
        veil_1d = Image.new("L", (self.w, 1))
        vpx = veil_1d.load()
        for x in range(self.w):
            nx = x / self.w
            # Primary smooth fade across the middle transition zone
            a_mid = right_opacity * smoothstep(fade_start, fade_end, nx)
            # Smooth blend to 1.0 before the shifted photo ends
            a_edge = smoothstep(photo_right_edge - 0.14, photo_right_edge - 0.01, nx)
            alpha = max(a_mid, a_edge)
            vpx[x, 0] = round(255 * min(1.0, alpha))

        veil_mask = veil_1d.resize((self.w * AA, self.h * AA), Image.Resampling.BILINEAR)
        ink_layer = Image.new("RGB", (self.w * AA, self.h * AA), INK)
        self.canvas = Image.composite(ink_layer, self.canvas, veil_mask)

        # Subtle vertical edge darkening for top header & bottom footer legibility
        v_1d = Image.new("L", (1, self.h))
        vv = v_1d.load()
        for y in range(self.h):
            ny = y / self.h
            top_v = 0.52 * (1.0 - smoothstep(0.0, 0.14, ny))
            bot_v = 0.58 * smoothstep(0.84, 1.0, ny)
            vv[0, y] = round(255 * max(top_v, bot_v))
        v_mask = v_1d.resize((self.w * AA, self.h * AA), Image.Resampling.BILINEAR)
        self.canvas = Image.composite(ink_layer, self.canvas, v_mask)
        self.draw = ImageDraw.Draw(self.canvas)

        # Delicate drafting arcs & grid over the right dark zone to unify the whole plate
        cx, cy = self.w - 30, -10
        for r in (210, 325):
            box = ((cx - r) * AA, (cy - r) * AA, (cx + r) * AA, (cy + r) * AA)
            self.draw.ellipse(box, outline="#24221F", width=AA)

    def measure(self, string: str, style: str, size: float) -> tuple[float, float]:
        font = face(style, size)
        l, t, r, b = self.draw.textbbox((0, 0), string, font=font)
        return ((r - l) / AA, (b - t) / AA)

    def text(
        self,
        x: float,
        top: float,
        string: str,
        style: str,
        size: float,
        color: str,
        limit: float | None = None,
        right: bool = False,
        center: bool = False,
    ) -> float:
        font = face(style, size)
        l, t, r, b = self.draw.textbbox((0, 0), string, font=font)
        width = (r - l) / AA
        height = (b - t) / AA
        if right:
            x -= width
        elif center:
            x -= width / 2.0
        if limit is not None and width > limit:
            raise ValueError(f"{string!r} needs {width:.1f}px, available {limit}px")
        box = (x, top, x + width, top + height)
        margin = 12
        if not (margin <= x and margin <= top and box[2] <= self.w - margin and box[3] <= self.h - margin):
            raise ValueError(f"{string!r} exceeds safe area {box} on {self.w}x{self.h}")
        for label, (x0, y0, x1, y1) in self.labels:
            if max(x, x0) < min(box[2], x1) + 2 and max(top, y0) < min(box[3], y1) + 2:
                raise ValueError(f"Overlapping labels {label!r} {x0,y0,x1,y1} / {string!r} {box}")
        self.labels.append((string, box))
        self.draw.text((round(x * AA) - l, round(top * AA) - t), string, font=font, fill=color)
        return width

    def tracked_text(
        self,
        x: float,
        top: float,
        string: str,
        style: str,
        size: float,
        color: str,
        tracking: float = 2.0,
        limit: float | None = None,
        right: bool = False,
    ) -> float:
        """Draw crisp letter-spaced uppercase editorial eyebrows."""
        font = face(style, size)
        # Measure glyph advances + total ink box
        advances = [self.draw.textlength(ch, font=font) / AA for ch in string]
        total_w = sum(advances) + tracking * max(0, len(string) - 1)
        _, t_ref, _, b_ref = self.draw.textbbox((0, 0), string, font=font)
        height = (b_ref - t_ref) / AA
        if right:
            x -= total_w
        if limit is not None and total_w > limit:
            raise ValueError(f"Tracked {string!r} needs {total_w:.1f}px, available {limit}px")
        box = (x, top, x + total_w, top + height)
        margin = 12
        if not (margin <= x and margin <= top and box[2] <= self.w - margin and box[3] <= self.h - margin):
            raise ValueError(f"Tracked {string!r} exceeds safe area {box}")
        for label, (x0, y0, x1, y1) in self.labels:
            if max(x, x0) < min(box[2], x1) + 2 and max(top, y0) < min(box[3], y1) + 2:
                raise ValueError(f"Overlapping tracked labels {label!r} / {string!r}")
        self.labels.append((string, box))
        cx = x
        for ch, adv in zip(string, advances):
            self.draw.text((round(cx * AA), round(top * AA) - t_ref), ch, font=font, fill=color)
            cx += adv + tracking
        return total_w

    def line(self, x: float, y: float, u: float, v: float, color: str, width: float = 1.0, check: bool = True) -> None:
        self.draw.line((round(x * AA), round(y * AA), round(u * AA), round(v * AA)), color, max(1, round(width * AA)))
        if check and abs(y - v) < 0.01:
            self.rules.append((min(x, u), max(x, u), y))

    def rect(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        fill: str | None = None,
        outline: str | None = None,
        radius: float = 0.0,
        width: float = 1.0,
    ) -> None:
        box = (round(x * AA), round(y * AA), round((x + w) * AA), round((y + h) * AA))
        if radius > 0:
            self.draw.rounded_rectangle(box, radius=round(radius * AA), fill=fill, outline=outline, width=max(1, round(width * AA)))
        else:
            self.draw.rectangle(box, fill=fill, outline=outline, width=max(1, round(width * AA)))

    def panel(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        fill: str = SLATE,
        outline: str = HAIR,
        radius: float = 8.0,
        top_accent: str | None = None,
        left_accent: str | None = None,
    ) -> None:
        self.rect(x, y, w, h, fill=fill, outline=outline, radius=radius, width=1.0)
        if top_accent:
            inset = max(4.0, radius - 1.0)
            self.rect(x + inset, y + 0.8, w - 2.0 * inset, 2.6, fill=top_accent, radius=1.2)
        if left_accent:
            inset = max(8.0, radius + 2.0)
            self.rect(x + 1.0, y + inset, 3.2, h - 2.0 * inset, fill=left_accent, radius=1.5)

    def dot(self, cx: float, cy: float, r: float, color: str) -> None:
        self.draw.ellipse(
            (round((cx - r) * AA), round((cy - r) * AA), round((cx + r) * AA), round((cy + r) * AA)),
            fill=color,
        )

    def arrow(self, x0: float, y0: float, x1: float, y1: float, color: str = GOLD, width: float = 2.0, head: float = 8.0) -> None:
        self.draw.line((round(x0 * AA), round(y0 * AA), round(x1 * AA), round(y1 * AA)), color, max(1, round(width * AA)))
        ang = math.atan2(y1 - y0, x1 - x0)
        p1 = (round((x1 - head * math.cos(ang - 0.45)) * AA), round((y1 - head * math.sin(ang - 0.45)) * AA))
        p2 = (round((x1 - head * math.cos(ang + 0.45)) * AA), round((y1 - head * math.sin(ang + 0.45)) * AA))
        self.draw.polygon([(round(x1 * AA), round(y1 * AA)), p1, p2], fill=color)

    def mark(self, x: float, y: float, w: float) -> None:
        """Render the canonical Stone keystone emblem matching assets/icon.svg."""
        s = w / 128.0

        def pt(px: float, py: float) -> tuple[float, float]:
            return ((x + px * s) * AA, (y + py * s) * AA)

        # Rounded slate tile + hairline blueprint border
        self.rect(x, y, w, w, fill="#11172C", outline="#283252", radius=24 * s, width=1.2)
        self.rect(x + 12 * s, y + 12 * s, w - 24 * s, w - 24 * s, fill=None, outline=GOLD_DIM, radius=14 * s, width=1.0)

        # Limestone trapezoid + shaded right bevel facet
        self.draw.polygon([pt(34, 28), pt(94, 28), pt(82, 100), pt(46, 100)], fill=MILK)
        self.draw.polygon([pt(64, 28), pt(94, 28), pt(82, 100), pt(64, 100)], fill="#C7BEAB")
        # Gold outline around trapezoid
        self.draw.line(
            [pt(34, 28), pt(94, 28), pt(82, 100), pt(46, 100), pt(34, 28)],
            fill=GOLD,
            width=max(2, round(2.4 * s * AA)),
            joint="curve",
        )
        # Paired geometric chevrons (obsidian upper, Chiseled Gold lower)
        self.draw.line(
            [pt(48, 55), pt(64, 44), pt(80, 55)],
            fill="#161C33",
            width=max(2, round(4.4 * s * AA)),
            joint="curve",
        )
        self.draw.line(
            [pt(51, 75), pt(64, 65), pt(77, 75)],
            fill=GOLD,
            width=max(2, round(3.6 * s * AA)),
            joint="curve",
        )

    def insert_image(
        self,
        src: Path | Image.Image,
        x: float,
        y: float,
        w: float,
        h: float,
        border_color: str | None = GOLD_DIM,
        centering: tuple[float, float] = (0.5, 0.5),
    ) -> None:
        img = Image.open(src).convert("RGB") if isinstance(src, Path) else src.convert("RGB")
        fitted = ImageOps.fit(img, (round(w * AA), round(h * AA)), method=Image.Resampling.LANCZOS, centering=centering)
        self.canvas.paste(fitted, (round(x * AA), round(y * AA)))
        if border_color:
            self.rect(x, y, w, h, fill=None, outline=border_color, width=1.2)

    def header_bar(self, subtitle_right: str, tag: str | None = None, y: float = 40, margin: float = 64) -> None:
        """Consistent top architectural identity lockup for 1600x900 data plates."""
        self.mark(margin, y, 44)
        self.tracked_text(margin + 58, y + 6, "STONE", "serif_semi", 30, MILK, tracking=2.6)
        self.text(margin + 190, y + 11, "0.2.0", "mono_bold", 19, AMBER)
        if tag:
            self.line(margin + 272, y + 8, margin + 272, y + 36, HAIR, 1.2, check=False)
            self.tracked_text(margin + 290, y + 13, tag, "mono_bold", 15, GOLD, tracking=2.2)
        self.tracked_text(self.w - margin, y + 14, subtitle_right, "mono", 14, SUB, tracking=1.6, right=True)
        self.line(margin, y + 58, self.w - margin, y + 58, HAIR, 1.0)

    def save(self, destinations: list[Path], title: str) -> None:
        for label, (x0, y0, x1, y1) in self.labels:
            for u, v, y in self.rules:
                if max(x0, u) < min(x1, v) and y0 - 2 < y < y1 + 2:
                    raise ValueError(f"Horizontal rule at y={y} intersects label {label!r} {(x0, y0, x1, y1)}")

        out_img = self.canvas.resize((self.w, self.h), Image.Resampling.LANCZOS)
        meta = PngImagePlugin.PngInfo()
        meta.add_itxt("Title", title)
        meta.add_itxt("Author", "ModularDevLabs / Stone")
        meta.add_itxt("Description", AUDIT_META)

        for dest in destinations:
            dest.parent.mkdir(parents=True, exist_ok=True)
            out_img.save(dest, format="PNG", pnginfo=meta, optimize=True)
            with Image.open(dest) as check_im:
                assert check_im.size == (self.w, self.h), f"Size mismatch: {check_im.size}"
                check_im.verify()
            size_kb = dest.stat().st_size / 1024.0
            rel = dest.relative_to(ROOT)
            print(f"OK  {str(rel):<58}  {self.w}x{self.h}  {size_kb:6.1f} KB  ({len(self.labels)} labels)")


# ---------------------------------------------------------------------------
# Plate 1: Launch Hero (1600x900) -> promo/stone_launch_hero.png + astra_hero_1600x900.png
# ---------------------------------------------------------------------------
def render_hero(backdrop: Path) -> None:
    p = Plate(1600, 900, INK)
    p.apply_keystone_backdrop(backdrop, shift_x=-108, fade_start=0.39, fade_end=0.60, right_opacity=0.86)

    # Top bar
    p.mark(68, 42, 44)
    p.tracked_text(126, 48, "STONE", "serif_semi", 30, MILK, tracking=2.6)
    p.text(258, 53, "0.2.0", "mono_bold", 19, AMBER)
    p.tracked_text(1532, 56, "MODULARDEVLABS   /   MIT LICENSE", "mono", 14, SUB, tracking=1.8, right=True)
    p.line(68, 102, 1532, 102, "#222A40", 1.0)

    # Right editorial typography plane (x = 696..1532, 836px wide, completely clear of limestone block)
    rx = 696
    rw = 836

    p.tracked_text(rx, 156, "SYSTEMS PROGRAMMING LANGUAGE", "mono_bold", 15, GOLD, tracking=2.4)

    # Monumental title (baseline-aligned STONE + 0.2)
    w_stone = p.text(rx - 4, 192, "STONE", "serif_bold", 104, MILK)
    p.text(rx + w_stone + 22, 193, "0.2", "serif", 102, GOLD)

    # Direct plainspoken subtitle
    p.text(rx, 314, "Pure self-hosted compiler & runtime.", "serif_med", 42, SAND, limit=rw)

    # Architectural gold rule with weighted leading accent
    p.line(rx, 386, rx + rw, 386, GOLD_DIM, 1.2)
    p.rect(rx, 384.5, 96, 3.0, fill=GOLD)

    # Structured 5-item telemetry grid (2x2 + full-width KiCad & targets highlight)
    col2 = rx + 430

    # Cell 1: Zero Rust / Zero C
    p.dot(rx + 6, 429, 4.5, OK)
    p.text(rx + 22, 415, "0 .rs · 0 .c · 0 .h", "mono_bold", 22, OK)
    p.text(rx + 22, 448, "100% Stone compiler + RT · 4.9 MB", "body", 18, SUB, limit=396)

    # Cell 2: Double 3-way LLVM 23 fixed point
    p.dot(col2 + 6, 429, 4.5, OK)
    p.text(col2 + 22, 415, "Double 3-way LLVM 23", "mono_bold", 22, MILK)
    p.text(col2 + 22, 448, "compiler + runtime seeds · 0 B diff", "mono", 14.5, OK, limit=384)

    p.line(rx, 488, rx + rw, 488, "#1F263B", 1.0)

    # Cell 3: 1BRC #1 Overall
    p.dot(rx + 6, 521, 4.5, GOLD)
    p.text(rx + 22, 507, "1.01 s 1BRC (#1)", "mono_bold", 22, AMBER)
    p.text(rx + 22, 540, "13.66 GB/s · 361 KiB · beats C++/Rust", "body", 17.5, SUB, limit=396)

    # Cell 4: Pure-Stone AES-NI + PQ-TLS + Zstd
    p.dot(col2 + 6, 521, 4.5, OK)
    p.text(col2 + 22, 507, "2,695 MiB/s AES-NI", "mono_bold", 22, OK)
    p.text(col2 + 22, 540, "Pure-Stone PQ-TLS 1.3 · 55/55 zstd", "body", 17.5, SUB, limit=384)

    p.line(rx, 580, rx + rw, 580, "#1F263B", 1.0)

    # Row 3: KiCad CLI + OpenGL 3.3 GUI + 5 targets highlight
    p.dot(rx + 6, 614, 4.5, GOLD)
    p.text(rx + 22, 600, "82.0 ms", "mono_bold", 23, AMBER)
    p.text(
        rx + 144,
        603,
        "KiCad DRC (451/451) · 325.5 ms OpenGL GUI (12.9×) · 5 zero-LLVM targets",
        "body_med",
        18,
        SAND,
        limit=rw - 146,
    )

    # Full-column aligned build command pill
    p.panel(rx, 668, rw, 62, fill=SLATE, outline=GOLD_DIM, radius=7, left_accent=GOLD)
    p.text(rx + 26, 687, "$", "mono_bold", 22, GOLD)
    p.text(rx + 56, 687, "sh bootstrap/build-standalone.sh", "mono", 22, MILK)
    p.tracked_text(rx + rw - 26, 692, "0 RUST · 0 C · LLVM 23", "mono_bold", 12, SUB, tracking=1.4, right=True)

    # Bottom footer rule and line
    p.line(68, 804, 1532, 804, "#222A40", 1.0)
    p.text(
        68,
        828,
        "8/8 tests/stone/ (38/38)  ·  65/65 canon+pkg  ·  100/100 hillclimb  ·  Zero GC",
        "body",
        18,
        SUB,
    )
    p.text(1532, 827, "github.com/ModularDevLabs/stone", "mono", 19, MILK, right=True)

    p.save(
        [PROMO / "stone_launch_hero.png", ASTRA_OUT / "astra_hero_1600x900.png"],
        "Stone 0.2.0 | Pure self-hosted systems language",
    )


# ---------------------------------------------------------------------------
# Plate 2: OpenGraph Social Card (1200x630) -> stone_og_card_1200x630.png + astra_og_1200x630.png
# ---------------------------------------------------------------------------
def render_og(backdrop: Path) -> None:
    p = Plate(1200, 630, INK)
    p.apply_keystone_backdrop(backdrop, shift_x=-76, fade_start=0.36, fade_end=0.56, right_opacity=0.88)

    rx = 486
    rw = 656

    # Top identity eyebrow on right column (high contrast even at small feed thumbnails)
    p.mark(rx, 58, 36)
    p.tracked_text(rx + 50, 67, "0 .RS · 0 .C · 0 .H   ·   MIT", "mono_bold", 14, AMBER, tracking=1.8)

    # Large bold display headline (baseline-aligned)
    w_s = p.text(rx - 3, 114, "STONE", "serif_bold", 90, MILK)
    p.text(rx + w_s + 18, 115, "0.2", "serif", 88, GOLD)

    # Crisp 2-line punchy subhead readable at small mobile previews
    p.text(rx, 224, "Pure self-hosted", "serif_med", 42, SAND)
    p.text(rx, 272, "compiler & runtime.", "italic", 44, AMBER)

    # Gold horizontal divider
    p.line(rx, 344, rx + rw, 344, GOLD_DIM, 1.2)
    p.rect(rx, 342.5, 84, 3.0, fill=GOLD)

    # Compact high-contrast metrics (2 clean rows with optically centered geometric dots)
    w1 = p.text(rx, 372, "0 Rust / 0 C", "mono_bold", 21, OK)
    p.dot(rx + w1 + 17, 382, 2.4, DIM)
    w2 = p.text(rx + w1 + 34, 372, "Double 3-way LLVM 23", "mono_bold", 21, MILK)
    p.dot(rx + w1 + 34 + w2 + 17, 382, 2.4, DIM)
    p.text(rx + w1 + 34 + w2 + 34, 372, "4.9 MB", "mono_bold", 21, AMBER)

    w3 = p.text(rx, 418, "1.01 s 1BRC #1", "mono_bold", 19, AMBER)
    p.dot(rx + w3 + 17, 427, 2.4, DIM)
    w4 = p.text(rx + w3 + 34, 418, "2,695 MiB/s AES-NI", "mono_bold", 19, OK)
    p.dot(rx + w3 + 34 + w4 + 17, 427, 2.4, DIM)
    p.text(rx + w3 + 34 + w4 + 34, 418, "82 ms DRC", "mono_bold", 19, SAND)

    # Command strip aligned to full right column width
    p.panel(rx, 480, rw, 56, fill=SLATE, outline=GOLD_DIM, radius=6, left_accent=GOLD)
    p.text(rx + 22, 497, "$", "mono_bold", 19, GOLD)
    p.text(rx + 46, 497, "sh bootstrap/build-standalone.sh", "mono", 19, MILK)
    p.tracked_text(rx + rw - 20, 501, "0 RUST · 0 C", "mono_bold", 11.5, SUB, tracking=1.4, right=True)

    # Bottom metadata anchored under keystone + right
    p.text(56, 566, "github.com/ModularDevLabs/stone", "mono", 16, SUB)
    p.text(1142, 566, "5 targets · 65/65 pkg · 100/100", "mono", 15, OK, right=True)

    p.save(
        [MEDIA_OUT / "stone_og_card_1200x630.png", ASTRA_OUT / "astra_og_1200x630.png"],
        "Stone 0.2.0 | Pure self-hosted systems language",
    )


# ---------------------------------------------------------------------------
# Plate 3: Architecture Diagram (1600x900) -> astra_architecture_card_1600x900.png
# ---------------------------------------------------------------------------
def render_architecture() -> None:
    p = Plate(1600, 900, INK)
    p.drafting_bg(grid_step=80, arcs=True)

    p.header_bar(
        "100% PURE STONE   ·   0 .RS / 0 .C / 0 .H   ·   100.00 / 100.00",
        tag="ARCHITECTURE",
        y=38,
    )

    # Headline row
    p.text(64, 118, "Compiler, freestanding runtime & dual backends", "serif_semi", 39, MILK)
    p.text(
        1536,
        134,
        "0 .rs · 0 .c · 0 .h in compiler, runtime & bootstrap",
        "body",
        18,
        SUB,
        right=True,
    )

    # Stage 1: Source & Language (x=64..424, y=194..728)
    s1x, s1y, s1w, s1h = 64, 194, 360, 534
    p.panel(s1x, s1y, s1w, s1h, fill=SLATE, outline=HAIR, top_accent=GOLD)
    p.tracked_text(s1x + 24, s1y + 22, "01  COMPILER & RUNTIME", "mono_bold", 14, GOLD, tracking=1.8)
    p.text(s1x + 24, s1y + 52, "compiler + runtime/", "mono_bold", 24, MILK)
    p.panel(s1x + 24, s1y + 94, s1w - 48, 36, fill=SLATE_ALT, outline="#244B3A", radius=5)
    p.dot(s1x + 42, s1y + 112, 4.0, OK)
    p.text(s1x + 56, s1y + 103, "6 + 14 Stone mods · 0 C / 0 Rust", "mono_bold", 13.5, OK)

    s1_rows = [
        ("Compiler", "compiler-stone/ (6 pure-Stone modules)"),
        ("Runtime", "runtime/ (14 freestanding Stone modules)"),
        ("Effects", "0/1/multi-shot effect / perform / handle"),
        ("Ownership", "Linear types, zero lifetimes + extern \"C\""),
        ("Crypto/Zstd", "2,695 MiB/s AES-NI · PQ-TLS · 55/55 zstd"),
        ("Test suites", "8/8 tests/stone/ (38/38 + 3/3 verify)"),
    ]
    ry = s1y + 150
    for idx, (k, v) in enumerate(s1_rows):
        p.text(s1x + 24, ry, k, "mono_bold", 14.5, AMBER)
        p.text(s1x + 24, ry + 20, v, "body", 16.5, SAND, limit=s1w - 48)
        if idx < len(s1_rows) - 1:
            p.line(s1x + 24, ry + 45, s1x + s1w - 24, ry + 45, "#1E253B", 1.0)
        ry += 52

    p.line(s1x + 24, s1y + 476, s1x + s1w - 24, s1y + 476, "#242C44", 1.0)
    p.dot(s1x + 30, s1y + 501, 4.0, OK)
    p.text(s1x + 44, s1y + 491, "65/65 canon/ + pkg/ passing", "mono_bold", 14.5, OK)

    # Arrow Stage 1 -> Stage 2
    p.arrow(s1x + s1w + 6, 461, s1x + s1w + 46, 461, color=GOLD, width=2.2, head=9.0)

    # Stage 2: Static Verification (x=476..864, y=194..728)
    s2x, s2y, s2w, s2h = 476, 194, 388, 534
    p.panel(s2x, s2y, s2w, s2h, fill=SLATE, outline=GOLD_DIM, top_accent=GOLD)
    p.tracked_text(s2x + 24, s2y + 22, "02  STATIC VERIFICATION", "mono_bold", 14, GOLD, tracking=1.8)
    p.text(s2x + 24, s2y + 50, "Demonstratio & verify", "serif_semi", 30, MILK)

    sub_cards = [
        (
            "Demonstratio Prover",
            "Static bounds & division proofs",
            "Refines preconditions before IR lowering",
            GOLD,
        ),
        (
            "Ownership & Effect Checker",
            "Linear resource safety, zero lifetimes",
            "Typed 0/1/multi-shot effect handlers",
            AMBER,
        ),
        (
            "BFS verify Model Checker",
            "Exhaustive state-space verification",
            "Compile-time transition checks",
            OK,
        ),
    ]
    cy = s2y + 108
    for title, l1, l2, acc in sub_cards:
        p.panel(s2x + 22, cy, s2w - 44, 114, fill=SLATE_ALT, outline="#242C44", radius=6, left_accent=acc)
        p.text(s2x + 42, cy + 16, title, "body_bold", 19, MILK)
        p.text(s2x + 42, cy + 47, l1, "body", 17, SAND, limit=s2w - 76)
        p.text(s2x + 42, cy + 75, l2, "body", 16, SUB, limit=s2w - 76)
        cy += 128

    p.dot(s2x + 30, s2y + 501, 4.0, OK)
    p.text(s2x + 44, s2y + 491, "ASan + LSan + UBSan clean (0 leaks)", "mono_bold", 14, OK)

    # Fork arrows from Stage 2 -> Backend A (top) and Backend B (bottom)
    fx0 = s2x + s2w + 6
    fmid = fx0 + 20
    fx1 = 920
    p.line(fx0, 461, fmid, 461, GOLD, 2.2, check=False)
    p.line(fmid, 304, fmid, 588, GOLD, 2.2, check=False)
    p.arrow(fmid, 304, fx1 - 4, 304, color=GOLD, width=2.2, head=9.0)
    p.arrow(fmid, 588, fx1 - 4, 588, color=GOLD, width=2.2, head=9.0)

    # Backend A: Double 3-Way Direct LLVM 23 IR (x=920..1536, y=194..420)
    b1x, b1y, b1w, b1h = 920, 194, 616, 226
    p.panel(b1x, b1y, b1w, b1h, fill=SLATE, outline=HAIR, top_accent=OK)
    p.tracked_text(b1x + 24, b1y + 20, "03A  DOUBLE 3-WAY LLVM 23 IR BACKEND", "mono_bold", 14, GOLD, tracking=1.6)
    p.text(b1x + b1w - 24, b1y + 19, "0 B DIFF", "mono_bold", 15, OK, right=True)

    b1_rows = [
        ("Compiler seed", "20,175,714 B · 859 fns · SHA 2cf13bd2...", OK),
        ("Runtime seed", "4,255,298 B · 928 fns · SHA 3b5393ef...", OK),
        ("3-OS RT seeds", "Linux 603K · macOS 598/603K · Win 608K", SAND),
        ("Stripped bin", "4.9 MB (9.2× smaller than blood 0.0.20)", AMBER),
    ]
    ry = b1y + 58
    for label, val, col in b1_rows:
        p.text(b1x + 24, ry, label, "body", 16, SUB)
        p.text(b1x + 194, ry, val, "mono", 15, col, limit=b1w - 216)
        ry += 38

    # Backend B: 5 Live-Verified Zero-LLVM Targets (x=920..1536, y=444..728)
    b2x, b2y, b2w, b2h = 920, 444, 616, 284
    p.panel(b2x, b2y, b2w, b2h, fill=SLATE, outline=GOLD_DIM, top_accent=GOLD)
    p.tracked_text(b2x + 24, b2y + 20, "03B  5 LIVE-VERIFIED ZERO-LLVM TARGETS", "mono_bold", 14, AMBER, tracking=1.6)
    p.text(
        b2x + 24,
        b2y + 47,
        "env -i · zero clang/gcc/ld/link.exe/Xcode · f64, structs, Vec<i64>",
        "mono",
        13.5,
        SUB,
        limit=b2w - 48,
    )
    p.line(b2x + 24, b2y + 74, b2x + b2w - 24, b2y + 74, "#232B42", 1.0)

    targets = [
        ("Linux x86_64", "ELF64", "2,081 B", "hello 1,598 B · live exit 0"),
        ("Linux ARM64", "ELF64", "2,920 B", "qemu-aarch64 · 0 bad ops"),
        ("Win11 x86_64", "PE32+", "3,072 B", "Win11 26300 · exit 0"),
        ("macOS x86_64", "Mach-O", "4,244 B", "macOS 26.7.4 · codesign ok"),
        ("macOS ARM64", "Mach-O", "16,628 B", "codesign ok · 4/4 SHA-256"),
    ]
    ry = b2y + 88
    for os_arch, fmt, sz, proof in targets:
        p.text(b2x + 24, ry, os_arch, "body_bold", 16, MILK)
        p.text(b2x + 162, ry + 1, fmt, "mono", 14, SUB)
        p.text(b2x + 318, ry + 1, sz, "mono_bold", 15, AMBER, right=True)
        p.text(b2x + 340, ry + 1, proof, "mono", 13.5, OK, limit=b2w - 362)
        ry += 38

    # Bottom honest-boundary strip (y=754..864)
    p.line(64, 756, 1536, 756, GOLD_DIM, 1.2)
    p.tracked_text(64, 778, "BOOTSTRAP", "mono_bold", 14, AMBER, tracking=1.6)
    p.tracked_text(64, 804, "& AUDIT", "mono_bold", 14, AMBER, tracking=1.6)
    p.text(
        220,
        774,
        "Seeds: 100% pure LLVM 23 IR (stonec_seed.ll.gz 2.1 MB + 5 OS runtime seeds 598–608 KB). Zero .rs, zero .c, zero .h in compiler, runtime & bootstrap.",
        "body",
        17.5,
        SAND,
        limit=1316,
    )
    p.text(
        220,
        806,
        "Crypto & Zstd: 100% pure Stone (runtime/crypto+zstd.stone) · 2,695.44/3,246.39 MiB/s AES-NI · PQ-TLS 1.3 · 55/55 zstd. Independent third-party human crypto audit pending.",
        "body",
        16.5,
        SUB,
        limit=1316,
    )

    p.save(
        [ASTRA_OUT / "astra_architecture_card_1600x900.png"],
        "Stone 0.2.0 | Pure self-hosted compiler architecture and 5 zero-LLVM native targets",
    )


# ---------------------------------------------------------------------------
# Plate 4: Stone 0.2.0 Release Card (1600x900) -> promo/stone_announcement_card.png
# ---------------------------------------------------------------------------
def render_announcement() -> None:
    p = Plate(1600, 900, INK)
    p.drafting_bg(grid_step=80, arcs=True)

    p.header_bar(
        "RELEASE 0.2.0   ·   MIT   ·   github.com/ModularDevLabs/stone",
        tag="VERIFIED RELEASE",
        y=38,
    )

    p.text(64, 114, "Stone 0.2.0: 100% pure self-hosted compiler & runtime", "serif_semi", 42, MILK)

    # 2x2 Quadrant Grid (each card 724x270, 24px gap)
    cw, ch = 724, 270
    gap = 24
    x_left, x_right = 64, 64 + cw + gap
    y_top, y_bot = 188, 188 + ch + gap

    quads = [
        (
            x_left,
            y_top,
            "01",
            "Double 3-Way LLVM 23 Fixed Point",
            "0 .rs · 0 .c · 0 .h",
            OK,
            "4.9 MB",
            AMBER,
            [
                ("Compiler seed", "2.1 MB gz (20.18 MB raw, 859 fns) · 2cf13bd2..."),
                ("Runtime seed", "603 KB gz (4.26 MB raw, 928 fns) · 3b5393ef..."),
                ("3-OS RT seeds", "Linux 603K · macOS 598/603K · Win 608K · 0 B diff"),
                ("Footprint & gates", "4.9 MB (9.2× < blood) · 8/8 suites · 65/65 pkg"),
            ],
        ),
        (
            x_right,
            y_top,
            "02",
            "1BRC #1 & 5 Zero-LLVM Targets",
            "1.01 s 1BRC #1",
            AMBER,
            "5 targets",
            OK,
            [
                ("1BRC (1B rows)", "1.01 s median (1.00 s min) · 13.66 GB/s · 361 KiB"),
                ("1BRC rivals", "Beats C++20 1.166 s · Rust 1.526 s · DuckDB 12.79 s"),
                ("Zero-LLVM ELF/PE", "Linux x64 2,081 B · ARM64 2,920 B · Win11 3,072 B"),
                ("Zero-LLVM macOS", "x86_64 4,244 B · ARM64 16,628 B · env -i codesign"),
            ],
        ),
        (
            x_left,
            y_bot,
            "03",
            "KiCad 10 CLI/FFI & OpenGL GUI",
            "82.0 ms DRC",
            OK,
            "325.5 ms GUI",
            AMBER,
            [
                ("Headless CLI/FFI", "81.97 ms T3 DRC · 11.10 ms T4 ERC · 46.68 MB RSS"),
                ("OpenGL 3.3 GUI", "325.5 ms open+DRC+frame (12.9× vs KiCad 4.20 s)"),
                ("Stripped sizes", "965 KB CLI · 378 KB .so · 973 KB OpenGL GUI"),
                ("Effects & prover", "Multi-shot effects · Demonstratio · 3/3 BFS verify"),
            ],
        ),
        (
            x_right,
            y_bot,
            "04",
            "Pure-Stone AES-NI, PQ-TLS & Zstd",
            "2,695 MiB/s",
            AMBER,
            "3,246 dec",
            OK,
            [
                ("AES-NI + PCLMUL", "2,695.44 enc / 3,246.39 MiB/s dec (2.7× prior C)"),
                ("Zero C crypto deps", "0 OpenSSL · 0 libzstd · runtime/crypto+zstd.stone"),
                ("Live PQ-TLS 1.3", "ML-KEM-768 · example.com (200) · cloudflare (301)"),
                ("Zstd & sanitizers", "55/55 zstd CLI (-1..-19) · ASan+LSan+UBSan clean"),
            ],
        ),
    ]

    for qx, qy, num, title, m1, c1, m2, c2, rows in quads:
        p.panel(qx, qy, cw, ch, fill=SLATE, outline=HAIR, top_accent=GOLD)
        p.text(qx + 24, qy + 22, num, "mono_bold", 16, GOLD)
        p.text(qx + 60, qy + 16, title, "serif_semi", 26, MILK)

        # Big headline metric strip inside card
        p.panel(qx + 24, qy + 58, cw - 48, 46, fill=SLATE_ALT, outline="#212942", radius=6)
        p.text(qx + 42, qy + 68, m1, "mono_bold", 24, c1)
        p.text(qx + cw - 42, qy + 69, m2, "mono_bold", 22, c2, right=True)

        ry = qy + 122
        for k, v in rows:
            p.text(qx + 24, ry, k, "body_bold", 15, SUB)
            p.text(qx + 202, ry, v, "body", 16, SAND, limit=cw - 224)
            ry += 34

    # Footer bar with build command + honest limits
    p.line(64, 778, 1536, 778, GOLD_DIM, 1.2)
    p.panel(64, 798, 460, 56, fill=SLATE, outline=GOLD_DIM, radius=6, left_accent=GOLD)
    p.text(86, 815, "$", "mono_bold", 18, GOLD)
    p.text(108, 815, "sh bootstrap/build-standalone.sh", "mono", 18, MILK)

    p.text(
        556,
        801,
        "Pure-Stone stack: compiler-stone/ (6 mods) + runtime/ (14 freestanding mods) — 0 .rs, 0 .c, 0 .h in compiler, runtime & bootstrap.",
        "body",
        16,
        SAND,
        limit=980,
    )
    p.text(
        556,
        831,
        "Audit status: NIST KATs, live PQ-TLS 1.3, 55/55 zstd & sanitizers pass; independent third-party human crypto audit pending (SECURITY.md).",
        "body",
        15.5,
        SUB,
        limit=980,
    )

    p.save(
        [PROMO / "stone_announcement_card.png"],
        "Stone 0.2.0 | Verified compiler, native targets, effects, and PQ-TLS release summary",
    )


# ---------------------------------------------------------------------------
# Plate 5: KiCad 10 Benchmark Card (1600x900) -> promo/stone_kicad_benchmark_card.png
# ---------------------------------------------------------------------------
def _draw_hbar_panel(
    p: Plate,
    x: float,
    y: float,
    w: float,
    h: float,
    title: str,
    axis_tag: str,
    rows: list[tuple[str, float, str, str, str | None]],
    log_scale: bool,
    v_min: float,
    v_max: float,
    ticks: list[tuple[float, str]],
    subnote: str | None = None,
) -> None:
    p.panel(x, y, w, h, fill=SLATE, outline=HAIR, top_accent=GOLD)
    p.text(x + 24, y + 16, title, "serif_semi", 23, MILK)
    p.tracked_text(x + w - 24, y + 22, axis_tag, "mono_bold", 12.5, SUB, tracking=1.4, right=True)
    if subnote:
        p.text(x + 24, y + 46, subnote, "mono", 12.5, SUB)

    # Bar plot geometry
    label_x = x + 24
    track_x = x + 196
    track_w = 296
    val_x = track_x + track_w + 18
    plot_top = y + (74 if subnote else 62)
    plot_bot = y + h - 36

    def map_x(val: float) -> float:
        if log_scale:
            t = (math.log10(val) - math.log10(v_min)) / (math.log10(v_max) - math.log10(v_min))
        else:
            t = (val - v_min) / (v_max - v_min)
        return track_x + max(0.03, min(1.0, t)) * track_w

    # Vertical reference gridlines & tick labels
    for tv, tlabel in ticks:
        tx = map_x(tv) if (not log_scale and tv > 0) or log_scale else track_x
        p.line(tx, plot_top - 4, tx, plot_bot + 3, "#20273E", 1.0, check=False)
        p.text(tx, plot_bot + 10, tlabel, "mono", 12, DIM, center=True)

    row_step = (plot_bot - plot_top) / max(1, len(rows))
    bar_h = min(24.0, row_step * 0.56)

    for idx, (name, val, readout, color, badge) in enumerate(rows):
        cy = plot_top + idx * row_step + row_step / 2.0
        by = cy - bar_h / 2.0

        # Name label
        p.text(label_x, cy - 8, name, "body_bold" if idx == 0 else "body", 15.5, MILK if idx == 0 else SAND)

        # Track background
        p.rect(track_x, by, track_w, bar_h, fill=SLATE_ALT, radius=3)

        # Value bar
        bx1 = map_x(val)
        bw = max(8.0, bx1 - track_x)
        p.rect(track_x, by, bw, bar_h, fill=color, radius=3)

        # Readout text to the right of track
        p.text(val_x, cy - 8, readout, "mono_bold" if idx == 0 else "mono", 14.5, AMBER if idx == 0 else SUB)
        if badge:
            p.text(x + w - 24, cy - 8, badge, "mono_bold", 14, OK, right=True)


def render_kicad_benchmark() -> None:
    p = Plate(1600, 900, INK)
    p.drafting_bg(grid_step=80, arcs=True)

    p.header_bar(
        "KICAD 10 CLI/FFI + OPENGL 3.3 GUI   ·   LOWER IS BETTER",
        tag="PORTS / STONE-KICAD",
        y=38,
    )

    p.text(64, 110, "stone-kicad vs C++20, Blood, and KiCad 10", "serif_semi", 40, MILK)
    p.text(
        64,
        158,
        "Headless CLI/FFI (zones, .kicad_dru, STEP/VRML) + native OpenGL 3.3 Desktop GUI (325.5 ms open+DRC+first frame · 12.9× KiCad).",
        "body",
        18.5,
        SAND,
        limit=1472,
    )

    cw, ch = 724, 274
    gap = 24
    xl, xr = 64, 64 + cw + gap
    yt, yb = 200, 200 + ch + gap

    # Panel 1: T3 DRC 16T (100k segs) - log10 scale
    _draw_hbar_panel(
        p,
        xl,
        yt,
        cw,
        ch,
        "T3 DRC 16T (100k segments)",
        "LOG10 SCALE · MS",
        [
            ("stone-kicad", 82.0, "82.0 ms", GOLD, "451/451"),
            ("C++20 -O3", 160.6, "160.6 ms  (2.09×)", BAR_CPP, None),
            ("blood-kicad 10.99", 503.6, "503.6 ms  (6.14×)", BAR_BLOOD, None),
            ("kicad-cli 10.0.9", 6194.0, "6,194 ms  (75.6×)", BAR_KICAD, None),
        ],
        log_scale=True,
        v_min=10.0,
        v_max=10000.0,
        ticks=[(10, "10"), (100, "100"), (1000, "1k"), (10000, "10k")],
        subnote="default: 76.9 ms  ·  --all-rules: 82.0 ms  (exact 451/451)",
    )

    # Panel 2: T4 ERC (20 sheets) - log10 scale
    _draw_hbar_panel(
        p,
        xr,
        yt,
        cw,
        ch,
        "T4 ERC (20 schematic sheets)",
        "LOG10 SCALE · MS",
        [
            ("stone-kicad", 11.1, "11.1 ms", GOLD, "595/595"),
            ("C++20 -O3", 20.0, "20.0 ms  (1.94×)", BAR_CPP, None),
            ("blood-kicad 10.99", 58.8, "58.8 ms  (5.29×)", BAR_BLOOD, None),
            ("kicad-cli 10.0.9", 1089.0, "1,089 ms", BAR_KICAD, None),
        ],
        log_scale=True,
        v_min=1.0,
        v_max=2000.0,
        ticks=[(1, "1"), (10, "10"), (100, "100"), (1000, "1k")],
        subnote="default: 10.3 ms  ·  --all-rules: 11.1 ms  (exact 595/595)",
    )

    # Panel 3: Peak RSS Memory - linear scale
    _draw_hbar_panel(
        p,
        xl,
        yb,
        cw,
        ch,
        "Peak RSS Memory",
        "LINEAR SCALE · MB",
        [
            ("stone-kicad", 46.7, "46.7 MB", GOLD, "lowest"),
            ("C++20 -O3", 142.0, "142.0 MB  (3.04×)", BAR_CPP, None),
            ("blood-kicad 10.99", 286.3, "286.3 MB  (6.13×)", BAR_BLOOD, None),
            ("kicad-cli 10.0.9", 784.6, "784.6 MB  (16.8×)", BAR_KICAD, None),
        ],
        log_scale=False,
        v_min=0.0,
        v_max=800.0,
        ticks=[(0, "0"), (200, "200"), (400, "400"), (600, "600"), (800, "800")],
        subnote="Zero-GC RC-1 + scope drops  ·  16.8× lower RSS than KiCad 10",
    )

    # Panel 4: Stripped Binary Size + T2 Native Exports
    p.panel(xr, yb, cw, ch, fill=SLATE, outline=HAIR, top_accent=GOLD)
    p.text(xr + 24, yb + 18, "Stripped Binary Size & T2 Exports", "serif_semi", 24, MILK)
    p.tracked_text(xr + cw - 24, yb + 23, "LINEAR · MB", "mono_bold", 12.5, SUB, tracking=1.4, right=True)

    # Compact 3-bar size comparison in upper half of Panel 4 with linear axis ticks
    sx_label = xr + 24
    sx_track = xr + 196
    sx_w = 320
    sx_val = sx_track + sx_w + 18
    size_rows = [
        ("stone-kicad .so", 0.378, "378 KB  (C FFI)", AMBER),
        ("stone-kicad CLI", 0.965, "965 KB  (0.94 MB)", GOLD),
        ("blood-kicad 10.99", 30.1, "30.1 MB", BAR_BLOOD),
    ]
    sy_top = yb + 56
    sy_bot = yb + 145
    for tv, tlabel in [(0, "0"), (10, "10"), (20, "20"), (30, "30")]:
        tx = sx_track + (tv / 32.0) * sx_w
        p.line(tx, sy_top - 2, tx, sy_bot + 2, "#20273E", 1.0, check=False)
        p.text(tx, sy_bot + 7, tlabel, "mono", 11.5, DIM, center=True)

    sy = sy_top
    for idx, (label, mb, readout, col) in enumerate(size_rows):
        p.text(sx_label, sy + 2, label, "body_bold" if idx < 2 else "body", 15, MILK if idx < 2 else SAND)
        p.rect(sx_track, sy, sx_w, 21, fill=SLATE_ALT, radius=3)
        bw = max(6.0, (mb / 32.0) * sx_w)
        p.rect(sx_track, sy, bw, 21, fill=col, radius=3)
        p.text(sx_val, sy + 2, readout, "mono_bold" if idx < 2 else "mono", 14.5, AMBER if idx < 2 else SUB)
        sy += 31

    # Divider + T2 Export Timings strip in lower half of Panel 4
    p.line(xr + 24, yb + 174, xr + cw - 24, yb + 174, "#242C44", 1.0)
    p.tracked_text(xr + 24, yb + 186, "T2 NATIVE EXPORTS (STONE-KICAD)", "mono_bold", 12.5, GOLD, tracking=1.5)

    exports = [
        ("Gerbers", "20.5 ms"),
        ("Drill", "16.8 ms"),
        ("SVG 3L", "15.0 ms"),
        ("3D STEP", "17.8 ms"),
        ("VRML 2.0", "17.9 ms"),
    ]
    ex_w = (cw - 48 - 4 * 10) / 5.0
    for i, (ek, ev) in enumerate(exports):
        ex = xr + 24 + i * (ex_w + 10)
        p.panel(ex, yb + 210, ex_w, 48, fill=SLATE_ALT, outline="#242C44", radius=5)
        p.text(ex + ex_w / 2.0, yb + 216, ek, "body", 13, SUB, center=True)
        p.text(ex + ex_w / 2.0, yb + 235, ev, "mono_bold", 14.5, MILK, center=True)

    # Bottom Honest-Scope Footer
    p.line(64, 792, 1536, 792, GOLD_DIM, 1.2)
    p.tracked_text(64, 816, "GUI & PARITY", "mono_bold", 13, AMBER, tracking=1.4)
    p.text(
        214,
        812,
        "ports/stone-kicad/ ships both the headless CLI/FFI engine (965 KB CLI / 378 KB .so) and a native OpenGL 3.3 desktop GUI (973 KB stripped).",
        "body",
        17.5,
        SAND,
        limit=1322,
    )
    p.text(
        214,
        842,
        "OpenGL 3.3 GUI: 325.5 ms open+DRC+first frame vs KiCad 10.0.9 at 4.20 s (12.9× faster). Rule parity: 451/451 T3 DRC & 595/595 T4 ERC exact.",
        "body",
        17,
        SUB,
        limit=1322,
    )

    p.save(
        [PROMO / "stone_kicad_benchmark_card.png"],
        "Stone 0.2.0 | stone-kicad vs C++20 -O3, Blood 10.99, and KiCad 10.0.9 benchmarks",
    )


# ---------------------------------------------------------------------------
# Plate 6: Ecosystem & Native Renders Triptych (1600x900) -> promo/stone_ecosystem_card.png
# ---------------------------------------------------------------------------
def render_ecosystem() -> None:
    p = Plate(1600, 900, INK)
    p.drafting_bg(grid_step=80, arcs=True)

    p.header_bar(
        "65/65 VERIFIED   ·   0 .RS / 0 .C / 0 .H   ·   0 OPENSSL",
        tag="ECOSYSTEM & OUTPUTS",
        y=38,
    )

    p.text(64, 110, "Compiled in Stone: native renders, 1BRC #1, packages & Wasm32", "serif_semi", 39, MILK)

    # Top Triptych: 3 exact 16:10 native Petra renders (474x296 each, 25px gutter)
    tw, th = 474, 296
    tgap = 25
    ty = 172
    triptych = [
        (PETRA / "petra_terrain_3d.png", "PETRA 3D TERRAIN", "Procedural heightfield & water"),
        (PETRA / "petra_raycast_25d.png", "PETRA 2.5D RAYCASTER", "640×400 DDA renderer + minimap"),
        (PETRA / "petra_orbital_2d.png", "PETRA ORBITAL 2D", "RK4 4-body Hohmann transfer"),
    ]
    for i, (src, label, desc) in enumerate(triptych):
        tx = 64 + i * (tw + tgap)
        p.insert_image(src, tx, ty, tw, th, border_color=GOLD_DIM)
        p.tracked_text(tx, ty + th + 12, label, "mono_bold", 13.5, AMBER, tracking=1.4)
        p.text(tx + tw, ty + th + 12, desc, "body", 14.5, SUB, right=True)

    # Bottom Section (y = 524..806): Left Verified 65/65 Grid + Right Showcase Cards
    by = 524
    bh = 282

    # Left: 65/65 canon/ + pkg/ verified matrix
    lx, lw = 64, 962
    p.panel(lx, by, lw, bh, fill=SLATE, outline=HAIR, top_accent=OK)
    p.dot(lx + 26, by + 31, 4.5, OK)
    p.tracked_text(lx + 42, by + 23, "65/65 CANON & PKG VERIFIED", "mono_bold", 15.5, OK, tracking=1.6)
    p.text(lx + lw - 24, by + 24, "5 canon/  +  60 pkg/  ·  100% Stone", "mono", 14, SUB, right=True)
    p.line(lx + 24, by + 56, lx + lw - 24, by + 56, "#232B42", 1.0)

    domains = [
        ("canon/ (5)", "collections · liturgy · math · text · verify"),
        ("Crypto & Net", "crypto · pqc · tls · quic · noise · http · grpc · jsonrpc · jwt"),
        ("Data & SQL", "sql · pg · redis · kv · parquet · arrow · csv · toml · yaml · xml · cbor"),
        ("Compression", "compress (zstd 55/55) · lz4 · zip · tar · diff · proto · msgpack"),
        ("Media & UI", "gpu · shader · image · bitmap · svg · pdf · audio · tui · ui · ansi · color"),
        ("Compute & Ops", "blas · graph · kmeans · regex · trie · fuzzy · decimal · git · otel · metrics"),
    ]
    dy = by + 70
    for cat, mods in domains:
        p.text(lx + 24, dy, cat, "body_bold", 15, AMBER)
        p.text(lx + 178, dy + 1, mods, "mono", 13.5, SAND, limit=lw - 200)
        dy += 34

    # Right: Stacked basilica-net + sanctum-playable showcase cards
    rx = lx + lw + 26
    rw = 1536 - rx
    sh = 130

    # Top right card: 1BRC #1 Overall
    p.panel(rx, by, rw, sh, fill=SLATE, outline=HAIR, left_accent=OK)
    p.tracked_text(rx + 24, by + 16, "1BRC #1 OVERALL", "mono_bold", 13, GOLD, tracking=1.6)
    p.text(rx + 24, by + 42, "stone_1brc", "mono_bold", 21, MILK)
    p.text(rx + rw - 24, by + 41, "1.01 s median", "mono_bold", 22, OK, right=True)
    p.text(rx + 24, by + 85, "13.66 GB/s · 361 KiB · beats C++20 1.17 s & Rust 1.53 s", "body", 15, SUB, limit=rw - 48)

    # Bottom right card: Wasm32 & basilica-net
    by2 = by + sh + 22
    p.panel(rx, by2, rw, sh, fill=SLATE, outline=HAIR, left_accent=GOLD)
    p.tracked_text(rx + 24, by2 + 16, "WASM32 & NATIVE HTTP", "mono_bold", 13, GOLD, tracking=1.6)
    p.text(rx + 24, by2 + 42, "sanctum / basilica", "mono_bold", 20, MILK)
    p.text(rx + rw - 24, by2 + 41, "6,330 B Wasm", "mono_bold", 21, AMBER, right=True)
    p.text(rx + 24, by2 + 85, "201–282 B Wasm32 · basilica-net 42,990 req/s · 2.42 MB", "body", 15, SUB, limit=rw - 48)

    # Footer
    p.line(64, 828, 1536, 828, HAIR, 1.0)
    p.text(
        64,
        848,
        "Built with Stone 0.2.0 (0 .rs / 0 .c / 0 .h · double 3-way LLVM 23 · 4.9 MB stripped)",
        "mono",
        14.5,
        SUB,
    )
    p.text(1536, 847, "github.com/ModularDevLabs/stone", "mono", 16, MILK, right=True)

    p.save(
        [PROMO / "stone_ecosystem_card.png"],
        "Stone 0.2.0 | Petra native renders, 65/65 verified packages, basilica-net, and Wasm32",
    )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--backdrop",
        type=Path,
        default=DEFAULT_BACKDROP,
        help="Path to the architectural limestone keystone backdrop image",
    )
    args = parser.parse_args()
    if args.backdrop.is_file():
        print(f"Using architectural keystone backdrop: {args.backdrop}")
    else:
        print(f"Backdrop not found at {args.backdrop}; using procedural drafting sheet")

    render_hero(args.backdrop)
    render_og(args.backdrop)
    render_architecture()
    render_announcement()
    render_kicad_benchmark()
    render_ecosystem()


if __name__ == "__main__":
    main()
