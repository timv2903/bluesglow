#!/usr/bin/env python3
"""Turns the pictures of render.py (PNG) into the files the plugin embeds: a JPEG for the colours and, where
a picture has transparent parts, a grey PNG with the opacity (<name>.a.png).

    pack.py <folder with the pictures>

Needs Pillow and numpy. Results in plugin/ui/graphics/. Only the pictures in the folder are replaced.
"""
import io
import os
import sys

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "plugin", "ui", "graphics")

# width in pixels (0 = as it is) and JPEG quality, by the start of the name
SIZES = (("amp-", 0, 84), ("pedal-", 0, 86), ("cab-", 0, 84), ("rack-", 0, 84), ("room-", 0, 80), ("pickup-", 0, 86), ("speaker-", 0, 88), ("mic-", 0, 88), ("plug-", 0, 90), ("tank-", 0, 88),
         ("tube-", 264, 90), ("knob-pointer-", 0, 90), ("knob-pedal-white", 216, 90), ("knob-", 1600, 90), ("lever-", 140, 90),
         ("footswitch", 170, 90), ("fader", 110, 90), ("logo", 880, 90))
SMALL = (684, 86)       # "<amp>-small" for the galleries


def box(x, r):
    """Mean over 2 r + 1 rows"""
    s = np.cumsum(np.pad(x, ((r + 1, r), (0, 0)), "edge"), axis=0)
    return (s[2 * r + 1:] - s[:-2 * r - 1]) / (2 * r + 1)


def bleed(rgb, a):
    """Colours grow into the transparent parts: no fringe, and the JPEG has no edge to blur there."""
    out, know = rgb * (a > 0)[..., None], (a > 0).astype(float)
    for r in (2, 4, 8, 16, 32, 64):
        blur = lambda x: box(box(x, r).T, r).T
        k = blur(know)
        fill = np.dstack([blur(out[..., c]) for c in range(3)]) / np.maximum(k, 1e-6)[..., None]
        new = (know == 0) & (k > 1e-4)
        out[new] = fill[new]
        know[new] = 1.0
    return out


def fade(a, cell):
    """Shadows of the small parts end softly, as a disc, before the edge of their picture (or of their cell in a sheet)"""
    c = (np.arange(cell) + .5) / cell - .5
    r = np.hypot(*np.meshgrid(c, c))
    t = np.clip((.5 - r) / .14, 0, 1)
    t = t * t * (3 - 2 * t)
    t = np.tile(t, (a.shape[0] // cell, a.shape[1] // cell))
    return np.where(a > 200, a, a * t)


def fade_edges(im):
    """The same for whole devices, towards the four edges"""
    x = np.asarray(im).astype(float)
    ramp = lambda n: np.clip(np.minimum(np.arange(n) / n, 1 - np.arange(n) / n) / .20, 0, 1)
    k = np.outer(ramp(x.shape[0]), ramp(x.shape[1]))
    shadow = (x[..., :3].max(-1) < 18) & (x[..., 3] < 250)
    x[..., 3] = np.where(shadow, x[..., 3] * k * k * (3 - 2 * k), x[..., 3])
    return Image.fromarray(x.round().astype("uint8"))


def pack(name, im, width, quality):
    """Writes one picture, returns its size in bytes"""
    if width:   # with multiplied colours, otherwise the edges get a dark rim
        h = round(im.height * width / im.width)
        im = im.convert("RGBa").resize((width, h), Image.LANCZOS).convert("RGBA") if im.mode == "RGBA" else im.resize((width, h), Image.LANCZOS)
    if name.startswith(("knob-", "lever-", "footswitch", "fader")) and not name.startswith("knob-pointer-"):
        x = np.array(im)
        x[..., 3] = fade(x[..., 3].astype(float), im.height) + .5
        im = Image.fromarray(x)
    jpg, mask = os.path.join(OUT, name + ".jpg"), os.path.join(OUT, name + ".a.png")
    if im.mode == "RGBA" and im.getextrema()[3][0] < 255:
        x = np.asarray(im).astype(float)
        Image.fromarray(np.clip(bleed(x[..., :3], x[..., 3]) + .5, 0, 255).astype("uint8")).save(
            jpg, quality=quality, subsampling=0 if quality >= 88 else 2, optimize=True, progressive=True)
        im.getchannel("A").save(mask, optimize=True)
        return os.path.getsize(jpg) + os.path.getsize(mask)
    im.convert("RGB").save(jpg, quality=quality, optimize=True, progressive=True)
    return os.path.getsize(jpg)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    os.makedirs(OUT, exist_ok=True)
    count = total = 0
    for file in sorted(os.listdir(sys.argv[1])):
        name = os.path.splitext(file)[0]
        size = next(((w, q) for start, w, q in SIZES if name.startswith(start)), None)
        if not size or not file.endswith(".png"):
            continue
        im = Image.open(os.path.join(sys.argv[1], file))
        if name.startswith(("pedal-", "cab-", "rack-", "pickup-", "plug-")):
            im = fade_edges(im)
        total += pack(name, im, *size)
        count += 1
        if name.startswith("amp-"):
            total += pack(name + "-small", im, *SMALL)
            count += 1
    print(count, "pictures,", total // 1024, "KB")


main()
