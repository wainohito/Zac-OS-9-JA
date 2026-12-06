#!/usr/bin/env python3
"""The icons of the security applications ZacOS 9 JA files in the
Applications folder beside WhiteGate's green shield: the Virus Check
(ClamAV; a red shield with a virus) and Inspectan (a blue shield with a
magnifying glass). Drawn at 512 pixels and scaled down, as WhiteGate's.

    make_security_icons.py OUTDIR

writes OUTDIR/<name>/<size>.png for each name and size.
"""
import math
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

N = 512
SIZES = (16, 22, 24, 32, 48, 64, 128, 256)


def shield_points(inset=0.0):
    """The shield's outline: a flat top with rounded corners, straight
    sides, then a curve down to the point."""
    left, right, top, bottom = 116 + inset, N - 116 - inset, 44 + inset, N - 52 - inset * 1.3
    r = 34 - inset * 0.5
    pts = []
    # top-left corner to top-right corner
    for a in range(180, 271, 10):
        pts.append((left + r + r * math.cos(math.radians(a)), top + r + r * math.sin(math.radians(a))))
    for a in range(270, 361, 10):
        pts.append((right - r + r * math.cos(math.radians(a)), top + r + r * math.sin(math.radians(a))))
    side = top + (bottom - top) * 0.46
    pts.append((right, side))
    mid = N / 2
    # right side curving down to the point (a quadratic curve)
    for i in range(1, 21):
        t = i / 20
        x = (1 - t) ** 2 * right + 2 * (1 - t) * t * right + t ** 2 * mid
        y = (1 - t) ** 2 * side + 2 * (1 - t) * t * (side + (bottom - side) * 0.62) + t ** 2 * bottom
        pts.append((x, y))
    for i in range(1, 20):
        t = i / 20
        x = (1 - t) ** 2 * mid + 2 * (1 - t) * t * left + t ** 2 * left
        y = (1 - t) ** 2 * bottom + 2 * (1 - t) * t * (side + (bottom - side) * 0.62) + t ** 2 * side
        pts.append((x, y))
    pts.append((left, side))
    return pts


def mask(points):
    m = Image.new("L", (N, N), 0)
    ImageDraw.Draw(m).polygon(points, fill=255)
    return m


def gradient(top, bottom):
    g = Image.new("RGBA", (N, N))
    d = ImageDraw.Draw(g)
    for y in range(N):
        t = y / (N - 1)
        d.line([(0, y), (N, y)], fill=tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)) + (255,))
    return g


def shield(top, bottom, line):
    img = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    outer = mask(shield_points())
    # a soft shadow below
    shadow = Image.new("RGBA", (N, N), (0, 0, 0, 90))
    blur = outer.filter(ImageFilter.GaussianBlur(14))
    img.paste(shadow, (0, 10), ImageChops.multiply(blur, Image.new("L", (N, N), 160)))
    img.paste(gradient(top, bottom), (0, 0), outer)
    # the light line just inside the edge
    ring = ImageChops.subtract(mask(shield_points(18)), mask(shield_points(28)))
    img.paste(Image.new("RGBA", (N, N), line), (0, 0), ring)
    # a gloss over the upper half
    gloss = Image.new("L", (N, N), 0)
    ImageDraw.Draw(gloss).ellipse((60, -330, N - 60, 230), fill=40)
    img.paste(Image.new("RGBA", (N, N), (255, 255, 255, 255)), (0, 0), ImageChops.multiply(gloss, outer))
    return img


WHITE = (255, 255, 255, 235)


def virus(img):
    d = ImageDraw.Draw(img)
    cx, cy, r = N / 2, 228, 54
    for k in range(8):
        a = math.radians(k * 45 + 22.5)
        x0, y0 = cx + math.cos(a) * (r - 4), cy + math.sin(a) * (r - 4)
        x1, y1 = cx + math.cos(a) * (r + 34), cy + math.sin(a) * (r + 34)
        d.line([(x0, y0), (x1, y1)], fill=WHITE, width=16)
        d.ellipse((x1 - 17, y1 - 17, x1 + 17, y1 + 17), fill=WHITE)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=WHITE)
    # the cell's spots, in the shield's red
    for (dx, dy, s) in ((-18, -14, 14), (17, -4, 11), (-4, 21, 12)):
        d.ellipse((cx + dx - s, cy + dy - s, cx + dx + s, cy + dy + s), fill=(196, 52, 46, 255))
    return img


def magnifier(img):
    d = ImageDraw.Draw(img)
    cx, cy, r = 236, 210, 58
    a = math.radians(45)
    hx0, hy0 = cx + math.cos(a) * (r + 8), cy + math.sin(a) * (r + 8)
    hx1, hy1 = cx + math.cos(a) * (r + 76), cy + math.sin(a) * (r + 76)
    d.line([(hx0, hy0), (hx1, hy1)], fill=WHITE, width=34)
    d.ellipse((hx1 - 17, hy1 - 17, hx1 + 17, hy1 + 17), fill=WHITE)
    d.ellipse((cx - r - 18, cy - r - 18, cx + r + 18, cy + r + 18), fill=WHITE)
    # the lens: the shield's blue, lighter
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(120, 170, 240, 255))
    d.ellipse((cx - r + 13, cy - r + 10, cx - 4, cy - 7), fill=(200, 225, 255, 200))
    return img


def main(out):
    icons = {
        "zacos9-antivirus": virus(shield((236, 96, 84), (150, 32, 30), (255, 210, 200, 150))),
        "inspectan": magnifier(shield((84, 136, 226), (24, 58, 140), (200, 220, 255, 150))),
    }
    for name, img in icons.items():
        for size in SIZES:
            path = Path(out) / name / f"{size}.png"
            path.parent.mkdir(parents=True, exist_ok=True)
            img.resize((size, size), Image.LANCZOS).save(path, optimize=True)


if __name__ == "__main__":
    main(sys.argv[1])
