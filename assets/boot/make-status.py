#!/usr/bin/env python3
"""The startup panel's "Starting up..." line, zacos-status-{1..6}x.png, in
Cloecoal (assets/fonts), smooth at every scale. Run it from the source tree
after changing the text or the size; needs python3-pil. The sizes are
PL_STARTUP_STATUS_* in lib/welcome.h."""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

TEXT, W, H, BASELINE, SIZE = "Starting up...", 120, 20, 14, 12
here = Path(__file__).resolve().parent
for s in range(1, 7):
    font = ImageFont.truetype(here.parent / "fonts/Cloecoal-Regular.ttf", SIZE * s,
                              layout_engine=ImageFont.Layout.BASIC)
    mask = Image.new("L", (W * s, H * s))
    left, _, right, _ = font.getbbox(TEXT, anchor="ls")
    ImageDraw.Draw(mask).text(((W * s - (right - left)) // 2 - left, BASELINE * s), TEXT,
                              fill=255, font=font, anchor="ls")
    out = Image.new("RGBA", mask.size, (0, 0, 0, 0))
    out.putalpha(mask)
    out.save(here / f"zacos-status-{s}x.png", optimize=True)
