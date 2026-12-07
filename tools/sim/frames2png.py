#!/usr/bin/env python3
"""Convert sim frames (1024 bytes each, U8g2 page layout) into PNGs / an animated GIF.
usage: frames2png.py frames.bin outdir [--frames 10,50,90] [--gif out.gif --from 0 --to 300 --step 2] [--scale 4]"""
import argparse, os
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("bin"); ap.add_argument("outdir")
ap.add_argument("--frames", default="")
ap.add_argument("--gif", default="")
ap.add_argument("--from", dest="start", type=int, default=0)
ap.add_argument("--to", type=int, default=-1)
ap.add_argument("--step", type=int, default=2)
ap.add_argument("--scale", type=int, default=4)
ap.add_argument("--sheet", default="")
a = ap.parse_args()
data = open(a.bin, "rb").read()
n = len(data) // 1024
os.makedirs(a.outdir, exist_ok=True)
FG, BG = (210, 235, 255), (8, 10, 18)

def frame(i):
    fb = data[i * 1024:(i + 1) * 1024]
    img = Image.new("RGB", (128, 64), BG)
    px = img.load()
    for page in range(8):
        for x in range(128):
            b = fb[page * 128 + x]
            for bit in range(8):
                if b >> bit & 1:
                    px[x, page * 8 + bit] = FG
    return img.resize((128 * a.scale, 64 * a.scale), Image.NEAREST)

if a.frames:
    for i in [int(v) for v in a.frames.split(",")]:
        if i < n:
            frame(i).save(os.path.join(a.outdir, "f%04d.png" % i))
if a.sheet:
    idx = [int(v) for v in a.frames.split(",") if int(v) < n]
    cols = 3
    rows = (len(idx) + cols - 1) // cols
    W, H = 128 * a.scale, 64 * a.scale
    sheet = Image.new("RGB", (cols * (W + 6) + 6, rows * (H + 6) + 6), (60, 60, 80))
    for k, i in enumerate(idx):
        sheet.paste(frame(i), (6 + (k % cols) * (W + 6), 6 + (k // cols) * (H + 6)))
    sheet.save(a.sheet)
    print("sheet ->", a.sheet)
if a.gif:
    to = n if a.to < 0 else min(n, a.to)
    imgs = [frame(i) for i in range(a.start, to, a.step)]
    imgs[0].save(a.gif, save_all=True, append_images=imgs[1:], duration=int(1000 / 30 * a.step), loop=0)
    print("gif ->", a.gif, len(imgs), "frames")
print("total frames", n)
