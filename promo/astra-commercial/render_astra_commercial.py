#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.13,<3.14"
# dependencies = [
#     "edge-tts==7.4.3",
#     "numpy==2.5.5",
#     "pillow==13.0.0",
#     "scipy==1.18.1",
# ]
# ///
"""Stone 0.2.0 Launch Commercial Renderer (1920x1080, 30 fps, 45.0 s).

Generates neural studio narration (edge-tts) + WebVTT captions, synthesizes a
minimalist architectural stereo bed with precision foley synced to every scene
cut, renders all 1,350 HD frames in parallel across CPU cores, and encodes a
BT.709 H.264 High + AAC 48 kHz master normalized to -14.0 LUFS (EBU R128).
"""

from __future__ import annotations

import argparse
import asyncio
import hashlib
import json
import math
import os
import re
import shutil
import subprocess as sp
import tempfile
import time
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
os.environ.setdefault("OMP_NUM_THREADS", "1")

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy import signal
from scipy.ndimage import uniform_filter1d

HERE = Path(__file__).resolve().parent
PROMO = HERE.parent
ROOT = HERE.parents[1]
SOURCE = HERE / "source"
KEYFRAMES_DIR = HERE / "keyframes"

MASTER_PROMO = PROMO / "stone_commercial.mp4"
POSTER_PROMO = PROMO / "stone_commercial_poster.png"
MASTER_ASTRA = HERE / "stone_astra_commercial.mp4"
POSTER_ASTRA = HERE / "stone_astra_poster.png"
NARRATION_FLAC = SOURCE / "narration.flac"
NARRATION_VTT = SOURCE / "narration.en.vtt"

DEFAULT_HERO_BG = Path(
    "/home/bazzite/.t3/userdata/providers/antigravity/"
    "ac0a3dfd6dddb20962cecff6ee5fe65e19d3923be20e52c5ab52ff877f7e4c32/"
    "antigravity-acp/brain/f20c28cd-6b5b-495e-a981-c73772180501/"
    "stone_hero_background_v2_1798396964502.jpg"
)

WIDTH, HEIGHT = 1920, 1080
SIZE = (WIDTH, HEIGHT)
FPS = 30
SR = 48000
SECONDS = 45.0
FRAME_COUNT = int(round(FPS * SECONDS))  # 1,350 frames
AUDIO_SAMPLES = int(round(SR * SECONDS))  # 2,160,000 samples

# Exact 6-scene timing structure (in seconds)
CUTS = (0.0, 7.5, 15.0, 22.5, 30.5, 37.5, 45.0)
# Representative mid-to-settled review frame for each scene
KEY_TIMES = (5.0, 13.0, 20.5, 28.5, 35.5, 42.0)
POSTER_FRAME = int(round(5.0 * FPS))  # Frame 150: settled Scene 1 hero lockup

# Brand Palette
OBSIDIAN = "#0B0E1D"
MASONRY = "#131830"
MASONRY_ALT = "#171E3A"
MASONRY_BAR = "#1C2446"
BORDER = "#273358"
GRID_MAJOR = "#151C36"
GRID_MINOR = "#10162B"
LIMESTONE = "#F6F1E6"
CARVED = "#DFD7C5"
MUTED = "#98A3BC"
DIM = "#6A7591"
GOLD = "#E2B64C"
GOLD_DIM = "#8E6F2B"
EMERALD = "#5FD394"
EMERALD_DARK = "#143528"
STEEL = "#4A5C82"
STEEL_DIM = "#384666"
SKY = "#82B6FF"

# Verified high-craft system fonts
FONT_SERIF_BOLD = "/usr/share/fonts/stix-fonts/STIXTwoText-Bold.otf"
FONT_SERIF_SEMI = "/usr/share/fonts/stix-fonts/STIXTwoText-SemiBold.otf"
FONT_SERIF_REG = "/usr/share/fonts/stix-fonts/STIXTwoText-Regular.otf"
FONT_SANS_BOLD = "/usr/share/fonts/lato-fonts/Lato-Bold.ttf"
FONT_SANS_SEMI = "/usr/share/fonts/lato-fonts/Lato-Semibold.ttf"
FONT_SANS_REG = "/usr/share/fonts/lato-fonts/Lato-Regular.ttf"
FONT_MONO_BOLD = "/usr/share/fonts/adwaita-mono-fonts/AdwaitaMono-Bold.ttf"
FONT_MONO_REG = "/usr/share/fonts/adwaita-mono-fonts/AdwaitaMono-Regular.ttf"

FF = ["ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y"]
TAU = math.pi * 2.0

# 6-scene studio voiceover specification:
# (scene_id, start_s, max_end_s, tts_text, vtt_lines)
NARRATION_SCRIPT = [
    (
        1,
        0.75,
        7.10,
        "Stone zero point two. A memory-safe systems language whose compiler is "
        "written entirely in Stone, with zero Rust dependency.",
        [
            "Stone 0.2. A memory-safe systems language",
            "whose compiler is written entirely in Stone, with zero Rust dependency.",
        ],
    ),
    (
        2,
        7.85,
        14.60,
        "Stone checks ownership without lifetime annotations, proves bounds and "
        "division at compile time, and ships resumable algebraic effect handlers.",
        [
            "Stone checks ownership without lifetime annotations,",
            "proves bounds and division at compile time, and ships resumable algebraic effect handlers.",
        ],
    ),
    (
        3,
        15.25,
        22.15,
        "From one source file, Stone emits standalone native binaries for Linux, "
        "Windows eleven, and macOS across x86 64 and Arm 64, with no external linker.",
        [
            "From one source file, Stone emits standalone native binaries",
            "for Linux, Windows 11, and macOS across x86-64 and ARM64, with no external linker.",
        ],
    ),
    (
        4,
        22.85,
        30.15,
        "On a hundred-thousand-track KiCad ten board, Stone finishes full design rule "
        "checks in eighty-two milliseconds, beating C plus plus twenty, Blood, and KiCad itself.",
        [
            "On a 100k-track KiCad 10 board, Stone finishes full design rule checks in 82 ms,",
            "beating C++20, Blood, and KiCad itself.",
        ],
    ),
    (
        5,
        30.85,
        37.15,
        "Sixty-five first-party packages pass every test, alongside Petra, a unified "
        "two-D and three-D engine running with zero garbage collection sweeps.",
        [
            "65 first-party packages pass every test, alongside Petra,",
            "a unified 2D and 3D engine running with zero garbage collection sweeps.",
        ],
    ),
    (
        6,
        38.00,
        43.65,
        "Stone zero point two. Zero Rust, pure LLVM twenty-three, MIT licensed. "
        "Clone it on GitHub under Modular Dev Labs.",
        [
            "Stone 0.2. Zero Rust, pure LLVM 23, MIT licensed.",
            "Clone it on GitHub under ModularDevLabs.",
        ],
    ),
]

TTS_VOICE = "en-US-AndrewMultilingualNeural"
TTS_RATE = "+18%"


