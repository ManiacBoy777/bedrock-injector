#!/usr/bin/env python3
"""Knock the solid background out of the approved icon art, crop to the
subject, and build a multi-size Windows .ico.

The art has a thick black outline around the subject, so a border flood
fill with a color tolerance removes exactly the background and nothing
inside the outline.
"""
import sys
from PIL import Image, ImageDraw, ImageFilter
import numpy as np

SRC = sys.argv[1]
PNG_OUT = sys.argv[2]
ICO_OUT = sys.argv[3]

img = Image.open(SRC).convert("RGB")
w, h = img.size
arr = np.asarray(img).astype(int)

# Background reference color: median of the four corners (all background).
corners = np.array([arr[0, 0], arr[0, -1], arr[-1, 0], arr[-1, -1]])
bg = np.median(corners, axis=0)
print("bg color:", bg)

SENTINEL = (255, 0, 255)
assert not (arr == SENTINEL).all(axis=2).any(), "sentinel color present in art"

def bg_like(px):
    return max(abs(int(px[0]) - bg[0]), abs(int(px[1]) - bg[1]), abs(int(px[2]) - bg[2])) < 50

draw = ImageDraw.Draw(img)
step = 32
seeds = []
for x in range(0, w, step):
    seeds += [(x, 0), (x, h - 1)]
for y in range(0, h, step):
    seeds += [(0, y), (w - 1, y)]
filled = 0
for sx, sy in seeds:
    px = img.getpixel((sx, sy))
    if px == SENTINEL or not bg_like(px):
        continue
    ImageDraw.floodfill(img, (sx, sy), SENTINEL, thresh=42)
    filled += 1
print("flood seeds used:", filled)

arr2 = np.asarray(img)
mask_bg = (arr2 == SENTINEL).all(axis=2)
print("background fraction: %.3f" % mask_bg.mean())

alpha = np.where(mask_bg, 0, 255).astype(np.uint8)
# Slight edge softening so the cut does not look aliased at large sizes.
alpha_img = Image.fromarray(alpha, "L").filter(ImageFilter.GaussianBlur(0.6))

rgba = Image.open(SRC).convert("RGB")
out = rgba.convert("RGBA")
out.putalpha(alpha_img)

# Crop to the subject and re-pad to a square with a small margin.
bbox = Image.fromarray(alpha, "L").getbbox()
print("subject bbox:", bbox)
out = out.crop(bbox)
side = max(out.size)
margin = int(side * 0.03)
canvas = Image.new("RGBA", (side + 2 * margin, side + 2 * margin), (0, 0, 0, 0))
canvas.paste(out, ((canvas.width - out.width) // 2, (canvas.height - out.height) // 2))
out = canvas.resize((1024, 1024), Image.LANCZOS)
out.save(PNG_OUT)
print("wrote", PNG_OUT, out.size)

sizes = [(16, 16), (20, 20), (24, 24), (32, 32), (40, 40),
         (48, 48), (64, 64), (128, 128), (256, 256)]
out.save(ICO_OUT, format="ICO", sizes=sizes)
print("wrote", ICO_OUT)

# Preview: composite over white and over dark gray at 256 and 32 px.
for name, bgc in (("white", (255, 255, 255)), ("dark", (38, 38, 38))):
    for px in (256, 32):
        comp = Image.new("RGBA", (px, px), bgc + (255,))
        comp.alpha_composite(out.resize((px, px), Image.LANCZOS))
        comp.convert("RGB").save(f"/tmp/icon_preview_{name}_{px}.png")
print("previews written")
