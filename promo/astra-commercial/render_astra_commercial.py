#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.13,<3.14"
# dependencies = [
#     "edge-tts==7.4.3",
#     "moderngl==5.13.0",
#     "numpy==2.5.5",
#     "pillow==13.0.0",
#     "scipy==1.18.1",
# ]
# ///
"""Carved in Stone. Rebuild the 45-second Stone 0.2.0 launch film and poster.

The checked-in voice stem keeps normal builds offline. The renderer draws a
3D monolith, composites the native captures and runs the three WebAssembly
modules. All times below are relative to the start of the film unless noted.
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
from functools import lru_cache
from pathlib import Path

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
os.environ.setdefault("OMP_NUM_THREADS", "1")

import moderngl as gl
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import signal
from scipy.ndimage import uniform_filter1d, zoom

HERE = Path(__file__).resolve().parent
PROMO = HERE.parent
ROOT = HERE.parents[1]
SOURCE = HERE / "source"
SHOWCASE = ROOT / "assets" / "showcase"
KEYFRAMES_DIR = HERE / "keyframes"
MASTER_PROMO = PROMO / "stone_commercial.mp4"
POSTER_PROMO = PROMO / "stone_commercial_poster.png"
MASTER_ASTRA = HERE / "stone_astra_commercial.mp4"
POSTER_ASTRA = HERE / "stone_astra_poster.png"
NARRATION_FLAC = SOURCE / "narration.flac"
NARRATION_VTT = SOURCE / "narration.en.vtt"

WIDTH, HEIGHT = SIZE = (1920, 1080)
FPS, SR, SECONDS = 30, 48000, 45
FRAME_COUNT = FPS * SECONDS
AUDIO_SAMPLES = SR * SECONDS
CUTS = (0., 7., 16., 23.5, 31.5, 39.5, 45.)
KEY_TIMES = (5., 13.2, 21.5, 30., 36.5, 43.)
POSTER_FRAME = int(5 * FPS)
TAU = 2 * math.pi
FF = ["ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error", "-y"]

OBSIDIAN, PANEL, RULE = "#080809", "#0e0e10", "#242428"
WHITE, SILVER, MUTED = "#f4f4f6", "#d6d6dc", "#8f8f96"
BLUE, EDGE, ACCENT = "#002FA7", "#1344D8", "#5B84FF"
# Each sentence is timed independently. Captions use the spelling on screen.
TTS_VOICE = "en-US-AndrewMultilingualNeural"
DISCLOSURE = "Cryptography and PQ-TLS have not been independently audited."
# Start, latest end, delivery rate, spoken text, caption
LINES = [
    (0.48, 2.67, "+0%", "Welcome to the new Stone Age.",
     "Welcome to the New Stone Age."),
    (2.82, 6.73, "+5%", "Stone's compiler and runtime are written entirely in Stone.",
     "Stone’s compiler and runtime are written entirely in Stone."),
    (7.16, 10.89, "+3%", "One billion rows in one point zero one seconds.",
     "One billion rows in 1.01 seconds."),
    (11.00, 15.85, "+6%", "A hundred thousand circuit board tracks checked in under eighty-two milliseconds.",
     "100,000 circuit board tracks checked in under 82 milliseconds."),
    (16.18, 19.32, "+4%", "Stone checks memory safety at compile time.",
     "Stone checks memory safety at compile time."),
    (19.58, 23.36, "+7%", "It builds for five native targets without L L V M.",
     "It builds for five native targets without LLVM."),
    (23.71, 27.53, "+2%", "Eight Blender models bring the world of Solstice to life.",
     "Eight Blender models bring the world of Solstice to life."),
    (27.73, 31.24, "+3%", "From a mammoth's tusks to the northern lights.",
     "From a mammoth’s tusks to the northern lights."),
    (31.64, 34.67, "+4%", "Three WebAssembly demos. Zero imports.",
     "Three WebAssembly demos. Zero imports."),
    (34.78, 39.35, "+7%", "Cryptography and P Q T L S have not been independently audited.",
     DISCLOSURE),
    (39.70, 42.15, "+3%", "Stone zero point two point zero.",
     "Stone 0.2.0."),
    (42.35, 44.65, "-4%", "Welcome to the new Stone Age.",
     "Welcome to the New Stone Age."),
]


def clamp(k: float) -> float:
    return max(0., min(1., k))


def smooth(t: float, start: float, end: float) -> float:
    k = clamp((t - start) / (end - start))
    return k * k * (3 - 2 * k)


def arrive(t: float, start: float, end: float) -> float:
    return 1 - (1 - clamp((t - start) / (end - start))) ** 4


def mineral_texture() -> bytes:
    """Tileable value noise and a fractured, multiscale basalt height map."""
    rng = np.random.default_rng(23)
    side = 1024
    surface = np.zeros((side, side), dtype=np.float32)
    for i in range(3, 11):
        n = 2 ** i
        layer = rng.standard_normal((n, n), dtype=np.float32)
        if n < side:
            layer = zoom(layer, side / n, order=1, mode="grid-wrap", grid_mode=True)
        surface += (np.abs(layer) - .64) * 2 ** (-.51 * (i - 3))
    height = np.clip(.5 + .175 * (surface - surface.mean()) / surface.std(), 0., 1.)
    noise = rng.integers(0, 256, size=surface.shape, dtype=np.uint8)
    return np.dstack([noise, np.round(255 * height).astype(np.uint8)]).tobytes()


@lru_cache(maxsize=1)
def studio():
    """Headless OpenGL context. Keep the GPU, textures and program on one thread."""
    # Prefer Mesa's deterministic software rasterizer on GLVND Linux hosts.
    # Inherit externally chosen EGL vendors on dedicated render machines.
    mesa = "/usr/share/glvnd/egl_vendor.d/50_mesa.json"
    if Path(mesa).exists() and "__EGL_VENDOR_LIBRARY_FILENAMES" not in os.environ:
        os.environ["__EGL_VENDOR_LIBRARY_FILENAMES"] = mesa
        os.environ.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
        os.environ.setdefault("EGL_PLATFORM", "surfaceless")
    ctx = gl.create_standalone_context(require=330, backend="egl")
    print(f"Rendering on {ctx.info['GL_RENDERER']}", flush=True)
    program = ctx.program(
        vertex_shader="""#version 330 core
        void main() {
            vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
            gl_Position = vec4(pos * 2. - 1., 0., 1.);
        }""",
        fragment_shader=(SOURCE / "section.glsl").read_text(),
    )
    tex = ctx.texture((1024, 1024), 2, mineral_texture())
    tex.use(0)
    fbo = ctx.simple_framebuffer((WIDTH * 2, HEIGHT * 2), components=4)
    program["resolution"].value = fbo.size
    program["iterations"].value = (96, 46, 18, 5)
    program["layers"].value = (6, 3)
    vao = ctx.vertex_array(program, [])
    return program, vao, fbo, tex


def monolith(t: float, ending: bool = False) -> Image.Image:
    """Reframe the physical subject via a lens shift during both dolly shots."""
    program, vao, fbo, tex = studio()
    fbo.use()
    tex.use(0)
    if ending:
        k = arrive(t, 0., 2.7)
        values = dict(
            time=19. + t, azimuth=-.66 + .34 * k + .022 * t, elevation=-.135 + .028 * k,
            distanceToStone=3.11 + 1.66 * k - .019 * t,
            centre=(720 - 238 * k, 490 + 30 * k), sun=(465, 550),
            solarRadius=.356, spill=.74, reveal=1., negativeSpace=-.997 * k,
        )
    else:
        k = arrive(t, 0., 3.)
        values = dict(
            time=t, azimuth=.90 - .40 * k - .017 * t, elevation=-.20 + .077 * k,
            distanceToStone=1.22 + 3.61 * k - .031 * t,
            centre=(894 + 538 * k, 688 - 187 * k), sun=(1446, 546),
            solarRadius=.369 + .002 * t, spill=.04 + .76 * smooth(t, .12, 2.5),
            reveal=smooth(t, .04, .62), negativeSpace=.995 * k,
        )
    for name, value in values.items():
        program[name].value = value
    vao.render(gl.TRIANGLES, vertices=3)
    image = Image.frombytes("RGB", fbo.size, fbo.read(components=3, alignment=1))
    return image.resize(SIZE, Image.Resampling.LANCZOS)


# Typography is composited in the output colour space, after the 3D pass.
# Sizes are in design pixels. Text origins refer to ink, not font em boxes.
@lru_cache(maxsize=3)
def font_file(name: str) -> Path:
    """Find the exact font by file name even when distributions install it elsewhere."""
    directory = "adwaita-sans-fonts" if name.startswith("Adwaita") else "fira-code"
    path = Path("/usr/share/fonts") / directory / name
    if path.is_file():
        return path
    if shutil.which("fc-list"):
        paths = sp.check_output(["fc-list", "-f", "%{file}\\n"], text=True).splitlines()
        for path in map(Path, paths):
            if path.name == name:
                return path
    raise FileNotFoundError(f"Install {name} to use the film's type settings.")


@lru_cache(maxsize=96)
def font(face: str | int, size: int) -> ImageFont.FreeTypeFont:
    if isinstance(face, int):
        f = ImageFont.truetype(font_file("AdwaitaSans-Regular.ttf"), size)
        f.set_variation_by_axes([32, face])
        return f
    return ImageFont.truetype(font_file(f"FiraCode-{face}.ttf"), size)


@lru_cache(maxsize=384)
def letters(s: str, size: int, face: str | int, spacing: float, stretch: float) -> Image.Image:
    k = 2 if size > 70 else 3
    f = font(face, size * k)
    pad = size * k
    width = math.ceil(f.getlength(s) + 2 * pad + max(0, spacing * k * len(s)))
    canvas = Image.new("L", (width, 3 * pad))
    d = ImageDraw.Draw(canvas)
    if spacing:
        x = pad
        for i, ch in enumerate(s):
            d.text((x, pad * 2), ch, 255, font=f, anchor="ls")
            x += f.getlength(s[i:i+2]) - f.getlength(s[i+1:i+2]) + spacing * k
    else:
        d.text((pad, 2 * pad), s, 255, font=f, anchor="ls")
    mask = canvas.crop(canvas.getbbox())
    return mask.resize((round(mask.width / k * stretch), round(mask.height / k)), Image.Resampling.LANCZOS)


def text(im, x, y, s, size, colour=WHITE, face=600, *, align="left", alpha=1.,
         spacing=0., stretch=1., lift=0.) -> int:
    """Fail during rendering if any two lines collide or cross title safety."""
    mask = letters(s, size, face, spacing, stretch)
    w, h = mask.size
    if alpha <= .002:
        return w
    x = round(x - {"left": 0, "right": w, "centre": w / 2}[align])
    y = round(y + (1 - alpha) * lift)
    if x < 64 or y < 52 or x + w > WIDTH - 64 or y + h > HEIGHT - 52:
        raise ValueError(f"Title outside safe area: {s} @ {(x, y, w, h)}")
    boxes = im.info.setdefault("titles", [])
    for x0, y0, x1, y1, previous in boxes:
        if x < x1 and x + w > x0 and y < y1 and y + h > y0:
            raise ValueError(f"Overlapping titles: {s!r} and {previous!r}")
    boxes.append((x, y, x + w, y + h, s))
    if alpha < .999:
        mask = mask.point(lambda p: round(p * alpha))
    im.paste(colour, (x, y, x + w, y + h), mask)
    return w


def rect(im, x, y, w, h, colour, opacity=1.):
    if w < .5 or h < .5 or opacity <= .002:
        return
    xy = (round(x), round(y), round(x + w) - 1, round(y + h) - 1)
    ImageDraw.Draw(im, "RGBA").rectangle(xy, colour + f"{round(255*clamp(opacity)):02x}")


@lru_cache(maxsize=16)
def chisel(w: int, h: int):
    """A repeatable, rough-cut ink edge like the site's stamp."""
    k = 3
    rng = np.random.default_rng(11)
    mask = Image.new("L", (w * k, h * k))
    corners = [(1., 1.), (w - 1., 1.), (w - 1., h - 1.), (1., h - 1.), (1., 1.)]
    pts = []
    for a, b in zip(corners, corners[1:]):
        n = math.ceil(math.dist(a, b) / 2.)
        for u in np.linspace(0, 1, n, endpoint=False):
            pts.append(tuple(k * ((1 - u) * i + u * j + rng.uniform(-.95, .95)) for i, j in zip(a, b)))
    ImageDraw.Draw(mask).polygon(pts, 255)
    return mask.resize((w, h), Image.Resampling.LANCZOS)


