#!/usr/bin/env python3
"""Makes the pictures of the window.

    render.py <folder> [name ...]      all pictures, or those whose name starts like this
    pack.py <folder>                   puts them into plugin/ui/graphics/

Needs Pillow, numpy and Blender as a Python module:  python3 -m venv venv && venv/bin/pip install bpy pillow numpy
All of them take about half an hour on four cores.
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))

# name in the plugin: (script, what it draws, pixels per pixel of the window, samples)
PICTURES = {}
for k in ("blackface", "tweed", "gold", "brit", "steel", "carbon", "texas", "stack"):
    PICTURES["amp-" + k] = ("amps", k, 2, 16)
for k in ("wah", "comp", "boost", "fuzz", "ts", "golden", "vibe", "echo", "treble", "radio", "breaker", "octave"):
    PICTURES["pedal-" + k] = ("pedals", k, 2, 16)
for k, what in (("112-open", "c112"), ("212-open", "c212"), ("410-tweed", "c410"), ("112-closed", "c112c"), ("212-oval", "c212o"),
                ("412-closed", "c412"), ("115-open", "c115"), ("user-ir", "cir")):
    PICTURES["cab-" + k] = ("cabinets", what, 2, 12)
    PICTURES["cab-" + k + "-speakers"] = ("cabinets", what + "_b", 2, 12)
for k, what in (("rack-eq", "eq"), ("rack-doubler", "dbl"), ("rack-delay", "dly"), ("rack-reverb", "rev"), ("room-pedalboard", "board"), ("room-shelf", "shelf"),
                ("room-bench", "bench"), ("room-studio", "rackbg"), ("pickup-single-coil", "single"), ("pickup-humbucker", "hum")):
    PICTURES[k] = ("pedals", what, 2, 16)
for k in ("out", "in", "left", "right"):
    PICTURES["plug-" + k] = ("pedals", "plug_" + k, 3, 32)
for k, what in (("2-long", "tank2l"), ("3-long", "tank3l"), ("3-short", "tank3s")):
    PICTURES["tank-" + k] = ("cabinets", what, 2, 48)
for k, what in (("speaker-section", "section"), ("mic-dynamic", "dyn"), ("mic-ribbon", "rib"), ("mic-condenser", "con")):
    PICTURES[k] = ("cabinets", what, 2, 48)
for k in ("power", "power_glow", "kt66", "kt66_glow", "el34", "el34_glow", "rectifier", "preamp"):
    PICTURES["tube-" + k.replace("_", "-")] = ("tubes", k, 3, 48)
for k, what, scale in (("knob-skirt", "skirt", 3), ("knob-aluminium", "aluk", 3), ("knob-cap", "cap", 3), ("knob-studio", "studio", 3),
                       ("knob-pedal", "pedal", 3), ("knob-pedal-cream", "pedalc", 3), ("knob-pedal-white", "pedalw", 3),
                       ("knob-pointer-black", "chickenb", 2), ("knob-pointer-cream", "chickenk", 2), ("knob-pointer-shadow", "chickens", 2), ("lever-up", "up", 3), ("lever-down", "down", 3),
                       ("footswitch", "foot", 3), ("fader", "fader", 3), ("logo", "logo", 4)):
    PICTURES[k] = ("parts", what, scale, 64)


def engraved_logo(path, w=1760, h=480, more=4):
    """The logo cut into a brass plate: dark, with a light edge below"""
    import json

    from PIL import Image, ImageDraw

    with open(os.path.join(HERE, "logo.json")) as f:
        logo = json.load(f)
    xs = [a for q in logo for a, _ in q[0]]
    scale = .9 * w * more / (max(xs) - min(xs))
    out = Image.new("RGBA", (w, h))
    for colour, dy in (((255, 233, 176, 140), 9), ((29, 20, 10, 255), 0)):
        mask = Image.new("L", (w * more, h * more))
        draw = ImageDraw.Draw(mask)
        for q in logo:
            for i, ring in enumerate(q):    # the first one is the outline, the others are holes
                draw.polygon([(w * more / 2 + (a - (max(xs) + min(xs)) / 2) * scale, (h / 2 + dy) * more - (b - .263) * scale) for a, b in ring],
                             fill=0 if i else 255)
        mask = mask.resize((w, h), Image.LANCZOS)
        layer = Image.new("RGBA", (w, h), colour[:3] + (0,))
        layer.putalpha(mask.point(lambda v: v * colour[3] // 255))
        out = Image.alpha_composite(out, layer)
    out.save(path)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    folder, wanted = os.path.abspath(sys.argv[1]), tuple(sys.argv[2:])
    os.makedirs(os.path.join(folder, "textures"), exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, "textures.py"), os.path.join(folder, "textures")], check=True)
    if not wanted or "logo-engraved".startswith(wanted):
        engraved_logo(os.path.join(folder, "logo-engraved.png"))

    def one(name):
        script, what, scale, samples = PICTURES[name]
        path = os.path.join(folder, name + ".png")
        if os.path.exists(path):
            os.remove(path)
        r = subprocess.run([sys.executable, os.path.join(HERE, script + ".py"), what, path, str(scale), str(samples), "2"],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        ok = r.returncode == 0 and os.path.exists(path)
        print(name if ok else name + ": FAILED\n" + r.stdout[-2000:], flush=True)
        return ok

    names = [n for n in PICTURES if not wanted or n.startswith(wanted)]
    with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
        if not all(list(pool.map(one, names))):
            sys.exit(1)


main()
