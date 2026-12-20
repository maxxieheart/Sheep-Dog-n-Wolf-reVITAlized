"""The PS Vita LiveArea of the public build: vita/sce_sys/livearea/contents/bg.png (840 x 500) and startup.png
(280 x 158), both 8-bit indexed (256 colours) as the Vita needs. No game art: a field with sheep, a fence and the
title drawn from shapes and text, and the project's knife-and-fork icon (res/icon.png, by lu9) on the start button.
vita/vita.cmake uses them when vita/local/livearea/ (pictures made from your own copy of the game) is not there.

    python tools/vita_livearea.py                     -> writes both pictures (then rebuild the .vpk)
    python tools/vita_livearea.py <out folder> [icon]  -> elsewhere, or with another icon

The system's start gate sits over the top middle of bg.png, so that part is plain sky."""
import math
import os
import random
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

S = 3  # drawn at 3x, then shrunk: smooth edges
# the project's icon (by lu9), from the repository; pass another path as the 2nd argument
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ICON = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "res", "icon.png")


def font(size, bold=True):
    names = ["seguibl.ttf", "segoeuib.ttf", "arialbd.ttf", "DejaVuSans-Bold.ttf"] if bold else ["segoeui.ttf", "arial.ttf", "DejaVuSans.ttf"]
    for n in names:
        for p in (n, os.path.join("C:/Windows/Fonts", n)):
            try:
                return ImageFont.truetype(p, size)
            except OSError:
                pass
    return ImageFont.load_default()


def sky(d, w, h, top, bottom):
    for y in range(h):
        t = y / max(1, h - 1)
        d.line((0, y, w, y), fill=tuple(int(a + (b - a) * t) for a, b in zip(top, bottom)))


def cloud(d, x, y, r):
    for dx, dy, k in ((0, 0, 1.0), (-0.9, 0.25, 0.7), (0.9, 0.25, 0.75), (-0.4, -0.35, 0.75), (0.45, -0.3, 0.7)):
        rr = r * k
        d.ellipse((x + dx * r - rr, y + dy * r - rr, x + dx * r + rr, y + dy * r + rr), fill=(255, 255, 255))


def hill(d, w, h, base, amp, phase, colour, period):
    pts = [(0, h)]
    for x in range(0, w + 1, 4):
        pts.append((x, base + amp * math.sin(x / period + phase)))
    pts.append((w, h))
    d.polygon(pts, fill=colour)


def sheep(d, x, y, r, facing=1):
    """A round woolly sheep: a fluffy body, a dark head, four legs (simple shapes)."""
    dark = (45, 40, 50)
    for lx in (-0.55, -0.2, 0.25, 0.6):
        d.rounded_rectangle((x + lx * r - r * 0.09, y + r * 0.35, x + lx * r + r * 0.09, y + r * 1.05), r * 0.06, fill=dark)
    puffs = [(0, 0, 0.62), (-0.5, 0.05, 0.45), (0.5, 0.05, 0.45), (-0.25, -0.32, 0.42), (0.25, -0.32, 0.42),
             (-0.3, 0.3, 0.42), (0.3, 0.3, 0.42)]
    for px, py, k in puffs:
        rr = r * k
        d.ellipse((x + px * r - rr - 2, y + py * r - rr - 2, x + px * r + rr + 2, y + py * r + rr + 2), fill=(200, 200, 205))
    for px, py, k in puffs:
        rr = r * k
        d.ellipse((x + px * r - rr, y + py * r - rr, x + px * r + rr, y + py * r + rr), fill=(250, 250, 248))
    hx = x + facing * r * 0.95
    hy = y - r * 0.05
    d.ellipse((hx - r * 0.32, hy - r * 0.26, hx + r * 0.32, hy + r * 0.3), fill=dark)
    d.ellipse((hx - r * 0.5 * facing - r * 0.12, hy - r * 0.22, hx - r * 0.5 * facing + r * 0.12, hy - r * 0.08), fill=dark)
    ex = hx + facing * r * 0.1
    d.ellipse((ex - r * 0.07, hy - r * 0.09, ex + r * 0.07, hy + r * 0.05), fill=(255, 255, 255))
    d.ellipse((ex - r * 0.03 + facing * r * 0.02, hy - r * 0.05, ex + r * 0.03 + facing * r * 0.02, hy + r * 0.01), fill=dark)


def fence(d, w, y, post_gap, height, colour, shade):
    for x in range(-10, w + post_gap, post_gap):
        d.rounded_rectangle((x - 7 * S, y - height, x + 7 * S, y + 12 * S), 3 * S, fill=colour, outline=shade, width=S)
    for ry in (y - height * 0.75, y - height * 0.35):
        d.rounded_rectangle((0, ry - 5 * S, w, ry + 5 * S), 3 * S, fill=colour, outline=shade, width=S)


