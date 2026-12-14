#!/usr/bin/env python3
"""
Flowstate Core plug-in icon generator.

Draws a product icon the way the house lockups work: the acid wave-cut diamond
over the near-black field, with the product name set beneath it in Archivo Black.

    python3 Tools/make_plugin_icon.py "SNIPSNIP" path/to/icon.png

Requires Pillow and an Archivo Black TTF (bundled in each plug-in's Resources/,
or point at Brand/Typography/ArchivoBlack-Regular.ttf with --font).
"""

import argparse
import os
import sys

from PIL import Image, ImageDraw, ImageFont

# House tokens (Brand/tokens.css)
FIELD = (10, 12, 8)        # mark field #0A0C08
INK = (5, 9, 10)           # #05090A
ACID = (190, 242, 60)      # #BEF23C
BONE = (230, 239, 236)     # #E6EFEC

# The mark's own geometry, in its 1000 x 1000 space: (x, height, corner radius).
# SNIPSNIP's mark clips the three inner peaks flat at a common ceiling.
BARS = [
    (244.00, 140.00, 26.00),
    (359.00, 600.00, 4.00),
    (474.00, 600.00, 4.00),
    (589.00, 600.00, 4.00),
    (704.00, 140.00, 26.00),
]
BAR_WIDTH = 52.0


def draw_mark(img, cx, cy, size, glyph="wave"):
    d = ImageDraw.Draw(img)
    half = size / 2.0
    d.polygon([(cx, cy - half), (cx + half, cy), (cx, cy + half), (cx - half, cy)], fill=ACID)

    scale = size / 1000.0
    left = cx - half
    top = cy - half

    if glyph == "squeeze":
        # a bar being compressed at the waist
        pts = [(455, 250), (545, 250), (507, 500), (545, 750), (455, 750), (493, 500)]
        d.polygon([(cx + (x - 500) * scale, cy + (y - 500) * scale) for x, y in pts], fill=FIELD)
        return

    if glyph == "impact":
        r = 96.0 * scale
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=FIELD)
        stroke = max(1, round(58.0 * scale))
        for a0, a1 in ((135, 225), (-45, 45)):
            rr = 240.0 * scale
            d.arc([cx - rr, cy - rr, cx + rr, cy + rr], a0, a1, fill=FIELD, width=stroke)
        return

    for x, h, rr in BARS:
        w = BAR_WIDTH * scale
        hh = h * scale
        x0 = left + x * scale
        y0 = top + (500.0 - h / 2.0) * scale
        d.rounded_rectangle([x0, y0, x0 + w, y0 + hh], radius=rr * scale, fill=FIELD)


def fit_font(path, text, max_width, max_height):
    size = 8
    while size < 1000:
        font = ImageFont.truetype(path, size)
        box = font.getbbox(text)
        w = box[2] - box[0]
        h = box[3] - box[1]
        if w > max_width or h > max_height:
            break
        size += 2
    return ImageFont.truetype(path, max(8, size - 2))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("name", help="product name, e.g. SNIPSNIP")
    ap.add_argument("out", help="output PNG path")
    ap.add_argument("--size", type=int, default=1024)
    ap.add_argument("--font", default=None, help="Archivo Black TTF")
    ap.add_argument("--mark", default="wave", choices=["wave", "impact", "squeeze"],
                    help="wave = SNIPSNIP, impact = BANGBANG, squeeze = SQUISH")
    args = ap.parse_args()

    hier = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

    if args.font is None:
        candidates = [
            os.path.join(hier, "Resources", "ArchivoBlack-Regular.ttf"),
            os.path.join(hier, "Brand", "Typography", "ArchivoBlack-Regular.ttf"),
        ]
        args.font = next((c for c in candidates if os.path.exists(c)), candidates[0])

    if not os.path.exists(args.font):
        sys.exit(f"font not found: {args.font}")

    S = args.size
    img = Image.new("RGB", (S, S), INK)

    # mark occupies the upper 62%, name the lower band
    mark_size = S * 0.46
    draw_mark(img, S / 2.0, S * 0.38, mark_size, args.mark)

    name = args.name.upper()
    font = fit_font(args.font, name, S * 0.78, S * 0.13)
    d = ImageDraw.Draw(img)
    box = d.textbbox((0, 0), name, font=font)
    w = box[2] - box[0]
    h = box[3] - box[1]
    x = (S - w) / 2.0 - box[0]
    y = S * 0.72 - box[1]
    d.text((x, y), name, font=font, fill=BONE)

    img.save(args.out)
    img.resize((S // 2, S // 2), Image.LANCZOS).save(
        os.path.splitext(args.out)[0] + "_512.png")
    print(f"wrote {args.out} ({w:.0f}px name, font {font.size})")


if __name__ == "__main__":
    main()