def stamp(im, x, y, s, size, *, alpha=1., face="Bold", pad=16, margin=12):
    label = letters(s, size, face, 0., 1.)
    w, h = label.width + 2 * pad, label.height + 2 * margin
    if alpha > .002:
        x, y = round(x), round(y)
        mask = chisel(w, h)
        if alpha < .999:
            mask = mask.point(lambda p: round(p * alpha))
        im.paste(BLUE, (x, y, x + w, y + h), mask)
        text(im, x + pad, y + margin, s, size, WHITE, face, alpha=alpha)
    return w


def wordmark(im, x, y, alpha):
    y += round(30 * (1 - alpha))
    w = text(im, x, y, "STONE", 216, WHITE, 900, alpha=alpha, spacing=-4., stretch=.91)
    stamp(im, x + w + 26, y + 91, "0.2.0", 45, alpha=alpha, pad=20, margin=17)


def identity(im, u):
    x = 112
    wordmark(im, x, 177, arrive(u, .69, 1.66))
    text(im, x, 390, "Welcome to the New Stone Age.", 57, WHITE, 600,
         alpha=arrive(u, .94, 1.89), lift=26)
    rect(im, x, 509, 825 * arrive(u, 1.57, 2.44), 2, RULE)
    rect(im, x, 508, 98 * arrive(u, 1.57, 2.1), 4, EDGE)
    k = arrive(u, 1.84, 2.67)
    text(im, x, 567, "100% self-hosted", 51, WHITE, 720, alpha=k, lift=16)
    text(im, x, 635, "Pure Stone compiler + 14-module freestanding runtime", 33,
         SILVER, 500, alpha=k, lift=19)
    text(im, x, 692, "0 .rs · 0 .c · 0 .h", 31, ACCENT, "Medium", alpha=k, lift=20)
    for i, (value, row, detail) in enumerate([
        ("0 B diff", "LLVM 23 · Double 3-way", "bit-for-bit fixed point"),
        ("5.7 MB", "Stripped compiler · 7.9× smaller", "than Blood 0.0.20"),
    ]):
        k = arrive(u, 2.44 + .25 * i, 3.26 + .25 * i)
        left = x + i * 411
        text(im, left, 795, value, 56, WHITE, 750, alpha=k, lift=21)
        text(im, left, 865, row, 29, SILVER, 520, alpha=k, lift=20)
        text(im, left, 904, detail, 29, SILVER, 520, alpha=k, lift=20)
    return im