def flowers(d, w, y0, y1, n, seed):
    rnd = random.Random(seed)
    for _ in range(n):
        x, y = rnd.uniform(0, w), rnd.uniform(y0, y1)
        c = rnd.choice([(255, 255, 255), (255, 230, 90), (255, 170, 200)])
        r = rnd.uniform(2.5, 4.5) * S
        d.ellipse((x - r, y - r, x + r, y + r), fill=c)


def text_shadowed(d, xy, text, f, fill, anchor):
    x, y = xy
    for ox, oy in ((0, 4 * S), (3 * S, 4 * S), (-3 * S, 4 * S)):
        d.text((x + ox, y + oy), text, font=f, fill=(25, 60, 25), anchor=anchor)
    d.text((x, y), text, font=f, fill=fill, anchor=anchor, stroke_width=3 * S, stroke_fill=(35, 80, 30))


def rev(d, cx, cy, size):
    """'reVITAlized': 're' and 'lized' in cream, 'VITA' in bold blue, centred on (cx, cy)."""
    parts = [("re", font(size), (255, 250, 220)), ("VITA", font(int(size * 1.1)), (60, 140, 230)),
             ("lized", font(size), (255, 250, 220))]
    widths = [d.textlength(t, font=f) for t, f, _ in parts]
    x = cx - sum(widths) / 2
    for (t, f, c), w in zip(parts, widths):
        d.text((x, cy), t, font=f, fill=c, anchor="lm", stroke_width=max(2, size // 9), stroke_fill=(35, 80, 30) if c[2] < 200 or c == (255, 250, 220) else (20, 40, 90))
        x += w


def background():
    w, h = 840 * S, 500 * S
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    sky(d, w, h, (92, 170, 235), (196, 232, 252))
    # sun (left), clouds (away from the gate in the top middle)
    sx, sy = 95 * S, 85 * S
    for k, c in ((70, (255, 244, 190)), (52, (255, 228, 120)), (42, (255, 213, 70))):
        d.ellipse((sx - k * S, sy - k * S, sx + k * S, sy + k * S), fill=c)
    cloud(d, 720 * S, 70 * S, 34 * S)
    cloud(d, 610 * S, 140 * S, 22 * S)
    cloud(d, 210 * S, 170 * S, 20 * S)
    # hills, back to front
    hill(d, w, h, 270 * S, 18 * S, 0.5, (122, 190, 92), 120 * S)
    hill(d, w, h, 300 * S, 22 * S, 2.1, (98, 172, 72), 95 * S)
    sheep(d, 300 * S, 252 * S, 16 * S, 1)  # two small ones on the hill behind the fence
    sheep(d, 575 * S, 256 * S, 14 * S, -1)
    fence(d, w, 318 * S, 64 * S, 46 * S, (196, 150, 98), (140, 100, 60))
    hill(d, w, h, 345 * S, 12 * S, 4.0, (78, 156, 58), 150 * S)
    flowers(d, w, 360 * S, 495 * S, 90, 7)
    # sheep in the field
    sheep(d, 85 * S, 420 * S, 44 * S, 1)
    sheep(d, 765 * S, 430 * S, 38 * S, -1)
    # the title, on the field between the sheep
    text_shadowed(d, (440 * S, 400 * S), "Sheep, Dog 'n' Wolf", font(46 * S), (255, 255, 255), "mm")
    rev(d, 440 * S, 448 * S, 30 * S)
    return im.resize((840, 500), Image.LANCZOS)


def startup():
    w, h = 280 * S, 158 * S
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    sky(d, w, h, (92, 170, 235), (196, 232, 252))
    cloud(d, 225 * S, 32 * S, 14 * S)
    hill(d, w, h, 100 * S, 7 * S, 1.0, (98, 172, 72), 40 * S)
    hill(d, w, h, 118 * S, 5 * S, 3.0, (78, 156, 58), 55 * S)
    flowers(d, w, 122 * S, 156 * S, 18, 3)
    # the project's knife-and-fork icon (lu9, res/icon.png) on a dark round badge, as on the bubble
    cx, cy, r = 140 * S, 79 * S, 60 * S  # in the middle: the start button has no title (the background has it)
    d.ellipse((cx - r - 3 * S, cy - r - 3 * S, cx + r + 3 * S, cy + r + 3 * S), fill=(255, 255, 255))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(24, 28, 40))
    icon = Image.open(ICON).convert("RGBA").resize((int(r * 1.5), int(r * 1.5)), Image.LANCZOS)
    im.paste(icon, (int(cx - icon.width / 2), int(cy - icon.height / 2)), icon)
    return im.resize((280, 158), Image.LANCZOS)


def indexed(im):
    return im.quantize(colors=256, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "vita", "sce_sys", "livearea", "contents")
    os.makedirs(out, exist_ok=True)
    indexed(background()).save(os.path.join(out, "bg.png"), optimize=True)
    indexed(startup()).save(os.path.join(out, "startup.png"), optimize=True)
    print("bg.png and startup.png written to", out)