# ---------------------------------------------------------------------------
# Easing & Color Helpers
# ---------------------------------------------------------------------------
def clamp(x: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return lo if x < lo else (hi if x > hi else x)


def smoothstep(t: float, a: float, b: float) -> float:
    x = clamp((t - a) / max(1e-6, b - a))
    return x * x * (3.0 - 2.0 * x)


def ease_out(t: float, a: float, b: float) -> float:
    x = clamp((t - a) / max(1e-6, b - a))
    return 1.0 - (1.0 - x) ** 4


def ease_quint(t: float, a: float, b: float) -> float:
    x = clamp((t - a) / max(1e-6, b - a))
    return x * x * x * (x * (6.0 * x - 15.0) + 10.0)


def lerp(a: float, b: float, k: float) -> float:
    return a + (b - a) * k


def hex_rgb(color: str) -> tuple[int, int, int]:
    c = color.lstrip("#")
    return (int(c[0:2], 16), int(c[2:4], 16), int(c[4:6], 16))


def rgba(color: str, alpha: float = 1.0) -> tuple[int, int, int, int]:
    r, g, b = hex_rgb(color)
    return (r, g, b, max(0, min(255, int(round(alpha * 255)))))


def mix_hex(c1: str, c2: str, k: float) -> tuple[int, int, int]:
    r1, g1, b1 = hex_rgb(c1)
    r2, g2, b2 = hex_rgb(c2)
    k = clamp(k)
    return (
        int(round(lerp(r1, r2, k))),
        int(round(lerp(g1, g2, k))),
        int(round(lerp(b1, b2, k))),
    )


# ---------------------------------------------------------------------------
# Supersampled Typography & Vector Drawing Primitives
# ---------------------------------------------------------------------------
@lru_cache(maxsize=128)
def _load_font(path: str, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(path, size)


@lru_cache(maxsize=1024)
def _text_mask(text: str, size: int, font_path: str, tracking: float) -> tuple[Image.Image, int, int, int]:
    """Render supersampled text alpha mask with crisp subpixel antialiasing."""
    if not text or not text.strip():
        empty = Image.new("L", (1, 1), 0)
        return empty, 0, 0, 0
    k = 2 if size >= 44 else 3
    f = _load_font(font_path, int(round(size * k)))
    gap = round(tracking * k)
    if gap != 0 and len(text) > 1:
        x_cur = 0.0
        positions = []
        for ch in text:
            positions.append((x_cur, ch))
            x_cur += f.getlength(ch) + gap
        raw_w = int(math.ceil(x_cur - gap + size * k))
    else:
        positions = [(0.0, text)]
        raw_w = int(math.ceil(f.getlength(text) + size * k))
    raw_h = int(math.ceil(size * k * 2.2))
    mask = Image.new("L", (max(4, raw_w), max(4, raw_h)), 0)
    draw = ImageDraw.Draw(mask)
    x0 = size * k * 0.25
    baseline = size * k * 1.45
    for px, piece in positions:
        draw.text((x0 + px, baseline), piece, font=f, anchor="ls", fill=255)
    bbox = mask.getbbox()
    if bbox is None:
        empty = Image.new("L", (1, 1), 0)
        return empty, 0, 0, 0
    cropped = mask.crop(bbox)
    out_w = max(1, int(round(cropped.width / k)))
    out_h = max(1, int(round(cropped.height / k)))
    resized = cropped.resize((out_w, out_h), Image.Resampling.LANCZOS)
    left_off = int(round((bbox[0] - x0) / k))
    top_off = int(round((bbox[1] - (baseline - size * k * 0.92)) / k))
    return resized, out_w, left_off, top_off


def draw_text(
    im: Image.Image,
    x: float,
    y: float,
    text: str,
    size: int,
    color: str | tuple[int, int, int] = LIMESTONE,
    *,
    font: str = FONT_SANS_REG,
    tracking: float = 0.0,
    align: str = "l",
    alpha: float = 1.0,
    dy: float = 0.0,
    baseline_align: bool = False,
) -> tuple[int, int]:
    """Composite antialiased text onto RGB image. Returns (width, height)."""
    if alpha <= 0.002 or not text or not text.strip():
        return (0, 0)
    mask, w, left_off, top_off = _text_mask(text, size, font, tracking)
    if w <= 0:
        return (0, 0)
    h = mask.height
    if align == "c":
        px = int(round(x - w / 2.0))
    elif align == "r":
        px = int(round(x - w))
    else:
        px = int(round(x + (left_off if baseline_align else 0)))
    py = int(round(y + dy + (top_off if baseline_align else 0)))
    if alpha < 0.998:
        a = clamp(alpha)
        mask = mask.point(lambda p, sc=a: int(round(p * sc)))
    col = hex_rgb(color) if isinstance(color, str) else color
    im.paste(col, (px, py, px + w, py + h), mask)
    return (w, h)


def draw_rect(
    draw: ImageDraw.ImageDraw,
    box: tuple[float, float, float, float],
    fill: tuple[int, int, int, int] | None = None,
    outline: tuple[int, int, int, int] | None = None,
    width: int = 1,
    radius: int = 0,
) -> None:
    x0, y0, x1, y1 = [int(round(v)) for v in box]
    if x1 <= x0 or y1 <= y0:
        return
    if radius > 0:
        draw.rounded_rectangle((x0, y0, x1, y1), radius=radius, fill=fill, outline=outline, width=width)
    else:
        draw.rectangle((x0, y0, x1, y1), fill=fill, outline=outline, width=width)


def draw_rule(
    draw: ImageDraw.ImageDraw,
    x0: float,
    y: float,
    x1: float,
    color: str,
    thickness: int = 2,
    alpha: float = 1.0,
) -> None:
    if x1 - x0 < 1.0 or alpha <= 0.002:
        return
    draw.rectangle(
        (int(round(x0)), int(round(y)), int(round(x1)), int(round(y + thickness - 1))),
        fill=rgba(color, alpha),
    )


def draw_check_badge(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    r: float,
    color: str = EMERALD,
    alpha: float = 1.0,
) -> None:
    if alpha <= 0.01:
        return
    draw.ellipse(
        (cx - r, cy - r, cx + r, cy + r),
        fill=rgba(EMERALD_DARK, alpha * 0.92),
        outline=rgba(color, alpha),
        width=2,
    )
    pts = [
        (cx - r * 0.42, cy + r * 0.02),
        (cx - r * 0.12, cy + r * 0.34),
        (cx + r * 0.46, cy - r * 0.30),
    ]
    draw.line(pts, fill=rgba(color, alpha), width=3, joint="curve")


# ---------------------------------------------------------------------------
# Precomputed Architectural Baseplates & Media Assets (cached per worker)
# ---------------------------------------------------------------------------
_HERO_PATH: Path = DEFAULT_HERO_BG


@lru_cache(maxsize=1)
def _drafting_grid_plate() -> Image.Image:
    """Crisp Obsidian Slate architectural drafting surface with subtle vignette & grid."""
    yy, xx = np.mgrid[0:HEIGHT, 0:WIDTH].astype(np.float32)
    nx = (xx - WIDTH * 0.5) / (WIDTH * 0.5)
    ny = (yy - HEIGHT * 0.45) / (HEIGHT * 0.5)
    rad = np.sqrt(nx * nx * 0.72 + ny * ny)
    # Deep obsidian radial gradient (slightly brighter Slate in upper center)
    base = np.empty((HEIGHT, WIDTH, 3), dtype=np.float32)
    base[:, :, 0] = 11.0 + 7.0 * np.clip(1.0 - rad * 0.85, 0.0, 1.0)
    base[:, :, 1] = 14.0 + 10.0 * np.clip(1.0 - rad * 0.85, 0.0, 1.0)
    base[:, :, 2] = 29.0 + 17.0 * np.clip(1.0 - rad * 0.85, 0.0, 1.0)

    # Fine mineral micro-grain (subtle anti-banding dither for H.264)
    rng = np.random.default_rng(202602)
    grain = rng.normal(0.0, 1.15, size=(HEIGHT, WIDTH, 1)).astype(np.float32)
    arr = np.clip(base + grain, 0, 255).astype(np.uint8)
    im = Image.fromarray(arr, mode="RGB")
    draw = ImageDraw.Draw(im, "RGBA")

    # Minor 48px grid
    for x in range(48, WIDTH, 48):
        draw.line([(x, 0), (x, HEIGHT)], fill=(26, 35, 68, 34), width=1)
    for y in range(48, HEIGHT, 48):
        draw.line([(0, y), (WIDTH, y)], fill=(26, 35, 68, 34), width=1)

    # Major 192px architectural grid
    for x in range(96, WIDTH, 192):
        draw.line([(x, 0), (x, HEIGHT)], fill=(39, 52, 92, 68), width=1)
    for y in range(96, HEIGHT, 192):
        draw.line([(0, y), (WIDTH, y)], fill=(39, 52, 92, 68), width=1)

    # Subtle registration crosshairs at major intersections
    for x in range(96, WIDTH, 384):
        for y in range(96, HEIGHT, 384):
            draw.line([(x - 6, y), (x + 6, y)], fill=rgba(GOLD, 0.22), width=1)
            draw.line([(x, y - 6), (x, y + 6)], fill=rgba(GOLD, 0.22), width=1)

    # Subtle outer frame border
    draw.rectangle((36, 28, WIDTH - 36, HEIGHT - 28), outline=rgba(BORDER, 0.45), width=1)
    return im


def _procedural_keystone_fallback() -> Image.Image:
    """Fallback architectural backdrop if the external hero JPG is unavailable."""
    im = _drafting_grid_plate().copy()
    draw = ImageDraw.Draw(im, "RGBA")
    # Chamfered limestone keystone silhouette on left third
    poly = [(270, 220), (620, 250), (565, 810), (325, 800)]
    draw.polygon(poly, fill=(138, 122, 98, 255), outline=rgba(GOLD, 0.45))
    inner = [(315, 255), (580, 280), (535, 760), (355, 755)]
    draw.polygon(inner, fill=(92, 82, 68, 255))
    return im


@lru_cache(maxsize=1)
def _hero_base_hi() -> Image.Image:
    """Load the 16:9 dark Swiss limestone keystone backdrop upscaled cleanly for Ken Burns."""
    if _HERO_PATH.is_file():
        src = Image.open(_HERO_PATH).convert("RGB")
        # Pre-upscale to 2112x1188 (1.10x HD) for silky smooth Lanczos subpixel Ken Burns
        return src.resize((2112, 1188), Image.Resampling.LANCZOS)
    return _procedural_keystone_fallback().resize((2112, 1188), Image.Resampling.LANCZOS)


@lru_cache(maxsize=1)
def _petra_assets() -> list[Image.Image]:
    showcase = ROOT / "assets" / "showcase"
    names = [
        "petra_terrain_3d.png",
        "petra_raycast_25d.png",
        "petra_orbital_2d.png",
    ]
    return [Image.open(showcase / n).convert("RGB") for n in names]


def _ken_burns(src: Image.Image, zoom: float, cx_frac: float = 0.5, cy_frac: float = 0.5) -> Image.Image:
    """Extract an exact 1920x1080 view from a high-res 16:9 image with smooth Ken Burns."""
    sw = src.width / zoom
    sh = src.height / zoom
    x0 = clamp(src.width * cx_frac - sw * 0.5, 0.0, src.width - sw)
    y0 = clamp(src.height * cy_frac - sh * 0.5, 0.0, src.height - sh)
    return src.resize(SIZE, Image.Resampling.LANCZOS, box=(x0, y0, x0 + sw, y0 + sh))


def _fade_to_obsidian(im: Image.Image, amount: float) -> Image.Image:
    amount = clamp(amount)
    if amount <= 0.002:
        return im
    dark = Image.new("RGB", SIZE, hex_rgb(OBSIDIAN))
    return Image.blend(im, dark, amount)


# ---------------------------------------------------------------------------
# Scene 1 (0:00.0 - 0:07.5): Pure Self-Hosted Zero-Rust Identity
# ---------------------------------------------------------------------------
def render_scene1(u: float) -> Image.Image:
    # Slow 4% Ken Burns push-in toward the illuminated keystone
    k_kb = u / 7.5
    zoom = lerp(1.00, 1.045, k_kb)
    cx = lerp(0.50, 0.485, k_kb)
    cy = lerp(0.50, 0.492, k_kb)
    im = _ken_burns(_hero_base_hi(), zoom, cx, cy)
    draw = ImageDraw.Draw(im, "RGBA")

    # Right-plane readability scrim (gentle horizontal dark wash on x > 760)
    scrim = Image.new("RGBA", SIZE, (0, 0, 0, 0))
    xs = np.linspace(0.0, 1.0, WIDTH, dtype=np.float32)
    mask_x = np.clip((xs - 0.39) / 0.20, 0.0, 1.0) * 140.0
    scrim_arr = np.zeros((HEIGHT, WIDTH, 4), dtype=np.uint8)
    scrim_arr[:, :, 0] = 11
    scrim_arr[:, :, 1] = 14
    scrim_arr[:, :, 2] = 29
    scrim_arr[:, :, 3] = mask_x[None, :].astype(np.uint8)
    im = Image.alpha_composite(im.convert("RGBA"), Image.fromarray(scrim_arr, "RGBA")).convert("RGB")
    draw = ImageDraw.Draw(im, "RGBA")

    # Animated gold drafting scanline & contour sweep (0.15s -> 3.0s)
    sweep = ease_quint(u, 0.15, 2.85)
    if 0.005 < sweep < 0.995:
        sx = int(round(lerp(180, 1850, sweep)))
        band_a = math.sin(sweep * math.pi)
        draw.line([(sx, 60), (sx, HEIGHT - 60)], fill=rgba(GOLD, 0.38 * band_a), width=2)
        draw.line([(sx - 24, 60), (sx - 24, HEIGHT - 60)], fill=rgba(GOLD, 0.10 * band_a), width=1)
        # Subtle gold registration arcs around keystone left edge
        draw.arc(
            (180, 160, 880, 860),
            start=-40,
            end=int(-40 + 210 * sweep),
            fill=rgba(GOLD, 0.32 * band_a),
            width=2,
        )

    # Persistent subtle architectural registration frame on right plane
    a_frame = ease_out(u, 0.35, 1.35)
    if a_frame > 0.01:
        draw.line([(892, 168), (892, 876)], fill=rgba(GOLD, 0.22 * a_frame), width=1)
        for ry in (168, 522, 876):
            draw.line([(886, ry), (898, ry)], fill=rgba(GOLD, 0.55 * a_frame), width=1)

    # Typography on the dark right plane (x = 932 .. 1824)
    rx = 932
    a_eye = ease_out(u, 0.30, 1.05)
    draw_text(
        im, rx, 198,
        "PURE SELF-HOSTED SYSTEMS LANGUAGE",
        21, GOLD, font=FONT_SANS_BOLD, tracking=3.2,
        alpha=a_eye, dy=(1.0 - a_eye) * 18,
    )

    a_title = ease_out(u, 0.45, 1.30)
    w_stone, _ = draw_text(
        im, rx - 4, 248,
        "STONE",
        152, LIMESTONE, font=FONT_SERIF_BOLD, tracking=5.0,
        alpha=a_title, dy=(1.0 - a_title) * 32,
    )
    a_ver = ease_out(u, 0.72, 1.45)
    draw_text(
        im, rx + w_stone + 26, 266,
        "0.2",
        70, GOLD, font=FONT_SANS_BOLD, tracking=-1.0,
        alpha=a_ver, dy=(1.0 - a_ver) * 24,
    )

    # Chiseled gold divider rule
    a_rule = ease_out(u, 0.85, 1.70)
    draw_rule(draw, rx, 424, rx + 880 * a_rule, GOLD, thickness=2, alpha=0.80 * a_rule)

    # Tagline
    a_tag = ease_out(u, 1.05, 1.85)
    draw_text(
        im, rx, 456,
        "Systems software, built to last.",
        48, LIMESTONE, font=FONT_SANS_REG, tracking=-0.3,
        alpha=a_tag, dy=(1.0 - a_tag) * 20,
    )

    # Three architectural proof cards
    specs = [
        (GOLD, "100% pure Stone", "0 Rust files  ·  0 Cargo.toml  ·  0 Rust on PATH"),
        (EMERALD, "LLVM 23 fixed point", "seed == s2 == s3  ·  bit-identical 2.86 MB binary"),
        (CARVED, "Direct native & IR pipeline", "0 C11 emitted for Stone code  ·  5 native emitters"),
    ]
    for i, (accent, head, detail) in enumerate(specs):
        ak = ease_out(u, 1.55 + i * 0.42, 2.35 + i * 0.42)
        if ak <= 0.005:
            continue
        cy = 552 + i * 108 + (1.0 - ak) * 22
        draw_rect(
            draw,
            (rx, cy, 1812, cy + 88),
            fill=rgba(MASONRY, 0.88 * ak),
            outline=rgba(BORDER, 0.90 * ak),
            width=1,
            radius=6,
        )
        draw_rect(draw, (rx, cy, rx + 5, cy + 88), fill=rgba(accent, ak))
        draw_text(im, rx + 26, cy + 14, head, 26, LIMESTONE, font=FONT_SANS_BOLD, alpha=ak)
        draw_text(im, rx + 26, cy + 50, detail, 20, CARVED, font=FONT_MONO_REG, alpha=ak * 0.92)

    # Bottom technical coordinate strip
    a_foot = ease_out(u, 2.4, 3.2)
    draw_text(
        im, rx, 948,
        "STONE 0.2.0   //   SELF-HOSTED COMPILER   //   MIT LICENSE",
        18, MUTED, font=FONT_MONO_REG, tracking=1.0, alpha=a_foot * 0.9,
    )

    # Fade in from black at start and subtle dissolve out into Scene 2
    fade_in = 1.0 - smoothstep(u, 0.0, 0.35)
    fade_out = smoothstep(u, 7.18, 7.50)
    return _fade_to_obsidian(im, max(fade_in, fade_out))


# ---------------------------------------------------------------------------
# Scene 2 (0:07.5 - 0:15.0): Proven Before It Runs + Algebraic Effects
# ---------------------------------------------------------------------------
STONE_CODE_LINES: list[list[tuple[str, str]]] = [
    [("extern \"C\"", GOLD), (" ", LIMESTONE), ("fn", GOLD), (" floor(x: ", LIMESTONE), ("f64", EMERALD), (") -> ", LIMESTONE), ("f64", EMERALD)],
    [],
    [("effect", GOLD), (" Choice { ", LIMESTONE), ("fn", GOLD), (" flip() -> ", LIMESTONE), ("bool", EMERALD), (" }", LIMESTONE)],
    [],
    [("fn", GOLD), (" safe_div(num: ", LIMESTONE), ("i64", EMERALD), (", den: ", LIMESTONE), ("i64", EMERALD), (") -> ", LIMESTONE), ("i64", EMERALD)],
    [("    ", LIMESTONE), ("requires", GOLD), (" { den > ", LIMESTONE), ("0", SKY), (" }", LIMESTONE)],
    [("{", LIMESTONE)],
    [("    num / den  ", LIMESTONE), ("// proved -> branchless idiv", EMERALD)],
    [("}", LIMESTONE)],
    [],
    [("handle", GOLD), (" {", LIMESTONE)],
    [("    ", LIMESTONE), ("let", GOLD), (" pick = ", LIMESTONE), ("perform", GOLD), (" Choice.flip()", LIMESTONE)],
    [("    safe_div(", LIMESTONE), ("if", GOLD), (" pick { ", LIMESTONE), ("100", SKY), (" } ", LIMESTONE), ("else", GOLD), (" { ", LIMESTONE), ("200", SKY), (" }, ", LIMESTONE), ("4", SKY), (")", LIMESTONE)],
    [("} ", LIMESTONE), ("with", GOLD), (" {", LIMESTONE)],
    [("    Choice.flip(resume) => resume(", LIMESTONE), ("true", SKY), (") + resume(", LIMESTONE), ("false", SKY), (")", LIMESTONE)],
    [("}", LIMESTONE)],
]


def render_scene2(u: float) -> Image.Image:
    im = _drafting_grid_plate().copy()
    draw = ImageDraw.Draw(im, "RGBA")

    # Masthead
    a_hdr = ease_out(u, 0.0, 0.55)
    draw_text(im, 96, 56, "02  //  STATIC PROOF & ALGEBRAIC EFFECTS", 20, GOLD, font=FONT_SANS_BOLD, tracking=3.0, alpha=a_hdr)
    draw_text(im, 94, 90, "Proven before it runs.", 58, LIMESTONE, font=FONT_SERIF_SEMI, alpha=a_hdr, dy=(1.0 - a_hdr) * 18)
    draw_text(
        im, 1824, 108,
        "stone check --prove  ·  0 lifetime annotations",
        22, EMERALD, font=FONT_MONO_BOLD, align="r", alpha=a_hdr,
    )
    draw_rule(draw, 96, 174, 1824, BORDER, thickness=1, alpha=a_hdr)
    draw_rule(draw, 96, 173, 96 + 440 * ease_out(u, 0.1, 0.9), GOLD, thickness=3, alpha=a_hdr)

    # Left Card: Authentic Stone 0.2 Code Panel (x=96..1040, y=206..938)
    a_code = ease_out(u, 0.12, 0.70)
    c_x0, c_y0, c_x1, c_y1 = 96, 206, 1040, 938
    draw_rect(draw, (c_x0, c_y0, c_x1, c_y1), fill=rgba(MASONRY, 0.96 * a_code), outline=rgba(BORDER, a_code), width=1, radius=8)
    draw_rect(draw, (c_x0, c_y0, c_x1, c_y0 + 54), fill=rgba(MASONRY_BAR, a_code), radius=8)
    draw_rect(draw, (c_x0, c_y0 + 44, c_x1, c_y0 + 54), fill=rgba(MASONRY_BAR, a_code))
    draw_rule(draw, c_x0, c_y0 + 54, c_x1, BORDER, thickness=1, alpha=a_code)

    draw_text(im, c_x0 + 26, c_y0 + 16, "safe_effects.stone", 21, LIMESTONE, font=FONT_MONO_BOLD, alpha=a_code)
    draw_text(im, c_x1 - 24, c_y0 + 17, "STONE 0.2  ·  DIRECT LLVM 23 IR", 18, GOLD, font=FONT_MONO_REG, align="r", alpha=a_code)

    # Highlight sweeps on proof lines (rows 5..8) and effect handler lines (rows 10..15)
    hl_proof = ease_out(u, 1.35, 1.95) * (1.0 - 0.55 * ease_out(u, 3.1, 3.8))
    if hl_proof > 0.01:
        draw_rect(draw, (c_x0 + 8, c_y0 + 74 + 5 * 39 - 5, c_x1 - 8, c_y0 + 74 + 9 * 39 - 4), fill=rgba(EMERALD, 0.11 * hl_proof), radius=4)
        draw_rect(draw, (c_x0 + 8, c_y0 + 74 + 5 * 39 - 5, c_x0 + 13, c_y0 + 74 + 9 * 39 - 4), fill=rgba(EMERALD, 0.90 * hl_proof))

    hl_eff = ease_out(u, 2.55, 3.25)
    if hl_eff > 0.01:
        draw_rect(draw, (c_x0 + 8, c_y0 + 74 + 10 * 39 - 5, c_x1 - 8, c_y0 + 74 + 16 * 39 - 4), fill=rgba(GOLD, 0.10 * hl_eff), radius=4)
        draw_rect(draw, (c_x0 + 8, c_y0 + 74 + 10 * 39 - 5, c_x0 + 13, c_y0 + 74 + 16 * 39 - 4), fill=rgba(GOLD, 0.90 * hl_eff))

    # Draw code lines with crisp line-by-line reveal
    char_advance = _load_font(FONT_MONO_REG, 23 * 3).getlength("M") / 3.0
    for row_idx, tokens in enumerate(STONE_CODE_LINES):
        a_row = ease_out(u, 0.22 + row_idx * 0.11, 0.58 + row_idx * 0.11)
        if a_row <= 0.01:
            continue
        ly = c_y0 + 76 + row_idx * 39
        draw_text(im, c_x0 + 26, ly + 2, f"{row_idx + 1:02d}", 19, DIM, font=FONT_MONO_REG, alpha=a_row * 0.85, baseline_align=True)
        cx_code = c_x0 + 74.0
        for tok, col in tokens:
            draw_text(im, cx_code, ly, tok, 23, col, font=FONT_MONO_REG, alpha=a_row, baseline_align=True)
            cx_code += len(tok) * char_advance

    # Right Column: 4 Verified Emerald Guarantee Cards (x=1080..1824, y=206..938)
    r_x0, r_x1 = 1080, 1824
    draw_rect(draw, (r_x0, c_y0, r_x1, c_y1), fill=rgba(MASONRY, 0.96 * a_code), outline=rgba(BORDER, a_code), width=1, radius=8)
    draw_rect(draw, (r_x0, c_y0, r_x1, c_y0 + 54), fill=rgba(MASONRY_BAR, a_code), radius=8)
    draw_rect(draw, (r_x0, c_y0 + 44, r_x1, c_y0 + 54), fill=rgba(MASONRY_BAR, a_code))
    draw_rule(draw, r_x0, c_y0 + 54, r_x1, BORDER, thickness=1, alpha=a_code)
    draw_text(im, r_x0 + 24, c_y0 + 16, "VERIFIED COMPILER GUARANTEES", 19, GOLD, font=FONT_SANS_BOLD, tracking=2.2, alpha=a_code)

    badges = [
        (1.30, "Demonstratio: den > 0 proved", "-> branchless x86-64 cqo / idiv  (0 trap)", "PROVED"),
        (2.45, "Resumable algebraic effects", "0 / 1 / multi-shot continuations  ·  handle / resume", "VERIFIED"),
        (3.55, "RC-1 deterministic drops", "Ownership safety · 0 GC sweeps · 0 lifetimes", "0 GC"),
        (4.60, "BFS verify model checker", "Bounded state exploration  ·  direct extern \"C\"", "CLEAN"),
    ]
    for i, (t_in, title_txt, sub_txt, pill_txt) in enumerate(badges):
        ak = ease_out(u, t_in, t_in + 0.65)
        lock = ease_out(u, t_in + 0.25, t_in + 0.80)
        by = c_y0 + 76 + i * 160
        bh = 140
        border_col = mix_hex(BORDER, EMERALD, 0.70 * lock)
        draw_rect(
            draw,
            (r_x0 + 22, by, r_x1 - 22, by + bh),
            fill=rgba("#0E1428", 0.96 * max(0.22, ak)),
            outline=border_col + (int(round(255 * max(0.35, ak))),),
            width=2 if lock > 0.3 else 1,
            radius=6,
        )
        if ak > 0.01:
            draw_check_badge(draw, r_x0 + 60, by + 48, 17, EMERALD, alpha=lock)
            draw_text(im, r_x0 + 94, by + 28, title_txt, 28, LIMESTONE, font=FONT_SANS_BOLD, alpha=ak, dy=(1.0 - ak) * 12)
            draw_text(im, r_x0 + 94, by + 76, sub_txt, 19, CARVED, font=FONT_MONO_REG, alpha=ak * 0.94)
            # Right-aligned emerald status chip
            pw = 114
            px0 = r_x1 - 40 - pw
            draw_rect(
                draw,
                (px0, by + 24, px0 + pw, by + 56),
                fill=rgba(EMERALD_DARK, lock * 0.95),
                outline=rgba(EMERALD, lock * 0.85),
                width=1,
                radius=4,
            )
            draw_text(im, px0 + pw / 2.0, by + 33, pill_txt, 15, EMERALD, font=FONT_MONO_BOLD, align="c", alpha=lock)

    # Bottom technical strip
    draw_text(
        im, 96, 972,
        "OWNERSHIP WITHOUT LIFETIME ANNOTATIONS  ·  COMPILE-TIME PROOFS  ·  RESUMABLE EFFECTS  ·  DIRECT C FFI",
        18, MUTED, font=FONT_MONO_REG, tracking=0.8, alpha=ease_out(u, 0.6, 1.4),
    )

    fade_in = 1.0 - smoothstep(u, 0.0, 0.25)
    fade_out = smoothstep(u, 7.20, 7.50)
    return _fade_to_obsidian(im, max(fade_in, fade_out))


# ---------------------------------------------------------------------------
# Scene 3 (0:15.0 - 0:22.5): 5 Live-Verified Zero-LLVM Targets (env -i)
# ---------------------------------------------------------------------------
TARGETS = [
    ("ELF64 · x86-64", "Linux", "x86-64", "2,081 B", "emit-elf", "live exit 0", "bare kernel exec"),
    ("ELF64 · AArch64", "Linux", "ARM64", "2,920 B", "emit-arm64-elf", "qemu-aarch64 live", "static ELF64"),
    ("PE32+ · x86-64", "Windows 11", "x86-64", "3,072 B", "emit-pe", "Build 26300 live", "direct kernel32"),
    ("Mach-O · x86-64", "macOS", "x86-64", "4,244 B", "emit-macho", "codesign valid", "macOS 26.7.4"),
    ("Mach-O · ARM64", "Apple Silicon", "ARM64", "16,628 B", "emit-arm64-macho", "codesign valid", "4/4 SHA-256 pages"),
]


def render_scene3(u: float) -> Image.Image:
    im = _drafting_grid_plate().copy()
    draw = ImageDraw.Draw(im, "RGBA")

    # Masthead
    a_hdr = ease_out(u, 0.0, 0.50)
    draw_text(im, 96, 54, "03  //  5 LIVE-VERIFIED ZERO-LLVM TARGETS", 20, GOLD, font=FONT_SANS_BOLD, tracking=3.0, alpha=a_hdr)
    draw_text(im, 94, 88, "One source file. Five native binaries.", 56, LIMESTONE, font=FONT_SERIF_SEMI, alpha=a_hdr, dy=(1.0 - a_hdr) * 16)
    draw_text(im, 1824, 106, "ZERO EXTERNAL LINKER", 21, EMERALD, font=FONT_MONO_BOLD, align="r", alpha=a_hdr)

    # Command Bar (x=96..1824, y=176..286)
    a_cmd = ease_out(u, 0.15, 0.70)
    draw_rect(draw, (96, 176, 1824, 286), fill=rgba(MASONRY, 0.96 * a_cmd), outline=rgba(BORDER, a_cmd), width=1, radius=8)
    draw_rect(draw, (96, 176, 102, 286), fill=rgba(GOLD, a_cmd))
    draw_text(
        im, 124, 196,
        "$ env -i ./bootstrap/bin/stone emit-elf | emit-arm64-elf | emit-pe | emit-macho | emit-arm64-macho",
        22, LIMESTONE, font=FONT_MONO_BOLD, alpha=a_cmd,
    )
    draw_text(im, 124, 196, "$", 22, EMERALD, font=FONT_MONO_BOLD, alpha=a_cmd)
    draw_text(
        im, 124, 240,
        "0 clang  ·  0 gcc  ·  0 ld  ·  0 link.exe  ·  0 Xcode     //     f64 · structs · Vec<i64>",
        20, GOLD, font=FONT_MONO_REG, alpha=a_cmd * 0.95,
    )

    # Five sleek architectural target cards (328px wide x 570px tall, 22px gaps -> total 1728px)
    card_w, card_h, gap = 328, 566, 22
    top_y = 324
    for i, (fmt_tag, os_name, arch_name, byte_sz, emit_cmd, check1, check2) in enumerate(TARGETS):
        t_card = 0.55 + i * 0.70
        ak = ease_out(u, t_card, t_card + 0.55)
        lock = ease_out(u, t_card + 0.25, t_card + 0.75)
        cx0 = 96 + i * (card_w + gap)
        cx1 = cx0 + card_w
        cy0 = top_y + (1.0 - ak) * 26
        cy1 = cy0 + card_h

        base_alpha = max(0.28, ak)
        border_col = mix_hex(BORDER, EMERALD, 0.75 * lock)
        draw_rect(
            draw,
            (cx0, cy0, cx1, cy1),
            fill=rgba(MASONRY, 0.96 * base_alpha),
            outline=border_col + (int(round(255 * base_alpha)),),
            width=2 if lock > 0.35 else 1,
            radius=8,
        )
        # Top animated status bar
        top_bar_col = mix_hex(GOLD, EMERALD, lock)
        bar_w = int(round((card_w - 2) * ak))
        if bar_w > 2:
            draw.rectangle((cx0 + 1, int(round(cy0 + 1)), cx0 + 1 + bar_w, int(round(cy0 + 6))), fill=top_bar_col + (255,))

        if ak <= 0.01:
            continue

        # Target index & format eyebrow
        draw_text(im, cx0 + 24, cy0 + 28, f"0{i + 1}", 18, GOLD, font=FONT_MONO_BOLD, alpha=ak)
        draw_text(im, cx1 - 24, cy0 + 28, fmt_tag, 17, MUTED, font=FONT_MONO_REG, align="r", alpha=ak)
        draw_rule(draw, cx0 + 24, cy0 + 62, cx1 - 24, BORDER, thickness=1, alpha=ak)

        # OS & Architecture title
        draw_text(im, cx0 + 24, cy0 + 88, os_name, 36, LIMESTONE, font=FONT_SANS_BOLD, alpha=ak)
        draw_text(im, cx0 + 24, cy0 + 136, arch_name, 26, CARVED, font=FONT_SANS_REG, alpha=ak * 0.92)

        # Big standalone binary size figure
        draw_text(im, cx0 + 24, cy0 + 216, "BINARY SIZE", 15, MUTED, font=FONT_SANS_BOLD, tracking=2.0, alpha=ak)
        draw_text(im, cx0 + 24, cy0 + 246, byte_sz, 50, GOLD, font=FONT_SANS_BOLD, tracking=-1.0, alpha=ak)

        # Emitter subcommand pill
        draw_rect(
            draw,
            (cx0 + 24, cy0 + 328, cx1 - 24, cy0 + 372),
            fill=rgba("#0E1326", ak),
            outline=rgba(BORDER, ak),
            width=1,
            radius=5,
        )
        draw_text(im, cx0 + card_w / 2.0, cy0 + 340, emit_cmd, 19, SKY, font=FONT_MONO_BOLD, align="c", alpha=ak)

        # Verified emerald execution box
        draw_rect(
            draw,
            (cx0 + 24, cy0 + 408, cx1 - 24, cy1 - 24),
            fill=rgba(EMERALD_DARK, 0.92 * lock),
            outline=rgba(EMERALD, 0.85 * lock),
            width=1,
            radius=6,
        )
        draw_check_badge(draw, cx0 + 52, cy0 + 448, 13, EMERALD, alpha=lock)
        draw_text(im, cx0 + 76, cy0 + 437, check1, 19, EMERALD, font=FONT_SANS_BOLD, alpha=lock)
        draw_text(im, cx0 + 38, cy0 + 486, check2, 18, LIMESTONE, font=FONT_MONO_REG, alpha=lock * 0.92)

    # Bottom verified summary bar
    a_bot = ease_out(u, 4.1, 4.8)
    draw_rect(draw, (96, 926, 1824, 996), fill=rgba(MASONRY, 0.92 * a_bot), outline=rgba(EMERALD, 0.55 * a_bot), width=1, radius=6)
    draw_check_badge(draw, 130, 961, 14, EMERALD, alpha=a_bot)
    draw_text(
        im, 158, 948,
        "5 / 5 STANDALONE TARGETS EXECUTED LIVE UNDER env -i   ·   REAL f64 + STRUCTS + Vec<i64> WORKLOAD",
        20, LIMESTONE, font=FONT_MONO_BOLD, alpha=a_bot,
    )

    fade_in = 1.0 - smoothstep(u, 0.0, 0.25)
    fade_out = smoothstep(u, 7.20, 7.50)
    return _fade_to_obsidian(im, max(fade_in, fade_out))


# ---------------------------------------------------------------------------
# Scene 4 (0:22.5 - 0:30.5): 14-Module KiCad 10 Clean Sweep & PQ Security
# ---------------------------------------------------------------------------
def render_scene4(u: float) -> Image.Image:
    im = _drafting_grid_plate().copy()
    draw = ImageDraw.Draw(im, "RGBA")

    # Masthead
    a_hdr = ease_out(u, 0.0, 0.50)
    draw_text(im, 96, 48, "04  //  BENCHMARKS & BUILT-IN SECURITY", 20, GOLD, font=FONT_SANS_BOLD, tracking=3.0, alpha=a_hdr)
    draw_text(im, 94, 80, "14-module KiCad 10 clean sweep.", 52, LIMESTONE, font=FONT_SERIF_SEMI, alpha=a_hdr, dy=(1.0 - a_hdr) * 14)
    draw_text(
        im, 1824, 98,
        "965 KB stripped CLI/FFI engine  ·  zones · .kicad_dru · STEP/VRML 3D",
        19, CARVED, font=FONT_MONO_REG, align="r", alpha=a_hdr,
    )
    draw_rule(draw, 96, 154, 1824, BORDER, thickness=1, alpha=a_hdr)
    draw_rule(draw, 96, 153, 96 + 520 * ease_out(u, 0.1, 0.8), GOLD, thickness=3, alpha=a_hdr)

    # Left Panel: 100k-seg KiCad 10 PCB DRC (x=96..1132, y=176..804)
    lx0, ly0, lx1, ly1 = 96, 176, 1132, 804
    a_left = ease_out(u, 0.12, 0.65)
    draw_rect(draw, (lx0, ly0, lx1, ly1), fill=rgba(MASONRY, 0.96 * a_left), outline=rgba(BORDER, a_left), width=1, radius=8)
    draw_text(im, lx0 + 28, ly0 + 22, "100k-seg KiCad 10 PCB DRC (16 threads)", 29, LIMESTONE, font=FONT_SANS_BOLD, alpha=a_left)
    draw_text(
        im, lx0 + 28, ly0 + 62,
        "--all-rules 451/451 exact match  ·  76.9 ms default  ·  lower is faster",
        19, EMERALD, font=FONT_MONO_REG, alpha=a_left,
    )

    # Log10 time axis from 20 ms to 10,000 ms (honest proportional log scale)
    track_x0 = lx0 + 206
    track_x1 = lx1 - 36
    track_w = track_x1 - track_x0
    log_lo, log_hi = math.log10(20.0), math.log10(11000.0)

    def log_x(ms: float) -> float:
        return track_x0 + track_w * ((math.log10(ms) - log_lo) / (log_hi - log_lo))

    # Vertical log reference ticks
    ticks = [(50, "50ms"), (100, "100ms"), (500, "500ms"), (1000, "1s"), (5000, "5s")]
    for ms_val, lbl in ticks:
        tx = int(round(log_x(ms_val)))
        draw.line([(tx, ly0 + 112), (tx, ly1 - 54)], fill=rgba(BORDER, 0.55 * a_left), width=1)
        draw_text(im, tx, ly1 - 40, lbl, 15, MUTED, font=FONT_MONO_REG, align="c", alpha=a_left * 0.85)
    draw_text(im, lx0 + 28, ly1 - 40, "log10 scale", 15, DIM, font=FONT_MONO_REG, alpha=a_left * 0.9)

    drc_rows = [
        ("Stone 0.2", 82.0, "82.0 ms", "76.9 ms default", True),
        ("C++20 -O3", 160.6, "160.6 ms", "2.09× vs Stone", False),
        ("Blood", 503.6, "503.6 ms", "6.14× vs Stone", False),
        ("KiCad 10", 6194.0, "6,194 ms", "75.6× vs Stone", False),
    ]
    for i, (name, ms_val, main_lbl, sub_lbl, is_stone) in enumerate(drc_rows):
        ak = ease_out(u, 0.35 + i * 0.28, 1.35 + i * 0.28)
        ry = ly0 + 132 + i * 112
        bh = 50
        draw_text(
            im, lx0 + 28, ry + 8,
            name, 25, GOLD if is_stone else LIMESTONE,
            font=FONT_SANS_BOLD if is_stone else FONT_SANS_SEMI, alpha=a_left,
        )
        # Track background
        draw_rect(draw, (track_x0, ry, track_x1, ry + bh), fill=rgba("#0E1326", a_left), radius=5)
        bar_end = track_x0 + (log_x(ms_val) - track_x0) * ak
        bar_col = GOLD if is_stone else (STEEL if i == 1 else STEEL_DIM)
        draw_rect(draw, (track_x0, ry, max(track_x0 + 6, bar_end), ry + bh), fill=rgba(bar_col, 0.96 * a_left), radius=5)

        # Crisp non-overlapping label placement:
        # For Stone/C++/Blood place right of bar; for KiCad 10 (92% wide) place inside bar!
        a_lbl = ease_out(u, 0.65 + i * 0.28, 1.35 + i * 0.28)
        if ms_val < 2000.0:
            draw_text(im, bar_end + 16, ry + 4, main_lbl, 25, GOLD if is_stone else LIMESTONE, font=FONT_MONO_BOLD, alpha=a_lbl)
            draw_text(im, bar_end + 16, ry + 32, sub_lbl, 16, EMERALD if is_stone else MUTED, font=FONT_MONO_REG, alpha=a_lbl)
        else:
            draw_text(im, bar_end - 16, ry + 11, f"{main_lbl}  ({sub_lbl})", 22, LIMESTONE, font=FONT_MONO_BOLD, align="r", alpha=a_lbl)

    # Top-Right Panel: 20-sheet Schematic ERC (x=1160..1824, y=176..478)
    rx0, rx1 = 1160, 1824
    a_erc = ease_out(u, 0.85, 1.45)
    draw_rect(draw, (rx0, 176, rx1, 478), fill=rgba(MASONRY, 0.96 * a_erc), outline=rgba(BORDER, a_erc), width=1, radius=8)
    draw_text(im, rx0 + 24, 196, "20-sheet Schematic ERC", 26, LIMESTONE, font=FONT_SANS_BOLD, alpha=a_erc)
    draw_text(im, rx0 + 24, 232, "--all-rules 595/595 exact", 18, EMERALD, font=FONT_MONO_REG, alpha=a_erc)

    erc_rows = [
        ("Stone 0.2", 11.1, "11.1 ms", True),
        ("C++20 -O3", 20.0, "20.0 ms", False),
        ("Blood", 58.8, "58.8 ms", False),
    ]
    e_tx0, e_tx1 = rx0 + 164, rx1 - 122
    for i, (name, ms_val, lbl, is_stone) in enumerate(erc_rows):
        ak = ease_out(u, 1.25 + i * 0.24, 2.10 + i * 0.24)
        ry = 280 + i * 62
        draw_text(im, rx0 + 24, ry + 6, name, 21, GOLD if is_stone else CARVED, font=FONT_SANS_BOLD if is_stone else FONT_SANS_REG, alpha=a_erc)
        draw_rect(draw, (e_tx0, ry, e_tx1, ry + 34), fill=rgba("#0E1326", a_erc), radius=4)
        bw = (e_tx1 - e_tx0) * (ms_val / 62.0) * ak
        draw_rect(draw, (e_tx0, ry, e_tx0 + max(6.0, bw), ry + 34), fill=rgba(GOLD if is_stone else STEEL, a_erc), radius=4)
        draw_text(im, rx1 - 24, ry + 6, lbl, 21, GOLD if is_stone else LIMESTONE, font=FONT_MONO_BOLD, align="r", alpha=a_erc)

    # Bottom-Right Panel: Peak RAM (x=1160..1824, y=502..804)
    a_ram = ease_out(u, 1.55, 2.15)
    draw_rect(draw, (rx0, 502, rx1, 804), fill=rgba(MASONRY, 0.96 * a_ram), outline=rgba(BORDER, a_ram), width=1, radius=8)
    draw_text(im, rx0 + 24, 520, "Peak RAM (100k-seg DRC)", 26, LIMESTONE, font=FONT_SANS_BOLD, alpha=a_ram)
    draw_text(im, rx0 + 24, 554, "Headless CLI/FFI (not wxWidgets desktop GUI)", 16, MUTED, font=FONT_MONO_REG, alpha=a_ram)

    ram_rows = [
        ("Stone 0.2", 46.7, "46.7 MB", True),
        ("C++20 -O3", 142.0, "142 MB", False),
        ("Blood", 286.0, "286 MB", False),
        ("KiCad 10", 785.0, "785 MB", False),
    ]
    r_tx0, r_tx1 = rx0 + 164, rx1 - 122
    for i, (name, mb_val, lbl, is_stone) in enumerate(ram_rows):
        ak = ease_out(u, 1.85 + i * 0.20, 2.65 + i * 0.20)
        ry = 594 + i * 48
        draw_text(im, rx0 + 24, ry + 4, name, 20, GOLD if is_stone else CARVED, font=FONT_SANS_BOLD if is_stone else FONT_SANS_REG, alpha=a_ram)
        draw_rect(draw, (r_tx0, ry, r_tx1, ry + 28), fill=rgba("#0E1326", a_ram), radius=4)
        bw = (r_tx1 - r_tx0) * (mb_val / 800.0) * ak
        draw_rect(draw, (r_tx0, ry, r_tx0 + max(6.0, bw), ry + 28), fill=rgba(GOLD if is_stone else STEEL, a_ram), radius=4)
        draw_text(im, rx1 - 24, ry + 4, lbl, 20, GOLD if is_stone else LIMESTONE, font=FONT_MONO_BOLD, align="r", alpha=a_ram)

    # Bottom Security & Crypto Strip (x=96..1824, y=832..1006)
    a_sec = ease_out(u, 2.65, 3.40)
    draw_rect(draw, (96, 832, 1824, 1006), fill=rgba(MASONRY, 0.96 * a_sec), outline=rgba(EMERALD, 0.55 * a_sec), width=1, radius=8)
    draw_rect(draw, (96, 832, 102, 1006), fill=rgba(EMERALD, a_sec))
    draw_text(
        im, 126, 850,
        "BUILT-IN POST-QUANTUM CRYPTOGRAPHY & SANITIZER VERIFICATION   ·   ZERO OPENSSL / LIBZSTD",
        18, EMERALD, font=FONT_MONO_BOLD, tracking=1.0, alpha=a_sec,
    )
    draw_rule(draw, 126, 882, 1796, BORDER, thickness=1, alpha=a_sec)

    sec_items = [
        (126, "998 MiB/s", "AES-NI GCM throughput", GOLD),
        (466, "X25519MLKEM768", "Live PQ-TLS 1.3 handshake", LIMESTONE),
        (890, "55/55 Zstd", "CLI interop verified", LIMESTONE),
        (1240, "ASan+LSan+UBSan", "Clean (external crypto audit pending)", EMERALD),
    ]
    for i, (sx, val, desc, col) in enumerate(sec_items):
        ak = ease_out(u, 2.85 + i * 0.18, 3.55 + i * 0.18)
        if i > 0:
            draw.line([(int(round(sx - 22)), 898), (int(round(sx - 22)), 988)], fill=rgba(BORDER, 0.7 * ak), width=1)
        draw_text(im, sx, 902, val, 31, col, font=FONT_SANS_BOLD, alpha=ak)
        draw_text(im, sx, 948, desc, 17, CARVED, font=FONT_MONO_REG, alpha=ak * 0.92)

    fade_in = 1.0 - smoothstep(u, 0.0, 0.25)
    fade_out = smoothstep(u, 7.70, 8.00)
    return _fade_to_obsidian(im, max(fade_in, fade_out))


# ---------------------------------------------------------------------------
# Scene 5 (0:30.5 - 0:37.5): 65/65 Packages & Native Petra 2D/2.5D/3D Showcase
# ---------------------------------------------------------------------------
PETRA_META = [
    ("3D", "Petra 3D Terrain", "Heightfield lighting · native rasterizer"),
    ("2.5D", "Petra 2.5D Raycaster", "Textured walls · real-time radar HUD"),
    ("2D", "Petra 2D Orbital RK4", "4-body Hohmann transfer · telemetry UI"),
]


def render_scene5(u: float) -> Image.Image:
    im = _drafting_grid_plate().copy()
    draw = ImageDraw.Draw(im, "RGBA")

    # Masthead
    a_hdr = ease_out(u, 0.0, 0.50)
    draw_text(im, 96, 52, "05  //  FIRST-PARTY ECOSYSTEM & PETRA ENGINE", 20, GOLD, font=FONT_SANS_BOLD, tracking=3.0, alpha=a_hdr)
    draw_text(im, 94, 86, "65 packages. Unified 2D, 2.5D, and 3D.", 54, LIMESTONE, font=FONT_SERIF_SEMI, alpha=a_hdr, dy=(1.0 - a_hdr) * 14)
    draw_text(im, 1824, 102, "NATIVE STONE RENDERS  ·  0 GC SWEEPS", 21, EMERALD, font=FONT_MONO_BOLD, align="r", alpha=a_hdr)
    draw_rule(draw, 96, 162, 1824, BORDER, thickness=1, alpha=a_hdr)
    draw_rule(draw, 96, 161, 96 + 480 * ease_out(u, 0.1, 0.8), GOLD, thickness=3, alpha=a_hdr)

    # Three framed native Petra showcase cards (556px wide, 30px gaps -> total 1728px)
    assets = _petra_assets()
    card_w, card_h, gap = 556, 528, 30
    top_y = 196
    img_w, img_h = 528, 330  # Exact 1.60:1 aspect ratio matching 640x400 native Petra PNGs!

    for i, (src, (dim_tag, name, desc)) in enumerate(zip(assets, PETRA_META)):
        ak = ease_out(u, 0.18 + i * 0.45, 0.95 + i * 0.45)
        if ak <= 0.005:
            continue
        cx0 = 96 + i * (card_w + gap)
        cx1 = cx0 + card_w
        cy0 = top_y + (1.0 - ak) * 36
        cy1 = cy0 + card_h

        draw_rect(
            draw,
            (cx0, cy0, cx1, cy1),
            fill=rgba(MASONRY, 0.96 * ak),
            outline=rgba(BORDER, ak),
            width=1,
            radius=8,
        )
        # Subtle Ken Burns pan inside each native render (keeps HUD cleanly in frame)
        k_pan = clamp(u / 7.0)
        zoom = lerp(1.00, 1.045, k_pan) if i == 0 else lerp(1.00, 1.028, k_pan)
        drift_x = lerp(0.495, 0.505, k_pan) if i % 2 == 0 else lerp(0.505, 0.495, k_pan)
        sw = src.width / zoom
        sh = src.height / zoom
        bx0 = clamp(src.width * drift_x - sw * 0.5, 0.0, src.width - sw)
        by0 = clamp(src.height * 0.50 - sh * 0.5, 0.0, src.height - sh)
        tile = src.resize((img_w, img_h), Image.Resampling.LANCZOS, box=(bx0, by0, bx0 + sw, by0 + sh))
        if ak < 0.995:
            matte = Image.new("RGB", (img_w, img_h), hex_rgb(MASONRY))
            tile = Image.blend(matte, tile, ak)
        ix0, iy0 = int(round(cx0 + 14)), int(round(cy0 + 14))
        im.paste(tile, (ix0, iy0))
        draw.rectangle((ix0, iy0, ix0 + img_w - 1, iy0 + img_h - 1), outline=rgba(GOLD, 0.40 * ak), width=1)

        # Dimension badge pill in card metadata area
        py = cy0 + 368
        draw_rect(
            draw,
            (cx0 + 22, py, cx0 + 96, py + 34),
            fill=rgba("#241F14", ak),
            outline=rgba(GOLD, 0.85 * ak),
            width=1,
            radius=4,
        )
        draw_text(im, cx0 + 59, py + 9, dim_tag, 18, GOLD, font=FONT_MONO_BOLD, align="c", alpha=ak)
        draw_text(im, cx0 + 112, py + 3, name, 29, LIMESTONE, font=FONT_SANS_BOLD, alpha=ak)
        draw_text(im, cx0 + 22, py + 56, desc, 19, CARVED, font=FONT_MONO_REG, alpha=ak * 0.92)
        draw_rule(draw, cx0 + 22, cy1 - 24, cx0 + 22 + (card_w - 44) * ak, GOLD, thickness=3, alpha=0.72 * ak)

    # Telemetry Bar (x=96..1824, y=760..992, 4 crisp architectural KPI cards)
    kpis = [
        ("65 / 65", "canon & pkg modules passing", EMERALD, 48),
        ("100.00 / 100.00", "release scorecard verified", GOLD, 40),
        ("42,990 req/s", "basilica-net HTTP server", LIMESTONE, 46),
        ("201–282 B", "standalone Wasm32 binaries", LIMESTONE, 48),
    ]
    kw = (1728 - 3 * 24) / 4.0  # 414px each
    for i, (num, lbl, col, sz) in enumerate(kpis):
        ak = ease_out(u, 1.50 + i * 0.26, 2.25 + i * 0.26)
        if ak <= 0.005:
            continue
        kx0 = 96 + i * (kw + 24)
        kx1 = kx0 + kw
        ky0 = 766 + (1.0 - ak) * 20
        ky1 = ky0 + 210
        draw_rect(
            draw,
            (kx0, ky0, kx1, ky1),
            fill=rgba(MASONRY, 0.96 * ak),
            outline=rgba(BORDER, ak),
            width=1,
            radius=8,
        )
        draw_rect(draw, (kx0, ky0, kx1, ky0 + 4), fill=rgba(col, 0.85 * ak))
        draw_text(im, kx0 + 26, ky0 + (48 if sz < 46 else 44), num, sz, col, font=FONT_SANS_BOLD, tracking=-1.0, alpha=ak)
        draw_text(im, kx0 + 26, ky0 + 124, lbl, 21, CARVED, font=FONT_SANS_REG, alpha=ak * 0.94)

    fade_in = 1.0 - smoothstep(u, 0.0, 0.25)
    fade_out = smoothstep(u, 6.70, 7.00)
    return _fade_to_obsidian(im, max(fade_in, fade_out))


# ---------------------------------------------------------------------------
# Scene 6 (0:37.5 - 0:45.0): Architectural Keystone Signature & Bootstrap Lockup
# ---------------------------------------------------------------------------
def render_scene6(u: float) -> Image.Image:
    # Subtle slow pull-out on the keystone backdrop darkened for centered lockup
    zoom = lerp(1.05, 1.00, clamp(u / 7.5))
    bg = _ken_burns(_hero_base_hi(), zoom, 0.42, 0.50)

    # Dark Obsidian veil + centered radial depth so lockup pops with AAA contrast
    yy, xx = np.mgrid[0:HEIGHT, 0:WIDTH].astype(np.float32)
    nx = (xx - WIDTH * 0.5) / (WIDTH * 0.5)
    ny = (yy - HEIGHT * 0.5) / (HEIGHT * 0.5)
    rad = np.sqrt(nx * nx * 0.85 + ny * ny)
    bg_arr = np.asarray(bg, dtype=np.float32)
    obs = np.array(hex_rgb(OBSIDIAN), dtype=np.float32)[None, None, :]
    veil = np.clip(0.68 + 0.24 * rad, 0.68, 0.94)[:, :, None]
    out_arr = bg_arr * (1.0 - veil) + obs * veil

    # Subtle horizontal gold sheen sweep across the keystone & centerpiece (0.35s -> 2.45s)
    sheen_p = ease_quint(u, 0.35, 2.45)
    if 0.005 < sheen_p < 0.995:
        sx = lerp(-120.0, WIDTH + 120.0, sheen_p)
        band = np.exp(-(((xx - sx) / 140.0) ** 2)) * math.sin(sheen_p * math.pi)
        gold_rgb = np.array(hex_rgb(GOLD), dtype=np.float32)[None, None, :]
        out_arr = out_arr + gold_rgb * (band[:, :, None] * 0.16)

    im = Image.fromarray(np.clip(out_arr, 0, 255).astype(np.uint8), mode="RGB")
    draw = ImageDraw.Draw(im, "RGBA")

    # Subtle centered architectural framing lines
    a_frame = ease_out(u, 0.25, 1.25)
    draw.rectangle((64, 52, WIDTH - 64, HEIGHT - 52), outline=rgba(GOLD, 0.22 * a_frame), width=1)
    for cx, cy in ((64, 52), (WIDTH - 64, 52), (64, HEIGHT - 52), (WIDTH - 64, HEIGHT - 52)):
        draw.line([(cx - 10, cy), (cx + 10, cy)], fill=rgba(GOLD, 0.65 * a_frame), width=2)
        draw.line([(cx, cy - 10), (cx, cy + 10)], fill=rgba(GOLD, 0.65 * a_frame), width=2)

    # Settles cleanly by u = 2.3s, holds completely steady for final 5.2 seconds!
    a_eye = ease_out(u, 0.25, 1.05)
    draw_text(
        im, WIDTH / 2.0, 212,
        "ZERO RUST   ·   PURE LLVM 23   ·   SELF-HOSTED",
        22, GOLD, font=FONT_SANS_BOLD, tracking=4.5, align="c",
        alpha=a_eye, dy=(1.0 - a_eye) * 16,
    )

    # Centered "STONE 0.2" lockup with two-tone color
    a_word = ease_out(u, 0.40, 1.35)
    m_stone, w_stone, _, _ = _text_mask("STONE", 174, FONT_SERIF_BOLD, 12.0)
    m_ver, w_ver, _, _ = _text_mask("0.2", 86, FONT_SANS_BOLD, 1.0)
    gap_w = 34
    tot_w = w_stone + gap_w + w_ver
    start_x = (WIDTH - tot_w) / 2.0
    draw_text(
        im, start_x, 266,
        "STONE", 174, LIMESTONE, font=FONT_SERIF_BOLD, tracking=12.0,
        alpha=a_word, dy=(1.0 - a_word) * 28,
    )
    draw_text(
        im, start_x + w_stone + gap_w, 290,
        "0.2", 86, GOLD, font=FONT_SANS_BOLD, tracking=1.0,
        alpha=a_word, dy=(1.0 - a_word) * 28,
    )

    # Expanding gold rule
    a_rule = ease_out(u, 0.85, 1.75)
    half_rule = 360.0 * a_rule
    draw_rule(draw, WIDTH / 2.0 - half_rule, 474, WIDTH / 2.0 + half_rule, GOLD, thickness=2, alpha=0.85 * a_rule)

    # Tagline
    a_tag = ease_out(u, 1.05, 1.85)
    draw_text(
        im, WIDTH / 2.0, 514,
        "Systems software, built to last.",
        46, LIMESTONE, font=FONT_SANS_REG, align="c",
        alpha=a_tag, dy=(1.0 - a_tag) * 16,
    )

    # Bootstrap command pill
    a_cmd = ease_out(u, 1.30, 2.10)
    pill_w = 780
    px0 = (WIDTH - pill_w) / 2.0
    py0 = 616 + (1.0 - a_cmd) * 18
    draw_rect(
        draw,
        (px0, py0, px0 + pill_w, py0 + 84),
        fill=rgba(MASONRY, 0.94 * a_cmd),
        outline=rgba(GOLD, 0.65 * a_cmd),
        width=2,
        radius=8,
    )
    cmd_full = "$ sh bootstrap/build-standalone.sh"
    draw_text(im, WIDTH / 2.0, py0 + 24, cmd_full, 31, LIMESTONE, font=FONT_MONO_BOLD, align="c", alpha=a_cmd)
    # Recolor leading "$" prompt cleanly in emerald
    _, w_cmd, _, _ = _text_mask(cmd_full, 31, FONT_MONO_BOLD, 0.0)
    draw_text(im, WIDTH / 2.0 - w_cmd / 2.0, py0 + 24, "$", 31, EMERALD, font=FONT_MONO_BOLD, alpha=a_cmd)

    # GitHub URL & MIT License
    a_url = ease_out(u, 1.55, 2.30)
    draw_text(
        im, WIDTH / 2.0, 756,
        "github.com/ModularDevLabs/stone   ·   MIT License",
        34, CARVED, font=FONT_MONO_REG, align="c",
        alpha=a_url, dy=(1.0 - a_url) * 14,
    )

    # Subtle bottom checksum / metadata anchor
    draw_text(
        im, WIDTH / 2.0, 944,
        "seed == s2 == s3 (2.86 MB)   ·   5 LIVE ZERO-LLVM TARGETS   ·   65/65 PACKAGES PASSING",
        18, MUTED, font=FONT_MONO_REG, tracking=1.2, align="c", alpha=a_url * 0.85,
    )

    fade_in = 1.0 - smoothstep(u, 0.0, 0.45)
    fade_out = smoothstep(u, 7.15, 7.50)
    return _fade_to_obsidian(im, max(fade_in, fade_out))


# ---------------------------------------------------------------------------
# Frame Dispatcher & Parallel Video Encoder
# ---------------------------------------------------------------------------
def render_frame(frame_idx: int) -> Image.Image:
    t = frame_idx / FPS
    if t < CUTS[1]:
        return render_scene1(t - CUTS[0])
    if t < CUTS[2]:
        return render_scene2(t - CUTS[1])
    if t < CUTS[3]:
        return render_scene3(t - CUTS[2])
    if t < CUTS[4]:
        return render_scene4(t - CUTS[3])
    if t < CUTS[5]:
        return render_scene5(t - CUTS[4])
    return render_scene6(t - CUTS[5])


def _worker_init(hero_bg_str: str) -> None:
    global _HERO_PATH
    _HERO_PATH = Path(hero_bg_str)


def _worker_render_bytes(frame_idx: int) -> tuple[int, bytes]:
    im = render_frame(frame_idx)
    return frame_idx, im.tobytes()


def render_video(work: Path, workers: int) -> float:
    start = time.monotonic()
    poster_path = work / POSTER_PROMO.name
    key_frames_arg = ",".join(f"{c:.3f}" for c in CUTS[:-1])
    cmd = [
        *FF,
        "-f", "rawvideo",
        "-pixel_format", "rgb24",
        "-video_size", f"{WIDTH}x{HEIGHT}",
        "-framerate", str(FPS),
        "-i", "-",
        "-an",
        "-vf",
        "scale=in_range=full:out_range=tv:out_color_matrix=bt709:"
        "flags=lanczos+accurate_rnd,format=yuv420p",
        "-c:v", "libx264",
        "-preset", "medium",
        "-crf", "19",
        "-profile:v", "high",
        "-level:v", "4.1",
        "-pix_fmt", "yuv420p",
        "-color_range", "tv",
        "-colorspace", "bt709",
        "-color_primaries", "bt709",
        "-color_trc", "bt709",
        "-x264-params", "aq-mode=3:aq-strength=0.88",
        "-g", "60",
        "-force_key_frames", key_frames_arg,
        "-movflags", "+faststart",
        str(work / "picture.mp4"),
    ]
    import multiprocessing as _mp
    with sp.Popen(cmd, stdin=sp.PIPE) as enc:
        try:
            assert enc.stdin is not None
            with ProcessPoolExecutor(
                max_workers=workers,
                mp_context=_mp.get_context("spawn"),
                initializer=_worker_init,
                initargs=(str(_HERO_PATH),),
            ) as pool:
                for idx, raw in pool.map(_worker_render_bytes, range(FRAME_COUNT), chunksize=8):
                    if idx == POSTER_FRAME:
                        Image.frombytes("RGB", SIZE, raw).save(poster_path, compress_level=6)
                    enc.stdin.write(raw)
                    if (idx + 1) % 150 == 0 or idx + 1 == FRAME_COUNT:
                        print(f"Frames {idx + 1:4d}/{FRAME_COUNT}  ({time.monotonic() - start:.1f}s)", flush=True)
        except BaseException:
            enc.kill()
            raise
        finally:
            if enc.stdin:
                enc.stdin.close()
        if enc.wait() != 0:
            raise RuntimeError("libx264 video encode failed")
    dur = time.monotonic() - start
    print(f"Video rendered & encoded in {dur:.2f}s", flush=True)
    return dur


# ---------------------------------------------------------------------------
# Neural Narration Synthesis (edge-tts) + Synced WebVTT
# ---------------------------------------------------------------------------
def _fmt_vtt_time(sec: float) -> str:
    sec = max(0.0, sec)
    hh = int(sec // 3600)
    mm = int((sec % 3600) // 60)
    ss = sec % 60.0
    return f"{hh:02d}:{mm:02d}:{ss:06.3f}"


async def _tts_synth_line(text: str, mp3_path: Path) -> None:
    import edge_tts

    last_err: Exception | None = None
    for attempt in range(1, 9):
        try:
            comm = edge_tts.Communicate(
                text,
                TTS_VOICE,
                rate=TTS_RATE,
                connect_timeout=12,
                receive_timeout=20,
            )
            await comm.save(str(mp3_path))
            if mp3_path.is_file() and mp3_path.stat().st_size > 1024:
                return
        except Exception as exc:
            last_err = exc
            wait = 1.2 * attempt
            print(f"  edge-tts retry {attempt}/8 ({type(exc).__name__}), sleeping {wait:.1f}s...", flush=True)
            await asyncio.sleep(wait)
    raise RuntimeError(f"edge-tts failed after retries: {last_err}")


def _decode_mono_f32(path: Path) -> np.ndarray:
    raw = sp.check_output(
        [*FF, "-i", str(path), "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"]
    )
    return np.frombuffer(raw, dtype="<f4").astype(np.float64)


def _trim_silence(samples: np.ndarray, thresh: float = 0.0045, pad_s: float = 0.035) -> np.ndarray:
    nz = np.where(np.abs(samples) > thresh)[0]
    if len(nz) == 0:
        return samples
    pad = int(round(pad_s * SR))
    i0 = max(0, int(nz[0]) - pad)
    i1 = min(len(samples), int(nz[-1]) + pad)
    seg = samples[i0:i1].copy()
    # Micro fade in/out to guarantee zero clicks
    fade = min(int(0.012 * SR), len(seg) // 4)
    if fade > 0:
        seg[:fade] *= np.linspace(0.0, 1.0, fade)
        seg[-fade:] *= np.linspace(1.0, 0.0, fade)
    return seg


def _time_fit_audio(samples: np.ndarray, target_dur: float, work: Path, tag: str) -> np.ndarray:
    """Apply subtle pitch-preserving rubberband tempo adjustment only if needed."""
    cur_dur = len(samples) / SR
    if cur_dur <= target_dur:
        return samples
    ratio = cur_dur / target_dur
    # Keep stretch transparent & natural
    in_wav = work / f"{tag}_in.f32"
    out_wav = work / f"{tag}_out.f32"
    samples.astype("<f4").tofile(in_wav)
    sp.run(
        [
            *FF,
            "-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", str(in_wav),
            "-af", f"rubberband=tempo={ratio:.5f}:formant=preserved:pitchq=quality",
            "-f", "f32le", "-ar", str(SR), "-ac", "1", str(out_wav),
        ],
        check=True,
    )
    fitted = np.fromfile(out_wav, dtype="<f4").astype(np.float64)
    return _trim_silence(fitted, pad_s=0.02)


def generate_narration(work: Path) -> list[tuple[int, float, float, list[str]]]:
    """Synthesize all 6 voiceover lines with edge-tts, assemble 45.0s FLAC + VTT."""
    SOURCE.mkdir(parents=True, exist_ok=True)
    track = np.zeros(AUDIO_SAMPLES, dtype=np.float64)
    cues: list[tuple[int, float, float, list[str]]] = []

    print(f"Synthesizing neural narration via {TTS_VOICE} ({TTS_RATE})...", flush=True)
    for scene_id, start_s, max_end_s, tts_text, vtt_lines in NARRATION_SCRIPT:
        mp3 = work / f"vo_s{scene_id}.mp3"
        asyncio.run(_tts_synth_line(tts_text, mp3))
        raw = _trim_silence(_decode_mono_f32(mp3))
        slot_dur = max_end_s - start_s
        orig_dur = len(raw) / SR
        if orig_dur > slot_dur:
            raw = _time_fit_audio(raw, slot_dur, work, f"s{scene_id}")
        final_dur = len(raw) / SR
        # Center slightly inside available slot when shorter for crisp breathing room
        slack = max(0.0, slot_dur - final_dur)
        actual_start = start_s + min(0.18, slack * 0.35)
        i0 = int(round(actual_start * SR))
        i1 = min(AUDIO_SAMPLES, i0 + len(raw))
        track[i0:i1] += raw[: i1 - i0]
        actual_end = actual_start + (i1 - i0) / SR
        cues.append((scene_id, actual_start, actual_end, vtt_lines))
        print(
            f"  Scene {scene_id}: {actual_start:5.2f}s -> {actual_end:5.2f}s "
            f"(orig {orig_dur:.2f}s, slot {slot_dur:.2f}s)",
            flush=True,
        )
        time.sleep(0.55)

    # Save 45.000s 48kHz mono lossless narration.flac
    raw_f32 = work / "narration_45s.f32"
    np.clip(track, -0.99, 0.99).astype("<f4").tofile(raw_f32)
    staged_flac = work / "narration.flac"
    sp.run(
        [
            *FF,
            "-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", str(raw_f32),
            "-c:a", "flac", "-compression_level", "8",
            str(staged_flac),
        ],
        check=True,
    )
    publish(staged_flac, NARRATION_FLAC)

    # Write clean, synced WebVTT captions
    vtt_parts = ["WEBVTT", ""]
    vtt_parts.append(f"{_fmt_vtt_time(0.0)} --> {_fmt_vtt_time(0.70)} line:4%")
    vtt_parts.append("[Warm architectural synth pulse]")
    vtt_parts.append("")
    for _, t0, t1, lines in cues:
        if len(lines) == 2:
            # Split duration proportionally by character length
            n0, n1 = len(lines[0]), len(lines[1])
            mid = t0 + (t1 - t0) * (n0 / max(1, n0 + n1))
            vtt_parts.append(f"{_fmt_vtt_time(t0)} --> {_fmt_vtt_time(mid)} line:4%")
            vtt_parts.append(lines[0])
            vtt_parts.append("")
            vtt_parts.append(f"{_fmt_vtt_time(mid)} --> {_fmt_vtt_time(t1)} line:4%")
            vtt_parts.append(lines[1])
            vtt_parts.append("")
        else:
            vtt_parts.append(f"{_fmt_vtt_time(t0)} --> {_fmt_vtt_time(t1)} line:4%")
            vtt_parts.append("\n".join(lines))
            vtt_parts.append("")
    vtt_parts.append(f"{_fmt_vtt_time(43.70)} --> {_fmt_vtt_time(45.00)} line:4%")
    vtt_parts.append("[Harmonic chime decays to silence]")
    vtt_parts.append("")
    NARRATION_VTT.write_text("\n".join(vtt_parts), encoding="utf-8")
    print(f"Wrote {NARRATION_FLAC.name} and {NARRATION_VTT.name}", flush=True)
    return cues


# ---------------------------------------------------------------------------
# Architectural Stereo Score + Synced Foley + Sidechain Ducking + R128 Master
# ---------------------------------------------------------------------------
def _butter(x: np.ndarray, freq, mode: str = "bandpass", order: int = 2) -> np.ndarray:
    sos = signal.butter(order, freq, btype=mode, output="sos", fs=SR)
    return signal.sosfilt(sos, x, axis=0)


def _synth_cello_voice(t: np.ndarray, freq_curve: np.ndarray, detune: float = 0.0022) -> np.ndarray:
    """Warm band-limited bowed cello-synth voice with gentle stereo richness."""
    phase_l = TAU * np.cumsum(freq_curve * (1.0 - detune)) / SR
    phase_r = TAU * np.cumsum(freq_curve * (1.0 + detune)) / SR
    # Warm harmonic series (fundamental + 2nd + 3rd + 4th + 5th, soft rolloff)
    weights = [(1, 1.00), (2, 0.56), (3, 0.30), (4, 0.16), (5, 0.09), (6, 0.05)]
    left = np.zeros_like(t)
    right = np.zeros_like(t)
    for h, w in weights:
        left += w * np.sin(h * phase_l)
        right += w * np.sin(h * phase_r + 0.25 * h)
    # Subtle slow vibrato amplitude shimmer
    lfo = 1.0 + 0.06 * np.sin(TAU * 0.22 * t)
    sig = np.column_stack([left * lfo, right * lfo]) * 0.26
    return _butter(sig, 680.0, "lowpass", order=2)


def synthesize_score_and_foley() -> np.ndarray:
    """Synthesize a crisp 45.0s minimalist architectural stereo score + foley."""
    t = np.arange(AUDIO_SAMPLES, dtype=np.float64) / SR
    bed = np.zeros((AUDIO_SAMPLES, 2), dtype=np.float64)

    # Harmonic progression across the 6 scenes (open architectural fifths in D):
    # S1 (0-7.5): D2 + A2   | S2 (7.5-15): D2 + A2 + E3
    # S3 (15-22.5): Bb1/F2 + A2 | S4 (22.5-30.5): C2/G2 + D3 (driving pulse)
    # S5 (30.5-37.5): Bb1/F2 + A3 (warm luminous opening) | S6 (37.5-45): D2 + A2 + D4 chime resolve
    f_bass = np.full_like(t, 73.416)  # D2
    f_fifth = np.full_like(t, 110.00)  # A2
    f_upper = np.full_like(t, 146.832)  # D3

    # Smooth musical root transitions between scenes
    def smooth_seg(arr: np.ndarray, t0: float, t1: float, val: float) -> None:
        mask = (t >= t0) & (t < t1)
        arr[mask] = val

    smooth_seg(f_bass, 15.0, 22.5, 58.270)   # Bb1
    smooth_seg(f_fifth, 15.0, 22.5, 116.541) # Bb2
    smooth_seg(f_upper, 15.0, 22.5, 174.614) # F3

    smooth_seg(f_bass, 22.5, 30.5, 65.406)   # C2
    smooth_seg(f_fifth, 22.5, 30.5, 130.813) # C3
    smooth_seg(f_upper, 22.5, 30.5, 195.998) # G3

    smooth_seg(f_bass, 30.5, 37.5, 58.270)   # Bb1
    smooth_seg(f_fifth, 30.5, 37.5, 146.832) # D3
    smooth_seg(f_upper, 30.5, 37.5, 220.000) # A3

    # Smooth portamento glides at transitions (60 ms)
    glide = int(0.06 * SR)
    f_bass = uniform_filter1d(f_bass, glide)
    f_fifth = uniform_filter1d(f_fifth, glide)
    f_upper = uniform_filter1d(f_upper, glide)

    bed += _synth_cello_voice(t, f_bass, detune=0.0018) * 0.92
    bed += _synth_cello_voice(t, f_fifth, detune=0.0026) * 0.68
    upper_env = np.interp(t, [0.0, 7.2, 8.2, 30.5, 37.4, 38.8, 44.8], [0.18, 0.25, 0.45, 0.62, 0.72, 0.30, 0.0])
    bed += _synth_cello_voice(t, f_upper, detune=0.0032) * upper_env[:, None]

    # Subtle sub-octave anchor (D1/Bb0/C1 warmth)
    sub_phase = TAU * np.cumsum(f_bass) / SR
    sub = np.sin(sub_phase) * 0.14
    bed += sub[:, None]

    # Gentle architectural rhythmic pulse (0.5s eighth-note damped felt pulse, active S1-S5)
    pulse_env_global = np.interp(t, [0.0, 1.2, 14.8, 22.5, 30.5, 37.2, 37.8], [0.0, 0.35, 0.48, 0.72, 0.56, 0.40, 0.0])
    beat_phase = (t % 0.50)
    beat_shape = np.exp(-beat_phase * 14.0) * (1.0 - np.exp(-beat_phase * 280.0))
    accent = np.where((np.floor(t / 0.50).astype(int) % 4) == 0, 1.0, 0.52)
    pulse_tone = np.sin(TAU * np.cumsum(f_bass * 2.0) / SR) * beat_shape * accent * pulse_env_global * 0.16
    bed[:, 0] += pulse_tone * 0.92
    bed[:, 1] += pulse_tone * 1.08

    # Master musical envelope (smooth entrance, full body, clean decay to 44.8s)
    bed_env = np.interp(t, [0.0, 0.45, 37.5, 42.2, 44.75, 45.0], [0.0, 1.0, 1.0, 0.42, 0.0, 0.0])
    bed *= bed_env[:, None]

    # --- Precision Foley & Harmonic Accents ---
    foley = np.zeros((AUDIO_SAMPLES, 2), dtype=np.float64)
    rng = np.random.default_rng(20260202)

    def place(sig: np.ndarray, when: float, gain: float, pan: float = 0.0) -> None:
        i0 = int(round(when * SR))
        if i0 < 0 or i0 >= AUDIO_SAMPLES:
            return
        n = min(len(sig), AUDIO_SAMPLES - i0)
        bal = np.array([math.sqrt(0.5 * (1.0 - pan)), math.sqrt(0.5 * (1.0 + pan))])
        foley[i0 : i0 + n] += (sig[:n] * gain)[:, None] * bal

    def chisel_hit(when: float, gain: float = 0.34, pan: float = 0.0, weight: float = 1.0) -> None:
        """Crisp damped limestone chisel impact + subtle low thud + room reflection."""
        tt = np.arange(int(0.32 * SR)) / SR
        nz = rng.normal(size=len(tt))
        body = _butter(nz, (140 * weight, 820 * weight)) * np.exp(-tt * 46.0)
        crisp = _butter(nz, (1800 * weight, 6800 * weight)) * np.exp(-tt * 145.0)
        thud = np.sin(TAU * (66.0 * weight * tt + 1.4 * (1.0 - np.exp(-tt * 88.0)))) * np.exp(-tt * 28.0)
        sig = (1.25 * body + 0.48 * crisp + 0.34 * thud) * (1.0 - np.exp(-tt * 2400.0))
        place(sig, when, gain, pan)
        place(sig, when + 0.032, gain * 0.16, -pan * 0.5)

    def tick_note(when: float, freq: float, gain: float = 0.14, pan: float = 0.0, decay: float = 11.0) -> None:
        """Clean architectural harmonic pluck/ping for UI card locks."""
        tt = np.arange(int(0.65 * SR)) / SR
        atk = 1.0 - np.exp(-tt * 900.0)
        tone = (
            1.00 * np.sin(TAU * freq * tt) * np.exp(-tt * decay)
            + 0.32 * np.sin(TAU * freq * 2.0 * tt) * np.exp(-tt * decay * 1.8)
            + 0.10 * np.sin(TAU * freq * 3.0 * tt) * np.exp(-tt * decay * 2.6)
        )
        place(tone * atk, when, gain, pan)

    def air_sweep(when: float, dur: float, gain: float = 0.08, direction: float = 1.0) -> None:
        tt = np.linspace(0.0, 1.0, int(dur * SR))
        env = np.sin(math.pi * tt) ** 2
        for side in (-1.0, 1.0):
            nz = rng.normal(size=len(tt))
            soft = _butter(nz, (120, 920)) * 1.5 + _butter(nz, (1200, 5200)) * 0.16 * tt
            pan_mod = 1.0 + 0.55 * side * direction * (2.0 * tt - 1.0)
            place(soft * env * pan_mod, when, gain, 0.72 * side)

    # Scene 1 opening air & chisel mark
    air_sweep(0.05, 1.15, gain=0.075, direction=1.0)
    chisel_hit(0.45, gain=0.20, pan=0.15, weight=0.95)

    # Crisp stone-chisel impacts at EVERY scene cut (7.5, 15.0, 22.5, 30.5, 37.5)
    for cut_t, w in ((7.50, 0.92), (15.00, 1.00), (22.50, 0.88), (30.50, 0.96), (37.50, 0.78)):
        air_sweep(cut_t - 0.55, 0.62, gain=0.07, direction=-1.0)
        chisel_hit(cut_t, gain=0.32, pan=0.0, weight=w)

    # Scene 2: 4 verification badge locks (8.80, 9.95, 11.05, 12.10)
    for idx, (at, freq) in enumerate([(8.80, 587.33), (9.95, 659.25), (11.05, 739.99), (12.10, 880.00)]):
        tick_note(at, freq, gain=0.11, pan=0.25, decay=13.0)

    # Scene 3: 5 rising harmonic ticks as the 5 OS target cards illuminate left-to-right!
    target_freqs = [293.66, 329.63, 349.23, 440.00, 587.33]  # D4, E4, F4, A4, D5
    for idx, freq in enumerate(target_freqs):
        at = 15.55 + idx * 0.70
        pan = -0.58 + idx * 0.29
        chisel_hit(at, gain=0.12, pan=pan, weight=1.35 + idx * 0.08)
        tick_note(at, freq, gain=0.15, pan=pan, decay=9.5)

    # Scene 4: benchmark lock accents (DRC, ERC, RAM, PQ security strip)
    for at, pan in [(22.85, -0.30), (23.75, 0.30), (24.45, 0.30), (25.35, 0.0)]:
        chisel_hit(at, gain=0.14, pan=pan, weight=1.18)

    # Scene 5: 3 Petra frame reveals
    for idx in range(3):
        at = 30.68 + idx * 0.45
        pan = -0.45 + idx * 0.45
        air_sweep(at, 0.42, gain=0.055, direction=1.0)
        tick_note(at + 0.14, 440.0 * (1.0 + 0.125 * idx), gain=0.10, pan=pan, decay=11.0)

    # Scene 6: Warm resonant harmonic D4 / A4 / D5 chime at 37.50s decaying smoothly to 44.8s!
    chime_t = np.arange(int(7.30 * SR)) / SR
    atk = 1.0 - np.exp(-chime_t * 320.0)
    chime_l = (
        0.52 * np.sin(TAU * 293.665 * chime_t) * np.exp(-chime_t * 0.62)
        + 0.36 * np.sin(TAU * 440.000 * chime_t) * np.exp(-chime_t * 0.78)
        + 0.24 * np.sin(TAU * 587.330 * chime_t) * np.exp(-chime_t * 1.05)
        + 0.10 * np.sin(TAU * 880.000 * chime_t) * np.exp(-chime_t * 1.65)
    ) * atk
    chime_r = (
        0.50 * np.sin(TAU * 293.950 * chime_t + 0.15) * np.exp(-chime_t * 0.64)
        + 0.38 * np.sin(TAU * 440.350 * chime_t + 0.25) * np.exp(-chime_t * 0.76)
        + 0.22 * np.sin(TAU * 587.800 * chime_t + 0.35) * np.exp(-chime_t * 1.02)
        + 0.10 * np.sin(TAU * 880.600 * chime_t + 0.45) * np.exp(-chime_t * 1.60)
    ) * atk
    # Fade tail gently to absolute silence before 44.80s
    chime_tail = np.clip((7.25 - chime_t) / 0.60, 0.0, 1.0)
    chime_stereo = np.column_stack([chime_l * chime_tail, chime_r * chime_tail]) * 0.28
    i_chime = int(round(37.50 * SR))
    n_c = min(len(chime_stereo), AUDIO_SAMPLES - i_chime)
    foley[i_chime : i_chime + n_c] += chime_stereo[:n_c]

    # Subtle stereo echo taps on the final chime
    for idx, (dly, g_tap) in enumerate([(0.34, 0.14), (0.68, 0.09), (1.08, 0.05)]):
        sh = int(round(dly * SR))
        src_slice = chime_stereo[: max(0, n_c - sh)]
        if idx % 2 == 1:
            src_slice = src_slice[:, ::-1]
        foley[i_chime + sh : i_chime + sh + len(src_slice)] += src_slice * g_tap

    music = _butter(bed + foley, 26.0, "highpass", order=2)
    return music


def mix_audio(voice: bool = True) -> np.ndarray:
    """Sidechain-duck the stereo music bed (-5 dB) under processed studio narration."""
    music = synthesize_score_and_foley()
    t = np.arange(AUDIO_SAMPLES, dtype=np.float64) / SR
    if not voice:
        mix = music
    else:
        vo = _decode_mono_f32(NARRATION_FLAC)
        if len(vo) < AUDIO_SAMPLES:
            vo = np.pad(vo, (0, AUDIO_SAMPLES - len(vo)))
        else:
            vo = vo[:AUDIO_SAMPLES]

        # Clean broadcast vocal chain: 80 Hz HPF + warm presence lift + smooth soft-knee comp
        vo = _butter(vo, 80.0, "highpass", order=2)
        vo += 0.14 * _butter(vo, (1600.0, 4400.0), "bandpass", order=2)
        rms = uniform_filter1d(vo * vo, int(0.065 * SR))
        lvl_db = 10.0 * np.log10(np.maximum(rms, 1e-10))
        red_db = uniform_filter1d(np.clip(0.55 * (lvl_db + 23.0), -1.5, 10.0), int(0.030 * SR))
        vo_proc = 0.72 * np.tanh(vo * 10.0 ** ((9.5 - red_db) / 20.0) / 0.72)

        # Smooth sidechain detector -> -5.0 dB music ducking + gentle speech-band carve
        active = uniform_filter1d(np.clip((lvl_db + 50.0) / 16.0, 0.0, 1.0), int(0.28 * SR))
        duck = uniform_filter1d(np.minimum(1.0, active * 1.75), int(0.22 * SR))
        speech_band = _butter(music.mean(axis=1), (350.0, 3800.0), "bandpass", order=2)
        music_ducked = music - (0.20 * duck * speech_band)[:, None]
        music_ducked *= 10.0 ** ((-2.0 - 5.0 * duck[:, None]) / 20.0)
        mix = music_ducked + vo_proc[:, None]

    # Guaranteed silence ramp into 45.000s end
    mix *= np.clip((44.96 - t) / 0.36, 0.0, 1.0)[:, None]
    return np.ascontiguousarray(mix, dtype="<f4")


def measure_r128(path: Path) -> tuple[float, float, float]:
    res = sp.run(
        [
            "ffmpeg", "-nostats", "-hide_banner", "-nostdin",
            "-i", str(path), "-vn",
            "-af", "ebur128=peak=true:framelog=verbose",
            "-f", "null", "-",
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    tail = res.stderr.rsplit("Summary:", 1)[-1]

    def grab(name: str) -> float:
        m = re.search(rf"{name}:\s*([-+.0-9]+)", tail)
        if not m:
            raise ValueError(f"Missing {name} in ebur128 output")
        return float(m.group(1))

    return grab("I"), grab("LRA"), grab("Peak")


def _aac_encoder() -> str:
    encoders = sp.check_output(["ffmpeg", "-hide_banner", "-encoders"], text=True)
    return "libfdk_aac" if "libfdk_aac" in encoders.split() else "aac"


def encode_audio(work: Path, voice: bool = True) -> Path:
    """Master stereo mix via EBU R128 loudnorm + iterative decoded AAC verification."""
    start = time.monotonic()
    raw = work / "mix_raw.f32"
    mix_audio(voice=voice).tofile(raw)

    # Pass 1: Measure EBU R128 stats for linear loudnorm
    p1 = sp.run(
        [
            "ffmpeg", "-hide_banner", "-nostdin",
            "-f", "f32le", "-ar", str(SR), "-ac", "2", "-i", str(raw),
            "-af", "loudnorm=I=-14:TP=-1.5:LRA=6:print_format=json",
            "-f", "null", "-",
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    m = re.search(r"\{[^{}]*\"input_i\"[^{}]*\}", p1.stderr, re.S)
    if not m:
        raise RuntimeError("loudnorm pass 1 did not output JSON metrics")
    st = json.loads(m.group(0))

    norm_wav = work / "mix_norm.f32"
    sp.run(
        [
            *FF,
            "-f", "f32le", "-ar", str(SR), "-ac", "2", "-i", str(raw),
            "-af",
            f"loudnorm=I=-14:TP=-1.5:LRA=6:linear=true:"
            f"measured_I={st['input_i']}:measured_TP={st['input_tp']}:"
            f"measured_LRA={st['input_lra']}:measured_thresh={st['input_thresh']}:"
            f"offset={st['target_offset']},"
            f"aresample={SR},apad=whole_len={AUDIO_SAMPLES},atrim=end_sample={AUDIO_SAMPLES}",
            "-f", "f32le", "-ar", str(SR), "-ac", "2", str(norm_wav),
        ],
        check=True,
    )

    aac_codec = _aac_encoder()
    dest = work / "mix.m4a"
    gain_db = 0.0
    ceiling_db = -1.55
    for _ in range(6):
        af = (
            f"volume={gain_db:.3f}dB,aresample=192000,"
            f"alimiter=limit={10 ** (ceiling_db / 20.0):.7f}:attack=5:release=100:"
            f"level=false:latency=true,aresample={SR},"
            f"apad=whole_len={AUDIO_SAMPLES},atrim=end_sample={AUDIO_SAMPLES}"
        )
        sp.run(
            [
                *FF,
                "-f", "f32le", "-ar", str(SR), "-ac", "2", "-i", str(norm_wav),
                "-af", af,
                "-c:a", aac_codec, "-b:a", "192k",
                "-ar", str(SR), "-ac", "2",
                "-movflags", "+faststart",
                str(dest),
            ],
            check=True,
        )
        lvl, lra, peak = measure_r128(dest)
        print(f"Decoded AAC: {lvl:.1f} LUFS / LRA {lra:.1f} LU / TP {peak:.1f} dBTP", flush=True)
        if abs(lvl + 14.0) <= 0.05 and peak <= -1.45:
            print(f"Audio mastered in {time.monotonic() - start:.2f}s", flush=True)
            return dest
        gain_db += -14.0 - lvl
        if peak > -1.45:
            ceiling_db -= (peak + 1.55)
    raise RuntimeError("Could not converge decoded AAC to -14.0 LUFS / <= -1.5 dBTP")


# ---------------------------------------------------------------------------
# Muxing, Verification, Keyframe Extraction & Atomic Publishing
# ---------------------------------------------------------------------------
def publish(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    tmp = dst.with_name(f".{dst.name}.{os.getpid()}.tmp")
    try:
        shutil.copyfile(src, tmp)
        tmp.replace(dst)
    finally:
        tmp.unlink(missing_ok=True)


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_master(path: Path) -> dict:
    data = json.loads(
        sp.check_output(
            ["ffprobe", "-v", "error", "-of", "json", "-show_streams", "-show_format", str(path)]
        )
    )
    if len(data["streams"]) != 2:
        raise ValueError(f"Expected 2 streams, found {len(data['streams'])}")
    video, audio = data["streams"]
    for track, expected in [
        (
            video,
            dict(
                codec_name="h264",
                width=WIDTH,
                height=HEIGHT,
                pix_fmt="yuv420p",
                r_frame_rate=f"{FPS}/1",
                avg_frame_rate=f"{FPS}/1",
                nb_frames=str(FRAME_COUNT),
                profile="High",
                level=41,
                color_primaries="bt709",
                color_transfer="bt709",
                color_space="bt709",
            ),
        ),
        (
            audio,
            dict(
                codec_name="aac",
                sample_rate=str(SR),
                channels=2,
                channel_layout="stereo",
            ),
        ),
    ]:
        for k, v in expected.items():
            if track.get(k) != v:
                raise ValueError(f"{path.name}: {k}={track.get(k)!r}, expected {v!r}")

    for part in (video, audio, data["format"]):
        if abs(float(part["duration"]) - SECONDS) > 0.02:
            raise ValueError(f"{path.name}: duration={part['duration']}, expected {SECONDS}")

    # Verify faststart (moov atom before mdat)
    with path.open("rb") as f:
        boxes = []
        while head := f.read(8):
            sz = int.from_bytes(head[:4], "big")
            boxes.append(head[4:8])
            if sz == 1:
                sz = int.from_bytes(f.read(8), "big") - 8
            if sz < 8:
                break
            f.seek(sz - 8, 1)
    if boxes.index(b"moov") > boxes.index(b"mdat"):
        raise ValueError(f"{path.name}: moov box appears after mdat (missing faststart)")

    # Full decode integrity check (zero errors)
    dec = sp.run(
        ["ffmpeg", "-v", "error", "-i", str(path), "-f", "null", "-"],
        capture_output=True,
        text=True,
    )
    if dec.returncode != 0 or dec.stderr.strip():
        raise RuntimeError(f"Decode errors in {path.name}: {dec.stderr}")

    lvl, lra, peak = measure_r128(path)
    if abs(lvl + 14.0) > 0.15 or peak > -1.0:
        raise ValueError(f"Unexpected loudness {lvl:.1f} LUFS / {peak:.1f} dBTP")

    digest = sha256_file(path)
    size_bytes = path.stat().st_size
    print(f"VERIFIED {path.name}: {size_bytes:,} bytes | {video['width']}x{video['height']} @ {FPS}fps | {data['format']['duration']}s")
    print(f"  Video: H.264 {video['profile']} L{video['level']} {video['pix_fmt']} BT.709 faststart | {video.get('bit_rate')} bps")
    print(f"  Audio: AAC {audio.get('profile')} {audio['sample_rate']} Hz stereo | {audio.get('bit_rate')} bps")
    print(f"  R128 : {lvl:.1f} LUFS integrated | LRA {lra:.1f} LU | True Peak {peak:.1f} dBTP")
    print(f"  SHA256: {digest}", flush=True)
    return {
        "size_bytes": size_bytes,
        "duration": float(data["format"]["duration"]),
        "video": video,
        "audio": audio,
        "lufs": lvl,
        "lra": lra,
        "true_peak": peak,
        "sha256": digest,
    }


def extract_keyframes(master_path: Path, work: Path) -> None:
    """Decode exact mid-scene frames from the final MP4 into keyframes/s1.png..s6.png."""
    KEYFRAMES_DIR.mkdir(parents=True, exist_ok=True)
    select = "+".join(f"eq(n,{int(round(t * FPS))})" for t in KEY_TIMES)
    sp.run(
        [
            *FF,
            "-xerror",
            "-i", str(master_path),
            "-an",
            "-vf", f"select='{select}',scale=1280:720:in_color_matrix=bt709:flags=lanczos",
            "-fps_mode", "vfr",
            "-compression_level", "6",
            str(work / "s%d.png"),
        ],
        check=True,
    )
    for i in range(1, 7):
        src = work / f"s{i}.png"
        with Image.open(src) as im:
            im.verify()
        publish(src, KEYFRAMES_DIR / f"s{i}.png")


def mux_and_publish(work: Path) -> dict:
    staged = work / MASTER_PROMO.name
    sp.run(
        [
            *FF,
            "-i", str(work / "picture.mp4"),
            "-i", str(work / "mix.m4a"),
            "-map", "0:v:0",
            "-map", "1:a:0",
            "-map_metadata", "-1",
            "-c", "copy",
            "-bsf:v",
            "h264_metadata=colour_primaries=1:transfer_characteristics=1:"
            "matrix_coefficients=1:sample_aspect_ratio=1/1:video_full_range_flag=0",
            "-aspect:v", "16:9",
            "-color_primaries:v", "bt709",
            "-color_trc:v", "bt709",
            "-colorspace:v", "bt709",
            "-color_range:v", "tv",
            "-metadata", "title=Stone 0.2.0 Launch Commercial",
            "-metadata:s:a:0", "language=eng",
            "-movflags", "+faststart",
            str(staged),
        ],
        check=True,
    )
    metrics = verify_master(staged)
    extract_keyframes(staged, work)
    publish(work / POSTER_PROMO.name, POSTER_PROMO)
    publish(work / POSTER_PROMO.name, POSTER_ASTRA)
    publish(staged, MASTER_PROMO)
    publish(staged, MASTER_ASTRA)
    print(f"Published {MASTER_PROMO}, {MASTER_ASTRA}, {POSTER_PROMO}, {POSTER_ASTRA}", flush=True)
    return metrics


def render_keyframes_only() -> None:
    """Fast visual layout check: render only s1..s6 and poster without encoding video."""
    KEYFRAMES_DIR.mkdir(parents=True, exist_ok=True)
    for idx, t in enumerate(KEY_TIMES, start=1):
        im = render_frame(int(round(t * FPS)))
        out = KEYFRAMES_DIR / f"s{idx}.png"
        im.resize((1280, 720), Image.Resampling.LANCZOS).save(out, compress_level=5)
        if idx == 1:
            im.save(POSTER_PROMO, compress_level=6)
            im.save(POSTER_ASTRA, compress_level=6)
        print(f"Previewed {out.name} (t={t:.1f}s)", flush=True)


def main() -> None:
    global _HERO_PATH
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--hero-bg", type=Path, default=DEFAULT_HERO_BG, help="Path to 16:9 hero keystone backdrop")
    parser.add_argument("--workers", type=int, default=min(16, os.cpu_count() or 4), help="Parallel CPU render workers")
    parser.add_argument("--regen-voice", action="store_true", help="Force regeneration of edge-tts narration & VTT")
    parser.add_argument("--keyframes-only", action="store_true", help="Render 6 preview keyframes + poster only")
    parser.add_argument("--verify", action="store_true", help="Verify existing delivered MP4 master")
    args = parser.parse_args()

    _HERO_PATH = args.hero_bg

    if args.verify:
        verify_master(MASTER_PROMO)
        verify_master(MASTER_ASTRA)
        return

    if args.keyframes_only:
        render_keyframes_only()
        return

    t0 = time.monotonic()
    with tempfile.TemporaryDirectory(prefix="stone_commercial_", dir="/tmp") as tmpdir:
        work = Path(tmpdir)
        if args.regen_voice or not NARRATION_FLAC.is_file() or not NARRATION_VTT.is_file():
            generate_narration(work)
        else:
            # Verify existing narration matches 45.0s duration; regenerate if stale 40s file
            dur = float(
                sp.check_output(
                    ["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "default=nw=1:nk=1", str(NARRATION_FLAC)]
                ).strip()
            )
            if abs(dur - SECONDS) > 0.2:
                generate_narration(work)
        render_video(work, workers=args.workers)
        encode_audio(work, voice=True)
        mux_and_publish(work)
    print(f"All deliverables built & verified in {time.monotonic() - t0:.2f}s", flush=True)


if __name__ == "__main__":
    main()