def signature(im, u):
    x = 970
    wordmark(im, x, 286, arrive(u, .22, 1.04))
    text(im, x, 504, "Welcome to the New Stone Age.", 57, WHITE, 600,
         alpha=arrive(u, .41, 1.22), lift=20)
    k = arrive(u, .84, 1.64)
    rect(im, x, 640, 804 * k, 86, PANEL, k)
    rect(im, x, 640, 6, 86 * k, EDGE)
    text(im, x + 27, 666, "$", 34, ACCENT, "Medium", alpha=k)
    text(im, x + 78, 668, "sh bootstrap/build-standalone.sh", 34, WHITE, "Medium", alpha=k)
    text(im, x, 785, "github.com/ModularDevLabs/stone · MIT License", 30,
         SILVER, "Medium", alpha=arrive(u, 1.02, 1.85), lift=15)
    return im


def rgb(colour: str) -> tuple[int, int, int]:
    return tuple(bytes.fromhex(colour[1:]))


def grade(luma: Image.Image, curve: tuple[tuple[int, str], ...]) -> Image.Image:
    """Grade the captures and WASM plates without changing any source PNGs."""
    x, colours = zip(*curve)
    colours = np.array([rgb(colour) for colour in colours])
    lut = np.column_stack([np.interp(np.arange(256), x, channel) for channel in colours.T])
    out = luma.copy()
    out.putpalette(np.rint(lut).astype(np.uint8).tobytes())
    return out.convert("RGB")


@lru_cache(maxsize=6)
def capture(name: str) -> Image.Image:
    with Image.open(SHOWCASE / (name + ".png")) as image:
        expected = (1280, 720) if name.startswith("kicad") else (1600, 900)
        if image.size != expected:
            raise ValueError(f"Check framing for {name} at {image.size}")
        luma = image.convert("L")
    if name.startswith("kicad"):
        curve = ((0, OBSIDIAN), (17, PANEL), (45, BLUE), (87, EDGE),
                 (123, ACCENT), (173, SILVER), (220, WHITE), (255, WHITE))
        return grade(luma, curve)
    if name.endswith("night"):
        curve = ((0, OBSIDIAN), (20, RULE), (48, BLUE), (86, ACCENT),
                 (150, SILVER), (225, WHITE), (255, WHITE))
    else:
        curve = ((0, OBSIDIAN), (35, RULE), (87, BLUE), (148, ACCENT),
                 (219, SILVER), (255, WHITE))
    neutral = grade(luma, ((0, OBSIDIAN), (38, RULE), (144, MUTED), (216, SILVER), (255, WHITE)))
    strength = {"dusk": .57, "sanctuary": .66, "mammoth": .38, "night": .92}
    return Image.blend(neutral, grade(luma, curve), strength[name.split("_")[-1]])


def lens(image, size, factor, cx=.5, cy=.5):
    """Crop a floating point source window without stepping the camera by pixels."""
    w = min(image.width, image.height * size[0] / size[1]) / factor
    h = w * size[1] / size[0]
    x = min(image.width - w, max(0., image.width * cx - .5 * w))
    y = min(image.height - h, max(0., image.height * cy - .5 * h))
    return image.resize(size, Image.Resampling.LANCZOS, box=(x, y, x + w, y + h))


def ridge_lines(im, u, height=1.0):
    """Draw a moving relief of blue survey lines against the lower horizon."""
    scale = 2
    width, depth = WIDTH, 334
    canvas = Image.new("RGB", (width * scale, depth * scale), OBSIDIAN)
    draw = ImageDraw.Draw(canvas)
    x = np.arange(-8, width + 9, 8)
    for j in range(46):
        z = j / 45
        r = .09 * u + .6 * z
        y = (70 * np.cos(x / 246 - r * 3) + 42 * np.sin(x / 171 + r * 5)
             + 28 * np.sin(x / 89 + r * 3) + 6 * np.sin(x / 50 - r * 7))
        y = 153 + z * 218 + y * (.87 - .32 * z)
        y = depth + (y - depth) * height
        pts = list(zip((x * scale).tolist(), (y * scale).tolist()))
        draw.polygon(pts + [(width * scale, depth * scale), (0, depth * scale)], fill=OBSIDIAN)
        wave = .65 * (1 - z) + .31 * math.cos(7.2 * z - 1.3 * u)
        mix = np.array(rgb(ACCENT if j % 9 == 0 else EDGE)) * (.37 + .58 * wave)
        draw.line(pts, tuple(np.rint(mix).astype(int)), width=3 if j % 9 == 0 else 2)
    im.paste(canvas.resize((width, depth), Image.Resampling.LANCZOS), (0, HEIGHT - depth))


def benchmark(u):
    """Scene 2A. The four bar lengths use one linear scale, in seconds."""
    im = Image.new("RGB", SIZE, OBSIDIAN)
    ridge_lines(im, u, .6 + .4 * arrive(u, 0., 1.6))
    k = arrive(u, 0., .54)
    text(im, 108, 143, "One billion rows.", 95, WHITE, 780, alpha=k, lift=27)
    text(im, 108, 261, "1BRC  ·  16 THREADS  ·  5 RUNS", 25, SILVER, "Medium", spacing=1., alpha=k)
    k = arrive(u, .1, .86)
    text(im, 108, 373, "1.01 s", 235, WHITE, 820, alpha=k, spacing=-5., lift=33)
    stamp(im, 108, 608, "#1 OVERALL", 32, alpha=k, margin=14)
    text(im, 381, 625, "13.66 GB/s  ·  361 KiB binary", 27, SILVER, "Medium", alpha=k)
    text(im, 1018, 159, "Median time", 46, WHITE, 660)
    text(im, 1812, 175, "LOWER IS FASTER", 22, MUTED, "Medium", align="right", spacing=1.)
    for i, (name, seconds) in enumerate([
        ("Stone", 1.01), ("C++20 · AVX2", 1.17), ("Rust · AVX2", 1.53), ("DuckDB", 12.79),
    ]):
        y = 267 + i * 116
        col = ACCENT if i == 0 else SILVER
        k = arrive(u, .10 + .09 * i, .74 + .09 * i)
        text(im, 1018, y, name, 35, col, 680 if i == 0 else 510, alpha=k, lift=12)
        text(im, 1812, y, f"{seconds:.2f} s", 32, col, "Medium", align="right", alpha=k, lift=12)
        rect(im, 1018, y + 54, 794, 12, RULE, k)
        rect(im, 1018, y + 54, k * 794 * seconds / 12.79, 12, EDGE if i == 0 else MUTED)
    text(im, 1018, 755, "Strict parity for C++20 and Rust", 28, SILVER, 490, alpha=arrive(u, .52, 1.04))
    return im


def circuit(u):
    """Scene 2B. Separate the headless run from GUI cold open and first frame."""
    im = Image.new("RGB", SIZE, OBSIDIAN)
    k = arrive(u, 0., .54)
    stamp(im, 108, 121, "KiCad 10", 34, alpha=k)
    text(im, 108, 241, "100,000 tracks.", 81, WHITE, 780, alpha=k, lift=24)
    text(im, 108, 349, "T3 PCB  ·  ALL-RULES DRC", 26, SILVER, "Medium", spacing=1., alpha=k)
    k = arrive(u, .10, .78)
    text(im, 108, 441, "81.97 ms", 133, WHITE, 810, alpha=k, lift=27, spacing=-2.)
    text(im, 108, 580, "Stone · 46.7 MB RSS (default)", 30, ACCENT, "Medium", alpha=k)
    for i, (name, elapsed) in enumerate([("C++20", "160.6 ms"), ("Blood", "503.6 ms"), ("KiCad", "6,194 ms")]):
        y = 708 + i * 86
        k = arrive(u, .19 + i * .09, .88 + i * .09)
        rect(im, 108, y - 26, 589 * k, 2, RULE)
        text(im, 108, y, name, 34, SILVER, 600, alpha=k)
        text(im, 697, y, elapsed, 32, WHITE, "Medium", align="right", alpha=k)
    # Only the viewports are included. The captures' own live counters represent
    # other, warm redraws. The printed figures are separate benchmark medians.
    left = capture("kicad_gui_t3_2d").crop((560, 57, 908, 670))
    right = capture("kicad_gui_t2_3d").crop((194, 43, 1278, 684))
    push = clamp(u / 5.)
    for i, (source, x, width, label) in enumerate([
        (left, 800, 290, "T3  /  2D"), (right, 1110, 702, "T2  /  3D"),
    ]):
        k = arrive(u, .04 + .12 * i, .82 + .12 * i)
        frame = lens(source, (width, 518), 1. + push * (.03 if i == 0 else .092), .5 + (.04 * push if i else 0.))
        y = 121 + round(23 * (1 - k))
        im.paste(frame, (x, y), Image.new("L", frame.size, round(255 * k)))
        rect(im, x, y + 517, width * k, 3, EDGE)
        text(im, x, y + 540, label, 23, MUTED, "Medium", alpha=k)
    k = arrive(u, .48, 1.24)
    text(im, 800, 744, "Native OpenGL 3.3", 52, WHITE, 680, alpha=k, lift=18)
    text(im, 800, 824, "325.5 ms T3 cold open + 451 DRC checks", 39, SILVER, 590, alpha=k, lift=16)
    text(im, 800, 890, "973 KB stripped  ·  Zero C glue", 29, ACCENT, "Medium", alpha=k, lift=16)
    return im


TARGETS = (
    ("Linux x64", "1,598 B"),
    ("Linux ARM64", "2,920 B"),
    ("Windows 11 PE", "2,560 B"),
    ("macOS x64", "4,244 B"),
    ("Apple Silicon", "16,628 B"),
)


def branches(im, u):
    """Route one source to five destinations. The light follows each curve."""
    k = 2
    start = 516
    canvas = Image.new("RGB", (WIDTH * k, 316 * k), OBSIDIAN)
    d = ImageDraw.Draw(canvas)
    t = np.linspace(0, 1, 181)
    for j in range(len(TARGETS)):
        delta = (j - 2) * 342
        x = 960 + delta * t**2 * (3 - 2 * t)
        y = 94 + 183 * (t - .067 * np.sin(TAU * t))
        pts = list(zip(np.rint(x * k).astype(int).tolist(), np.rint(y * k).astype(int).tolist()))
        on = arrive(u, .28 + abs(j - 2) * .09, 1.78)
        d.line(pts[:round(181 * on)], fill=RULE, width=3 * k)
        if on < .95:
            continue
        # Five bright tracks build one at a time during the second sentence.
        phase = (u - 2.04 - .165 * j) / .93
        if phase > 0:
            d.line(pts[:round(181 * clamp(phase))], fill=EDGE, width=3 * k)
            f = (phase % 2.45)
            if f < 1.:
                head = round(180 * f)
                d.line(pts[max(0, head - 17):head + 1], fill=ACCENT, width=k * 3)
                a, b = pts[head]
                d.ellipse((a-5*k, b-5*k, a+5*k, b+5*k), fill=WHITE)
        pos = 960 + delta
        d.rectangle(((pos - 5)*k, 272*k, (pos + 5)*k, 282*k), fill=ACCENT if phase > 1 else RULE)
    # Launch emblem, in the 56:96 ratio of the masthead.
    d.polygon([(925*k, 10*k), (995*k, 10*k), (982*k, 130*k), (938*k, 130*k)], fill=WHITE)
    d.polygon([(960*k, 37*k), (975*k, 60*k), (960*k, 83*k), (945*k, 60*k)], fill=BLUE)
    d.rectangle((955*k, 93*k, 965*k, 115*k), fill=OBSIDIAN)
    im.paste(canvas.resize((WIDTH, 316), Image.Resampling.LANCZOS), (0, start))


def safety(u):
    im = Image.new("RGB", SIZE, OBSIDIAN)
    branches(im, u)
    k = arrive(u, 0., .56)
    text(im, 108, 135, "Memory-safe.", 108, WHITE, 790, alpha=k, lift=30)
    text(im, 108, 282, "CFG views + deterministic RC-1", 41, SILVER, 570, alpha=k, lift=19)
    text(im, 108, 362, "No <'a> lifetimes", 32, ACCENT, "Medium", alpha=k, lift=14)
    text(im, 108, 424, "0 GC sweeps in the 200k churn test", 30, SILVER, 500, alpha=k, lift=14)
    k = arrive(u, .09, .74)
    stamp(im, 916, 123, "Demonstratio", 28, alpha=k, pad=14)
    text(im, 1812, 136, "−34 B  ·  0 guards", 30, ACCENT, "Medium", align="right", alpha=k)
    text(im, 916, 202, "Static proofs erase hardware traps for division and bounds.", 34, WHITE, 610, alpha=k)
    for j, (name, detail) in enumerate([
        ("Resumable algebraic effects", "0 / 1 / multi-shot"),
        ("Built-in BFS model checking", "stone verify"),
    ]):
        y = 308 + j * 104
        k = arrive(u, .23 + .17 * j, .91 + .17 * j)
        rect(im, 916, y - 32, k * 896, 2, RULE)
        text(im, 916, y, name, 36, WHITE, 600, alpha=k, lift=14)
        text(im, 1812, y + 3, detail, 29, ACCENT, "Medium", align="right", alpha=k, lift=14)
    k = arrive(u, 1.72, 2.59)
    text(im, 108, 550, "Five native targets", 60, WHITE, 680, alpha=k, lift=28)
    text(im, 1812, 559, "env -i  ·  Zero LLVM", 36, ACCENT, "Medium", align="right", alpha=k, lift=19)
    for i, (target, count) in enumerate(TARGETS):
        x = 960 + (i - 2) * 342
        k = arrive(u, 2.22 + .165 * i, 3.04 + .165 * i)
        text(im, x, 849, target, 36, WHITE, 610, align="centre", alpha=k, lift=14)
        text(im, x, 914, count, 32, ACCENT, "Medium", align="centre", alpha=k, lift=17)
    return im


@lru_cache(maxsize=1)
def footer_mask():
    # Leave the sky, silhouettes and native composition unobstructed.
    y = np.linspace(0, 1, 386)
    values = (251 * np.clip(y * 1.4, 0, 1) ** 2 * (3 - 2 * np.clip(y * 1.4, 0, 1))).astype(np.uint8)
    return Image.fromarray(values[:, None]).resize((WIDTH, len(y)))


def solstice(u):
    views = [
        ("dusk", 0., 2., .485, .49, .012, .070),
        ("sanctuary", 2., 4., .499, .49, .112, .030),
        ("mammoth", 4., 5.7, .53, .49, .014, .111),
        ("night", 5.7, 8., .465, .473, .126, .015),
    ]
    i = sum(u >= view[1] for view in views) - 1
    name, start, end, cx, cy, a, b = views[i]
    p = (u - start) / (end - start)
    im = lens(capture("solstice3d_" + name), SIZE, 1. + a + (b - a) * p, cx, cy)
    mask = footer_mask()
    im.paste(OBSIDIAN, (0, HEIGHT - mask.height, WIDTH, HEIGHT), mask)
    k = arrive(u, .06, .71)
    text(im, 108, 843, "SOLSTICE 3D", 85, WHITE, 820, alpha=k, lift=25)
    text(im, 108, 948, "PURE STONE  ·  glTF 2.0  ·  PBR", 24, SILVER, "Medium", alpha=k, lift=22)
    rect(im, 706, 841, 5, 127 * k, EDGE)
    if i < 2:
        title = "8 Blender 5.2.0 LTS assets (.glb)"
        line = "72,606 triangles  ·  24 PBR maps"
    else:
        title = "HDR, SSAO, reflected water and aurora"
        line = "0 .c   /   0 .h   /   0 .rs"
    k = arrive(u % 4, 0., .48)
    text(im, 758, 846, title, 42, WHITE, 660, alpha=k, lift=14)
    text(im, 758, 906, line, 31, SILVER, "Medium", alpha=k, lift=12)
    text(im, 758, 957, "gltf.stone  ·  png.stone  ·  jpeg.stone", 26, ACCENT,
         "Medium", alpha=arrive(u, .17, .82))
    return im


def render_wasm(work, start, end, workers):
    """The temporary files contain one luma plane per demo per frame."""
    # The pixel kernels have no mutable cross-frame dependencies.
    jobs = []
    for chunk in np.array_split(np.arange(start, end), min(end - start, workers, 6)):
        jobs.append(sp.Popen(["node", str(SOURCE / "wasm.cjs"), str(work),
                              str(chunk[0]), str(chunk[-1])]))
    results = [job.wait() for job in jobs]
    if any(results):
        raise RuntimeError(f"WebAssembly frame generation failed: {results}")


def ecosystem(u, work):
    im = Image.new("RGB", SIZE, OBSIDIAN)
    k = arrive(u, 0., .55)
    text(im, 108, 102, "Live WebAssembly", 76, WHITE, 765, alpha=k, lift=20)
    stamp(im, 830, 114, "0 imports", 32, alpha=k)
    text(im, 1205, 125, "65/65", 47, ACCENT, "Bold", alpha=k)
    text(im, 1812, 136, "canon/ + pkg/ modules passing", 31, SILVER, 570, align="right", alpha=k)
    source = (work / f"wasm-{round(u * FPS)}.raw").read_bytes()
    strip = Image.frombytes("L", (552, 226 * 3), source)
    for i, (name, size) in enumerate([
        ("first_light.wasm", "28.7 KB"),
        ("lithophone_kernel.wasm", "26.0 KB"),
        ("solstice_sim.wasm", "16.7 KB"),
    ]):
        plate = strip.crop((0, i * 226, 552, (i + 1) * 226))
        curve = ((0, OBSIDIAN), (24, RULE), (64, BLUE), (141, ACCENT), (210, SILVER), (255, WHITE))
        preview = grade(plate, curve)
        k = arrive(u, .06 + .11 * i, .79 + .11 * i)
        x = 108 + 576 * i
        y = 226 + round((1 - k) * 16)
        im.paste(preview, (x, y), Image.new("L", preview.size, round(255 * k)))
        rect(im, x, y + 226, 552 * k, 3, EDGE)
        text(im, x, 488, name, 27, WHITE, "Medium", alpha=k, lift=16)
        text(im, x + 552, 488, size, 27, ACCENT, "Medium", align="right", alpha=k, lift=16)
    rect(im, 108, 572, 1704 * arrive(u, .42, 1.19), 2, RULE)
    for i, (topic, line1, line2) in enumerate([
        ("Inline AES-NI", "3,246 MiB/s decrypt", "2,695 MiB/s encrypt"),
        ("Hybrid TLS 1.3", "X25519MLKEM768", "0 OpenSSL"),
        ("Pure-Stone Zstandard", "55/55 interop tests", "0 libzstd"),
    ]):
        x = 108 + i * 576
        k = arrive(u, .65 + .12 * i, 1.33 + .12 * i)
        text(im, x, 623, topic, 41, WHITE, 700, alpha=k, lift=18)
        text(im, x, 707, line1, 30, SILVER, "Medium", alpha=k, lift=15)
        text(im, x, 763, line2, 30, SILVER, "Medium", alpha=k, lift=15)
    k = arrive(u, 1.73, 2.35)
    rect(im, 108, 870, 1704 * k, 112, PANEL, k)
    rect(im, 108, 870, 7, 112 * k, EDGE)
    text(im, 152, 907, DISCLOSURE, 39, WHITE, 540, alpha=k)
    return im


# Timed voice takes and English captions.
def _fmt_vtt_time(sec: float) -> str:
    sec = max(0.0, sec)
    hh = int(sec // 3600)
    mm = int((sec % 3600) // 60)
    ss = sec % 60.0
    return f"{hh:02d}:{mm:02d}:{ss:06.3f}"


async def _tts_synth_line(text: str, rate: str, mp3_path: Path) -> None:
    import edge_tts

    last_err: Exception | None = None
    for attempt in range(1, 9):
        try:
            comm = edge_tts.Communicate(
                text,
                TTS_VOICE,
                rate=rate, boundary="WordBoundary",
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


def _trim_silence(samples: np.ndarray, thresh: float = 0.002, pad_s: float = 0.040) -> np.ndarray:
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


def flac(data: np.ndarray, path: Path):
    channels = 1 if data.ndim == 1 else data.shape[1]
    if not np.isfinite(data).all() or len(data) != AUDIO_SAMPLES or np.max(np.abs(data)) >= 1.:
        raise ValueError(f"{path.name} should be exactly {SECONDS} seconds and unclipped")
    sp.run([*FF, "-f", "f32le", "-ar", str(SR), "-ac", str(channels), "-i", "-",
            "-c:a", "flac", "-compression_level", "8", str(path)],
           input=data.astype("<f4").tobytes(), check=True)


def assemble_voice(work: Path):
    """Each cue follows its trimmed take, without estimating times by text length."""
    track = np.zeros(AUDIO_SAMPLES)
    captions = ["WEBVTT", ""]
    for i, (start, end, _, _, caption) in enumerate(LINES):
        take = _trim_silence(_decode_mono_f32(work / f"cue{i:02}.mp3"))
        if not take.any():
            raise ValueError(f"Missing audio for line {i}")
        if len(take) / SR > 1.12 * (end - start):
            raise ValueError(f"Re-time narration line {i} before rendering")
        take = _time_fit_audio(take, end - start, work, f"cue{i:02}")
        if len(take) > round((end - start) * SR) or len(take) < SR:
            raise ValueError(f"Bad duration for line {i}")
        # Match the sentences before applying the shared dialogue compressor.
        gain = min(.87 / np.abs(take).max(), .095 / np.sqrt(np.mean(take ** 2)))
        offset = round((start + min(.24, (end - start - len(take) / SR) * .40)) * SR)
        finish = offset + len(take)
        track[offset:finish] = gain * take
        times = f"{_fmt_vtt_time(offset / SR)} --> {_fmt_vtt_time(finish / SR)} line:1%"
        captions.extend([times, caption, ""])
        print(f"{times}  {caption}", flush=True)
    flac(track, work / NARRATION_FLAC.name)
    (work / NARRATION_VTT.name).write_text("\n".join(captions), encoding="utf-8")
    publish(work / NARRATION_FLAC.name, NARRATION_FLAC)
    publish(work / NARRATION_VTT.name, NARRATION_VTT)


async def generate_narration(work: Path):
    for i, (_, _, rate, spoken, _) in enumerate(LINES):
        await _tts_synth_line(spoken, rate, work / f"cue{i:02}.mp3")
    assemble_voice(work)


def verify_stem(path: Path, channels: int):
    streams = json.loads(sp.check_output([
        "ffprobe", "-v", "error", "-of", "json", "-show_entries",
        "stream=codec_name,channels,sample_rate,time_base,duration_ts", str(path),
    ]))["streams"]
    expected = dict(codec_name="flac", channels=channels, sample_rate=str(SR),
                    time_base=f"1/{SR}", duration_ts=AUDIO_SAMPLES)
    if streams != [expected]:
        raise ValueError(f"Unexpected lossless stem format or duration for {path}: {streams}")


def verify_voice():
    verify_stem(NARRATION_FLAC, 1)
    cues = NARRATION_VTT.read_text(encoding="utf-8").strip().split("\n\n")
    if cues[0] != "WEBVTT" or len(cues) != len(LINES) + 1:
        raise ValueError("Invalid or incomplete caption file")
    voice = _decode_mono_f32(NARRATION_FLAC)
    if len(voice) != AUDIO_SAMPLES or not np.isfinite(voice).all():
        raise ValueError("The voice stem must fill the exact film timeline")
    cursor = 0
    for cue, (start, end, _, _, words) in zip(cues[1:], LINES):
        timing, caption = cue.split("\n", 1)
        a, b = [float(t) for t in re.findall(r"00:00:(\d{2}\.\d{3})", timing)]
        left, right = round(a * SR), round(b * SR)
        if not (start <= a < b <= end and caption == words and cursor <= left):
            raise ValueError(f"Caption out of sync with the script: {words}")
        if np.max(np.abs(voice[cursor:left]), initial=0.) > .001 or np.max(np.abs(voice[left:right])) < .05:
            raise ValueError(f"Voice and caption disagree: {words}")
        cursor = right
    if np.max(np.abs(voice[cursor:])) > .001:
        raise ValueError("Unexpected voice after last cue")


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

    f_bass = np.full_like(t, 73.416)  # D2
    f_fifth = np.full_like(t, 110.00)  # A2
    f_upper = np.full_like(t, 146.832)  # D3

    # Smooth musical root transitions between scenes
    def smooth_seg(arr: np.ndarray, t0: float, t1: float, val: float) -> None:
        mask = (t >= t0) & (t < t1)
        arr[mask] = val

    smooth_seg(f_bass, CUTS[2], CUTS[3], 58.270)   # Bb1
    smooth_seg(f_fifth, CUTS[2], CUTS[3], 116.541) # Bb2
    smooth_seg(f_upper, CUTS[2], CUTS[3], 174.614) # F3

    smooth_seg(f_bass, CUTS[3], CUTS[4], 65.406)   # C2
    smooth_seg(f_fifth, CUTS[3], CUTS[4], 130.813) # C3
    smooth_seg(f_upper, CUTS[3], CUTS[4], 195.998) # G3

    smooth_seg(f_bass, CUTS[4], CUTS[5], 58.270)   # Bb1
    smooth_seg(f_fifth, CUTS[4], CUTS[5], 146.832) # D3
    smooth_seg(f_upper, CUTS[4], CUTS[5], 220.000) # A3

    # Smooth portamento glides at transitions (60 ms)
    glide = int(0.06 * SR)
    f_bass = uniform_filter1d(f_bass, glide)
    f_fifth = uniform_filter1d(f_fifth, glide)
    f_upper = uniform_filter1d(f_upper, glide)

    bed += _synth_cello_voice(t, f_bass, detune=0.0018) * 0.92
    bed += _synth_cello_voice(t, f_fifth, detune=0.0026) * 0.68
    upper_env = np.interp(t, [0.0, 6.7, 8.2, 31.5, 39.4, 40.8, 44.8], [0.18, 0.25, 0.45, 0.62, 0.72, 0.30, 0.0])
    bed += _synth_cello_voice(t, f_upper, detune=0.0032) * upper_env[:, None]

    # Subtle sub-octave anchor (D1/Bb0/C1 warmth)
    sub_phase = TAU * np.cumsum(f_bass) / SR
    sub = np.sin(sub_phase) * 0.14
    bed += sub[:, None]

    # Gentle architectural rhythmic pulse (0.5s eighth-note damped felt pulse, active S1-S5)
    pulse_env_global = np.interp(t, [0.0, 1.2, 15.8, CUTS[3], CUTS[4], 39.2, 39.8], [0.0, 0.35, 0.48, 0.72, 0.56, 0.40, 0.0])
    beat_phase = (t % 0.50)
    beat_shape = np.exp(-beat_phase * 14.0) * (1.0 - np.exp(-beat_phase * 280.0))
    accent = np.where((np.floor(t / 0.50).astype(int) % 4) == 0, 1.0, 0.52)
    pulse_tone = np.sin(TAU * np.cumsum(f_bass * 2.0) / SR) * beat_shape * accent * pulse_env_global * 0.16
    bed[:, 0] += pulse_tone * 0.92
    bed[:, 1] += pulse_tone * 1.08

    # Master musical envelope (smooth entrance, full body, clean decay to 44.8s)
    bed_env = np.interp(t, [0.0, 0.45, 39.5, 42.2, 44.75, 45.0], [0.0, 1.0, 1.0, 0.42, 0.0, 0.0])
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
        """Crisp damped basalt chisel impact + subtle low thud + room reflection."""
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

    # Recut the original score's foley to the new picture.
    for cut_t, weight in zip(CUTS[1:-1], (.92, 1., .88, .96, .78)):
        air_sweep(cut_t - .33, .51, gain=.07, direction=-1.)
        chisel_hit(cut_t, gain=.29, weight=weight)
    tick_note(7.64, 587.33, gain=.11, pan=-.29)
    air_sweep(10.78, .48, gain=.079)
    chisel_hit(11., gain=.25, pan=.17)
    for i, freq in enumerate((293.66, 329.63, 349.23, 440., 587.33)):
        tick_note(CUTS[2] + 2.97 + i * .165, freq, gain=.095, pan=-.58 + i * .29)
    for i, at in enumerate((25.5, 27.5, 29.2)):
        air_sweep(at - .38, .81, gain=.062, direction=(-1.) ** i)
    for i, freq in enumerate((349.23, 440., 587.33)):
        tick_note(CUTS[4] + .39 + .11 * i, freq, gain=.078, pan=-.44 + i * .44)

    # Let the closing chime and its reflections decay under the signature.
    chime_t = np.arange(int((SECONDS - CUTS[5]) * SR)) / SR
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
    chime_tail = np.clip((5.3 - chime_t) / 0.60, 0.0, 1.0)
    chime_stereo = np.column_stack([chime_l * chime_tail, chime_r * chime_tail]) * 0.28
    i_chime = int(round(CUTS[5] * SR))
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
    return music * min(1., .88 / np.abs(music).max())


def mix_audio(work: Path) -> np.ndarray:
    """Print a clean stereo stem. Duck the score by 5 dB under speech."""
    music = synthesize_score_and_foley()
    flac(music, work / "section.flac")
    t = np.arange(AUDIO_SAMPLES, dtype=np.float64) / SR
    vo = _decode_mono_f32(NARRATION_FLAC)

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
    music_ducked *= 10.0 ** ((-7.0 - 5.0 * duck[:, None]) / 20.0)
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


def encode_audio(work: Path) -> Path:
    """Master stereo mix via EBU R128 loudnorm + iterative decoded AAC verification."""
    start = time.monotonic()
    raw = work / "mix_raw.f32"
    mix_audio(work).tofile(raw)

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
    tmp = HERE / f".{dst.name}.{os.getpid()}.tmp"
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
                field_order="progressive",
                sample_aspect_ratio="1:1",
                color_range="tv",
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
                profile="LC",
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
        if abs(float(part["duration"]) - SECONDS) > 0.000001:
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
        ["ffmpeg", "-v", "error", "-xerror", "-i", str(path), "-map", "0", "-f", "null", "-"],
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


def review_frame_args(master_path: Path) -> list[str]:
    select = "+".join(f"eq(n,{round(t * FPS)})" for t in KEY_TIMES)
    return [
        *FF, "-xerror", "-i", str(master_path), "-an",
        "-vf", f"select='{select}',scale={WIDTH}:{HEIGHT}:in_color_matrix=bt709:flags=lanczos",
        "-fps_mode", "vfr",
    ]


def extract_keyframes(master_path: Path, work: Path) -> None:
    """Decode exact mid-scene frames from the final MP4 into keyframes/s1.png..s6.png."""
    KEYFRAMES_DIR.mkdir(parents=True, exist_ok=True)
    sp.run(
        [
            *review_frame_args(master_path),
            "-compression_level", "6",
            str(work / "s%d.png"),
        ],
        check=True,
    )
    for i in range(1, len(KEY_TIMES) + 1):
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
            "-metadata", "title=Carved in Stone — Stone 0.2.0",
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
    publish(work / "section.flac", SOURCE / "section.flac")
    print(f"Published {MASTER_PROMO}, {MASTER_ASTRA}, {POSTER_PROMO}, {POSTER_ASTRA}", flush=True)
    return metrics


def render_frame(idx: int, work: Path) -> Image.Image:
    """Build one HD picture, without carrying any animation state across frames."""
    t = idx / FPS
    if t < CUTS[1]:
        im = identity(monolith(t), t)
        if t < .28:
            return Image.blend(Image.new("RGB", SIZE, OBSIDIAN), im, smooth(t, 0., .28))
        return im
    if t < 11.:
        return benchmark(t - CUTS[1])
    if t < CUTS[2]:
        return circuit(t - 11.)
    if t < CUTS[3]:
        return safety(t - CUTS[2])
    if t < CUTS[4]:
        return solstice(t - CUTS[3])
    if t < CUTS[5]:
        return ecosystem(t - CUTS[4], work)
    u = t - CUTS[5]
    im = signature(monolith(u, ending=True), u)
    if t > 44.58:
        return Image.blend(im, Image.new("RGB", SIZE, OBSIDIAN), smooth(t, 44.58, SECONDS - 1 / FPS))
    return im


def cut_on_bevel(outgoing, incoming, n):
    """An eight-frame travelling edge, sloped like the monolith's sides."""
    x = round(-210 + (WIDTH + 498) * smooth(n + 1, 0., 9.))
    mask = Image.new("L", SIZE)
    ImageDraw.Draw(mask).polygon([(0, 0), (x, 0), (x - 112, HEIGHT), (0, HEIGHT)], 255)
    frame = Image.composite(incoming, outgoing, mask)
    d = ImageDraw.Draw(frame)
    d.polygon([(x, 0), (x+96, 0), (x-16, HEIGHT), (x-112, HEIGHT)], BLUE)
    d.line([(x+96, 0), (x-16, HEIGHT)], EDGE, 8)
    return frame


def render_video(work: Path):
    start = time.monotonic()
    cuts = sorted((*CUTS[:-1], 11., 25.5, 27.5, 29.2))
    cmd = [
        *FF, "-f", "rawvideo", "-pixel_format", "rgb24", "-video_size", "1920x1080",
        "-framerate", str(FPS), "-i", "-", "-an", "-vf",
        "scale=in_range=full:out_range=tv:out_color_matrix=bt709:"
        "flags=lanczos+accurate_rnd,format=yuv420p",
        "-c:v", "libx264", "-preset", "slow", "-crf", "17",
        "-profile:v", "high", "-level:v", "4.1", "-pix_fmt", "yuv420p",
        "-color_range", "tv", "-colorspace", "bt709", "-color_primaries", "bt709",
        "-color_trc", "bt709", "-maxrate", "35M", "-bufsize", "45M",
        "-x264-params", "aq-mode=3:aq-strength=0.84", "-g", "60",
        "-force_key_frames", ",".join(f"{c:.3f}" for c in cuts),
        "-movflags", "+faststart", str(work / "picture.mp4"),
    ]
    wipes = {round(t * FPS) for t in (CUTS[1], 11., CUTS[2], CUTS[4])}
    previous, outgoing = None, None
    with sp.Popen(cmd, stdin=sp.PIPE) as enc:
        try:
            for i in range(FRAME_COUNT):
                if i in wipes:
                    outgoing, first = previous, i
                picture = render_frame(i, work)
                if outgoing is not None:
                    picture = cut_on_bevel(outgoing, picture, i - first)
                    if i == first + 7:
                        outgoing = None
                if i == POSTER_FRAME:
                    picture.save(work / POSTER_PROMO.name, compress_level=9)
                enc.stdin.write(picture.tobytes())
                previous = picture
                if (i + 1) % 90 == 0:
                    print(f"Frame {i+1}/{FRAME_COUNT} in {time.monotonic()-start:.1f}s", flush=True)
        except BaseException:
            enc.kill()
            raise
        finally:
            enc.stdin.close()
        if enc.wait() != 0:
            raise RuntimeError("libx264 video encode failed")


def verify_images(master: Path | None = None):
    stills = [KEYFRAMES_DIR / f"s{i}.png" for i in range(1, len(KEY_TIMES) + 1)]
    for path in (POSTER_ASTRA, POSTER_PROMO, *stills):
        with Image.open(path) as im:
            if im.format != "PNG" or im.mode != "RGB" or im.size != SIZE:
                raise ValueError(f"Expected a lossless full HD RGB poster or still at {path}")
            im.verify()
    if sha256_file(POSTER_ASTRA) != sha256_file(POSTER_PROMO):
        raise ValueError("Poster copies differ")
    print(f"Poster: {POSTER_ASTRA.stat().st_size:,} bytes | SHA256: {sha256_file(POSTER_ASTRA)}")
    if master is not None:
        # Compare RGB data so that ancillary PNG metadata and compression have no effect.
        decoded = memoryview(sp.check_output([
            *review_frame_args(master), "-pix_fmt", "rgb24", "-f", "rawvideo", "-",
        ]))
        length = WIDTH * HEIGHT * 3
        if len(decoded) != len(stills) * length:
            raise ValueError(f"Missing review frames in {master}")
        for i, path in enumerate(stills):
            with Image.open(path) as im:
                if im.tobytes() != decoded[i * length:(i + 1) * length]:
                    raise ValueError(f"{path} differs from {master} at {KEY_TIMES[i]} s")
        print(f"All {len(stills)} review frames match the decoded master.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--workers", type=int, default=4, help="Parallel Node processes for the Wasm captures (capped at 6)")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--regen-voice", action="store_true", help="Record new takes using edge-tts, then rebuild")
    group.add_argument("--keyframes-only", action="store_true", help="Draw poster and six uncompressed preview frames")
    group.add_argument("--verify", action="store_true", help="Verify the existing publication and voice cues")
    args = parser.parse_args()
    if args.workers < 1:
        parser.error("--workers must be positive")
    if args.verify:
        verify_voice()
        verify_stem(SOURCE / "section.flac", 2)
        verify_images(MASTER_PROMO)
        if verify_master(MASTER_PROMO)["sha256"] != verify_master(MASTER_ASTRA)["sha256"]:
            raise ValueError("Master copies differ")
        return
    t0 = time.monotonic()
    with tempfile.TemporaryDirectory(dir=HERE, prefix=".render-") as tmp:
        work = Path(tmp)
        if args.keyframes_only:
            k = round((KEY_TIMES[4] - CUTS[4]) * FPS)
            render_wasm(work, k, k + 1, 1)
            KEYFRAMES_DIR.mkdir(exist_ok=True)
            for i, t in enumerate(KEY_TIMES, 1):
                frame = render_frame(round(t * FPS), work)
                frame.save(KEYFRAMES_DIR / f"s{i}.png")
                if round(t * FPS) == POSTER_FRAME:
                    frame.save(POSTER_ASTRA, compress_level=9)
                    publish(POSTER_ASTRA, POSTER_PROMO)
            verify_images()
            return
        if args.regen_voice or not NARRATION_FLAC.exists() or not NARRATION_VTT.exists():
            asyncio.run(generate_narration(work))
        verify_voice()
        encode_audio(work)
        verify_stem(work / "section.flac", 2)
        render_wasm(work, 0, round((CUTS[5] - CUTS[4]) * FPS), args.workers)
        render_video(work)
        mux_and_publish(work)
        verify_images(MASTER_PROMO)
    print(f"All deliverables built in {time.monotonic() - t0:.2f}s", flush=True)


if __name__ == "__main__":
    main()
