#!/usr/bin/env python3
"""make_skin.py - draws Glaze's touch pages and writes them to ../skins/.

    python3 tools/make_skin.py <params.json from the SDK's host_sim dump> <folder with TitanOne-Regular.ttf and TitilliumWeb-*.ttf>

The idea: a sound gets a glaze, like a pot. Each engine is one glaze with its own page. The big dial is a plate seen from above
that fills with glaze as you turn it up; modes and presets are a potter's test tiles, bare clay until you pick them.
Mode, control and preset names are read from src/, so the pages always show what the code does.
"""
import json
import math
import os
import re
import shutil
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import skinkit as kit

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "skins")
FONTS = sys.argv[2] if len(sys.argv) > 2 else ""

NAMES = ["NEO", "RETRO", "DYNAMO", "FLUXX", "BOOST", "MICRO"]
TITLES = ["Neo", "Retro", "Dynamo", "Fluxx", "Boost", "Micro"]
#         glaze            where it pools     the page           writing on the glaze
GLAZES = [((196, 128, 255), (112, 44, 190), (44, 20, 74), (30, 12, 52)),
          ((246, 170, 58), (176, 88, 14), (70, 34, 12), (48, 22, 6)),
          ((58, 116, 255), (18, 48, 176), (12, 26, 82), (255, 255, 255)),
          ((58, 206, 152), (8, 116, 92), (6, 54, 48), (2, 38, 32)),
          ((236, 62, 48), (142, 14, 22), (72, 10, 18), (255, 255, 255)),
          ((214, 234, 232), (138, 178, 182), (40, 62, 72), (22, 40, 48))]
CLAY, CLAY_DEEP, INK, CREAM = (214, 192, 166), (170, 142, 114), (62, 42, 30), "#fff3e0"
WHAT = [  # what each mode does, in a few words
    ["Wide, detuned stereo", "Glittering reverb", "Digital crunch", "Hard distortion", "Rotating speaker", "Sweeping phaser", "Filter that moves", "Metallic resonance",
     "Adds an octave", "Punch and air", "Wobbly warm tape", "Slow detuned drift"],
    ["Small tube amp", "Old cassette", "Voice on a phone", "Fuzz pedal", "Plate reverb", "Tape echo", "Vibe and phaser", "Lush chorus", "Crackle and dust", "Game console echo",
     "Pulsing amp", "Wah that sweeps"],
    ["Cuts into 16ths", "Cuts in triplets", "Repeats slices", "Plays slices backwards", "Filter in steps", "Ducks on the beat", "Slows down each bar", "Jumps in octaves", "Bouncing echoes",
     "Reverb in pulses", "Turntable moves", "Swings left and right"],
    ["Filter sequence", "Notes in a pattern", "Ring modulator", "Chip-sound bleeps", "Growling filter", "Spinning in steps", "Echoes in a grid", "Vowel sounds", "Cuts and filter",
     "Eerie vibrato", "Shimmering arpeggio", "Random changes"],
    ["Reverb that swells", "Opens a filter", "Pitch climbs", "Noise climbs", "Echoes pile up", "Spins faster", "Sinks and closes", "Huge dark reverb", "Power goes down", "Drowns in reverb",
     "Chops speed up", "Breaks into bits"],
    ["More air on top", "Fuller lows", "Holds it together", "Wider stereo", "Soft saturation", "A small room", "One short echo", "Light chorus", "More punch", "Lows to the centre", "Darker or brighter",
     "A little dirt"]]

PLATE, PLATE_FRAMES, POT, POT_FRAMES = 280, 36, 116, 48
TILE = (212, 94)
SWEPT = ("T_CUT", "T_PITCH", "T_GRATE", "T_DTIME", "T_MRATE")       # what Flip turns around (evalRecipe in glaze_recipes.h)


def read_source():
    text = open(os.path.join(ROOT, "src", "glaze_recipes.h")).read()
    modes = []
    for m in re.finditer(r'^ \{ "([^"]+)", \{([^}]+)\}.*?END \} \}', text, re.M | re.S):
        flips = any(t in SWEPT and float(e) != 0 for t, e in re.findall(r"AC?\((T_\w+),[^,]+,(-?[\d.]+)f?,", m[0]))
        modes.append((m[1], re.findall(r'"([^"]+)"', m[2]), flips))
    presets = [(m[1], int(m[2])) for m in re.finditer(r'^ \{ "([^"]+)",\s*(\d+),', open(os.path.join(ROOT, "src", "glaze_factory.h")).read(), re.M)]
    assert len(modes) == 72 and len(presets) == 72, (len(modes), len(presets))
    return [modes[e * 12:e * 12 + 12] for e in range(6)], [presets[e * 12:e * 12 + 12] for e in range(6)]


# ---------------------------------------------------------------- clay and glaze

def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


TITAN, TEXT = "TitanOne-Regular.ttf", "TitilliumWeb-SemiBold.ttf"


def noise(w, h, cell, seed):
    """soft random blotches, -1..1"""
    small = np.random.default_rng(seed).uniform(-1, 1, (max(2, int(h / cell) + 2), max(2, int(w / cell) + 2))).astype(np.float32)
    return np.asarray(Image.fromarray(small).resize((w, h), Image.BICUBIC))


def blur(a, r):
    lo, hi = float(a.min()), float(a.max())
    if hi - lo < 1e-9:
        return a
    im = Image.fromarray(((a - lo) / (hi - lo) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))
    return np.asarray(im).astype(np.float32) / 255 * (hi - lo) + lo


def ramp(x, lo, hi):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def light(height, glazed, e, seed, thick=1.0):
    """shades a height map (pixels) lit from the top left: matt speckled clay, or glossy glaze that is darker where it lies thick"""
    h, w = height.shape
    gy, gx = np.gradient(height)
    n = 1 / np.sqrt(gx * gx + gy * gy + 1)
    nx, ny = -gx * n, -gy * n
    diffuse = np.clip(nx * -.48 + ny * -.62 + n * .62, 0, 1.3)
    speck = noise(w, h, 1.6, seed) > .82
    clay = np.array(CLAY, np.float32) * (1 + .05 * noise(w, h, 26, seed + 1)[..., None])
    clay = np.where(speck[..., None], clay * .78, clay) * (.42 + .80 * diffuse[..., None])
    bright, deep = (np.array(c, np.float32) for c in GLAZES[e][:2])
    pool = np.clip(.5 + .28 * noise(w, h, 34, seed + 2) + .06 * noise(w, h, 9, seed + 3) + (thick - 1), 0, 1)[..., None]
    glaze = (deep + (bright - deep) * pool) * (.50 + .72 * diffuse[..., None])
    shine = np.clip(nx * -.40 + ny * -.55 + n * .73, 0, 1) ** 46
    glaze = glaze + 235 * .75 * shine[..., None]
    m = glazed[..., None]
    return clay * (1 - m) + glaze * m


def finish(rgb, alpha, size, shadow=0):
    a = np.dstack([np.clip(rgb, 0, 255), np.clip(alpha, 0, 1) * 255]).astype(np.uint8)
    im = Image.fromarray(a, "RGBA")
    if shadow:
        dark = Image.new("RGBA", im.size)
        dark.putalpha(im.getchannel("A").filter(ImageFilter.GaussianBlur(shadow)).point(lambda v: int(v * .55)))
        base = Image.new("RGBA", im.size)
        base.alpha_composite(dark, (0, shadow))
        base.alpha_composite(im)
        im = base
    return im.resize(size, Image.LANCZOS)


def plate(e, v, size, well):
    """a thrown plate, glazed clockwise from the lower left as far as v; the well in the middle holds the number"""
    S = size * 2
    y, x = np.mgrid[0:S, 0:S].astype(np.float32)
    x, y = (x - S / 2 + .5) / (S / 2), (y - S / 2 + .5) / (S / 2)
    r, k = np.hypot(x, y), S / 2
    R = .90
    turn = (np.degrees(np.arctan2(y, x)) - 135) % 360 / 270                      # 0..1 along the dial, more than 1 in the gap below
    # the pot: a rounded rim, a sloping wall with throwing rings, a flat well
    rim = np.exp(-((r - R * .90) / .085) ** 2) * .16
    wall = ramp(r, well, R * .84) * .20
    rings = .0045 * np.sin(r * 92 + .6 * np.sin(np.arctan2(y, x) * 2)) * ramp(r, well, well + .06)
    shape = rim + wall + rings
    shape = shape * ramp(-r, -R, -R + .05) - .0 * r
    # the edge of the glaze runs unevenly, as if poured
    edge = v + (.030 * np.sin(r * 17 + e) + .018 * np.sin(r * 41 + 2 * e)) * math.sin(math.pi * min(1, max(0, v))) ** .5
    if v <= 0:
        g = np.zeros_like(r)
    else:
        g = ramp(edge - turn, -.012, .012) * (turn < 1.06) * ramp(r, well + .015, well + .04) * ramp(turn, -.5, 0) * (1 if v < 1 else ramp(-turn, -1.02, -1.0))
        g = g * ramp(-turn, -1.02, -1.0)
    height = (shape + .022 * blur(g, S * .008)) * k * .55
    rgb = light(height, g, e, 100 * e + 7)
    # the well: calm, dark, so the number reads
    inside = ramp(-r, -well - .012, -well + .012)
    page = np.array(GLAZES[e][2], np.float32) * (.55 + .35 * ramp(y + 1, .4, 1.6))[..., None]
    rgb = rgb * (1 - inside[..., None]) + page * inside[..., None]
    # a mark at each end of the travel
    for a in (0, 1):
        t = math.radians(135 + 270 * a)
        d = np.hypot(x - math.cos(t) * .965, y - math.sin(t) * .965)
        dot = ramp(-d, -.022, -.012)
        rgb = rgb * (1 - dot[..., None]) + np.array((255, 243, 224)) * dot[..., None]
        r = np.where(d < .022, 0, r)
    return finish(rgb, np.where(r < R, 1, ramp(-r, -R - .012, -R)), (size, size), 5 if size > 150 else 3)


def strip(job):
    e, size, frames, well, name = job
    im = Image.new("RGBA", (size, size * frames))
    for f in range(frames):
        im.paste(plate(e, f / (frames - 1), size, well), (0, f * size))
    im.save(os.path.join(OUT, name))


def slab(w, h, e, glazed, seed, radius=20):
    """a flat tile of clay; when glazed, a strip at the bottom stays bare, as on a potter's test tile"""
    W, H = w * 2, h * 2
    mask = Image.new("L", (W, H))
    ImageDraw.Draw(mask).rounded_rectangle((8, 5, W - 9, H - 13), radius, fill=255)
    a = np.asarray(mask).astype(np.float32) / 255
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    height = blur(a, 5) * 9 + .22 * noise(W, H, 14, seed)
    if glazed:
        line = H - 27 + 5 * np.sin(x / 31 + seed) + 3 * np.sin(x / 13 + 2 * seed)
        g = ramp(line - y, -1.5, 1.5)
        height = height + blur(g, 3) * 3
    else:
        g = np.zeros_like(a)
    return finish(light(height, g, e, seed), a, (w, h), 4)


def write(im, box, text, name, size, fill, anchor="mm"):
    """text drawn at double size for clean edges, shrunk to fit its box"""
    x, y, w = box
    big = im.resize((im.width * 2, im.height * 2), Image.LANCZOS)
    d = ImageDraw.Draw(big)
    while font(name, size * 2).getlength(text) > w * 2:
        size -= 1
    d.text((x * 2, y * 2), text, font=font(name, size * 2), fill=fill, anchor=anchor)
    return big.resize(im.size, Image.LANCZOS)


def tile(job):
    e, on, seed, title, sub, name = job
    im = slab(*TILE, e, on, seed)
    ink = GLAZES[e][3] if on else INK
    im = write(im, (TILE[0] / 2, 31, TILE[0] - 26), title, TITAN, 25, ink)
    im = write(im, (TILE[0] / 2, 60, TILE[0] - 22), sub, TEXT, 18, ink)
    im.save(os.path.join(OUT, name))


def plaque(job):
    e, on, w, h, text, size, name = job[:7]
    im, ink, y = slab(w, h, e, on, 5), GLAZES[e][3] if on else INK, h / 2 - (4 if on else 2)
    if len(job) > 7:         # a power sign in front: this one switches something
        big = im.resize((w * 4, h * 4), Image.LANCZOS)
        d, cx, cy = ImageDraw.Draw(big), 22 * 4, y * 4
        d.arc((cx - 28, cy - 26, cx + 28, cy + 30), -50, 230, fill=ink, width=9)
        d.line((cx, cy - 34, cx, cy - 2), fill=ink, width=9)
        im = write(big.resize((w, h), Image.LANCZOS), (w / 2 + 14, y, w - 48), text, TITAN, size, ink)
    else:
        im = write(im, (w / 2, y, w - 24), text, TITAN, size, ink)
    im.save(os.path.join(OUT, name))


def page(job):
    """the page itself: a wall washed in the engine's glaze, darker towards the edges, with the engine's name"""
    e, sub, name = job
    W, H = 1280, 628
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    base = np.array(GLAZES[e][2], np.float32)
    wash = 1 + .20 * noise(W, H, 210, e + 40) + .06 * noise(W, H, 40, e + 41)
    glow = np.exp(-((x - 196) ** 2 + (y - 250) ** 2) / 330 ** 2)
    rgb = base * wash[..., None] * (.95 - .30 * ramp(y, 300, 628))[..., None] + np.array(GLAZES[e][1], np.float32) * (.30 * glow)[..., None]
    # fine cracks in the glaze: the borders between random cells
    pts = np.random.default_rng(e + 9).uniform(0, 1, (90, 2)) * (W, H)
    d = np.sort(np.stack([np.hypot(x + 9 * noise(W, H, 60, 3) - p[0], y + 9 * noise(W, H, 60, 4) - p[1]) for p in pts]), axis=0)[:2]
    rgb = rgb * (1 - .16 * ramp(d[0] - d[1], -1.6, -.2))[..., None]
    # the shelf the pots stand on
    rgb = np.where((y > 378)[..., None] & (x > 388)[..., None], rgb * .74, rgb)
    rgb = np.where((np.abs(y - 378) < 1.2)[..., None] & (x > 388)[..., None], rgb * 1.5 + 8, rgb)
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8))
    im = write(im, (20, 36, 230), TITLES[e], TITAN, 50, (255, 243, 224), "lm")
    im.save(os.path.join(OUT, name))


# ---------------------------------------------------------------- the pages

def layout(modes, presets):
    pages, pics = [], []

    def text(x, y, w, h, s, z=20, just="centre", col=CREAM, **more):
        return dict(t="text", x=x, y=y, w=w, h=h, str=s, z=z, just=just, col=col, **more)

    for e, eng in enumerate(NAMES):
        P = lambda n: "%s %s" % (eng, n)
        pics += [(page, (e, 0, "page%d.png" % e)), (strip, (e, PLATE, PLATE_FRAMES, .47, "plate%d.png" % e)), (strip, (e, POT, POT_FRAMES, .30, "pot%d.png" % e))]
        for on in (0, 1):
            pics += [(plaque, (e, on, 128, 56, "On" if on else "Off", 24, "power%d%d.png" % (e, on), True))]
            pics += [(plaque, (e, on, 348, 60, "Flipped: goes the other way" if on else "Flip the direction", 21, "flip%d%d.png" % (e, on)))]
            pics += [(plaque, (e, on, 140, 48, TITLES[c], 19, "chip%d%d%d.png" % (e, c, on), True)) for c in range(6)]
            pics += [(tile, (e, on, 10 * k + e, modes[e][k][0], WHAT[e][k], "mode%d_%d_%d.png" % (e, k, on))) for k in range(12)]
            pics += [(tile, (e, on, 10 * k + e + 5, presets[e][k][0], modes[e][presets[e][k][1]][0], "preset%d_%d_%d.png" % (e, k, on))) for k in range(12)]
        pics += [(plaque, (e, 0, 348, 60, "", 20, "slab%d.png" % e))]

        common = [dict(t="pic", img="page%d" % e, x=0, y=0, w=1280, h=628),
                  dict(t="button", img="power%d1" % e, off="power%d0" % e, step=1, count=1, param=P("On"), x=248, y=10, w=128, h=56),
                  dict(t="knob", img="plate%d" % e, frames=PLATE_FRAMES, drag="Vertical", param=P("Amount"), x=56, y=78, w=PLATE, h=PLATE),
                  text(136, 180, 120, 26, "Amount", 18),
                  dict(t="value", param=P("Amount"), x=126, y=200, w=140, h=62, z=40, just="centre", col=CREAM)]
        for c in range(6):
            common.append(dict(t="button", img="chip%d%d1" % (e, c), off="chip%d%d0" % (e, c), step=1, count=1, param=NAMES[c] + " On", x=392 + c * 146, y=12, w=140, h=48))
        grid = [(392 + (k % 4) * 220, 70 + (k // 4) * 101) for k in range(12)]

        def pots(names, params, x0, step):
            out = []
            for k, (n, p) in enumerate(zip(names, params)):
                cx = x0 + step * k
                if isinstance(n, str):
                    out.append(text(cx - step // 2 + 4, 390, step - 8, 34, n, 22))
                else:
                    out += [text(cx - step // 2 + 4, 390, step - 8, 34, s, 22, when=[P("Mode"), m, 12]) for m, s in enumerate(n)]
                out.append(dict(t="knob", img="pot%d" % e, frames=POT_FRAMES, drag="Vertical", param=p, x=cx - POT // 2, y=430, w=POT, h=POT))
                out.append(dict(t="value", param=p, x=cx - 70, y=552, w=140, h=38, z=24, just="centre", col=CREAM))
            return out

        # first page: the 12 modes, and the chosen mode's four controls under their own names
        items = common + [dict(t="button", img="mode%d_%d_1" % (e, k), off="mode%d_%d_0" % (e, k), step=k, count=12, param=P("Mode"), x=x, y=y, w=212, h=94) for k, (x, y) in enumerate(grid)]
        controls = [[modes[e][m][1][c] for m in range(12)] for c in range(4)]
        items += pots(controls + ["Level (dB)"], [P("Control %d" % (c + 1)) for c in range(4)] + [P("Level")], 479, 174)
        items += [text(20, 378, 200, 28, "Preset", 20, "left"), dict(t="pic", img="slab%d" % e, x=20, y=406, w=348, h=60),
                  dict(t="menu", param=P("Preset"), x=20, y=406, w=348, h=54, z=23, just="centre", col="#3e2a1e")]
        items += [dict(t="button", img="flip%d1" % e, off="flip%d0" % e, step=1, count=1, param=P("Flip"), x=20, y=484, w=348, h=60, when=[P("Mode"), m, 12]) for m in range(12) if modes[e][m][2]]
        items += [text(20, 562, 360, 26, "The top row switches engines on and off.", 17, "left"), text(20, 588, 360, 26, "Use several and they add up, left to right.", 17, "left")]
        pages.append(dict(name=eng, fn=e, sub=0, items=items, qlinks=[
            P("Amount"), P("Control 1"), P("Control 2"), P("Level"), P("Mode"), P("Control 3"), P("Control 4"), P("Flip"), P("Preset"), "Input", "Mix", "Output", P("On"), P("In"), None, None]))

        # second page: the 12 presets, your own files and the whole plugin's levels
        items = common + [dict(t="button", img="preset%d_%d_1" % (e, k), off="preset%d_%d_0" % (e, k), step=k + 1, count=13, param=P("Preset"), x=x, y=y, w=212, h=94) for k, (x, y) in enumerate(grid)]
        items += [text(20, 378, 340, 28, "Your library folder", 20, "left"), dict(t="pic", img="slab%d" % e, x=20, y=406, w=348, h=60),
                  dict(t="drag", param=P("Folder"), x=28, y=408, w=332, h=50, z=21, col="#3e2a1e"),
                  text(20, 470, 340, 28, "Your library preset", 20, "left"), dict(t="pic", img="slab%d" % e, x=20, y=498, w=348, h=60),
                  dict(t="drag", param=P("File"), x=28, y=500, w=332, h=50, z=21, col="#3e2a1e"),
                  text(20, 566, 360, 26, "Drag up or down. Put .patch files on the drive,", 16, "left"), text(20, 590, 360, 26, "in a folder named Glaze Presets.", 16, "left")]
        items += pots(["Engine in", "Engine level", "Plugin input", "Plugin mix", "Plugin output"], [P("In"), P("Level"), "Input", "Mix", "Output"], 479, 174)
        pages.append(dict(name="PRESETS", fn=e, sub=1, items=items, qlinks=[
            P("Amount"), P("In"), P("Level"), P("On"), P("Preset"), "Input", "Mix", "Output", P("Folder"), P("File"), P("Mode"), P("Flip"), P("Control 1"), P("Control 2"), P("Control 3"), P("Control 4")]))
    return pages, pics


def draw(job):
    job[0](job[1])


def main():
    params = json.load(open(sys.argv[1]))["params"]
    modes, presets = read_source()
    for p in params:
        e = NAMES.index(p["name"].split()[0]) if p["name"].split()[0] in NAMES else -1
        if e >= 0 and p["name"].endswith(" Mode"):
            p["choices"] = [m[0] for m in modes[e]]
        if e >= 0 and p["name"].endswith(" Preset"):
            p["choices"] = ["Own settings"] + [m[0] for m in presets[e]]
        p["choices"] = p.get("choices") or ["-"]
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    pages, pics = layout(modes, presets)
    with ProcessPoolExecutor() as pool:
        list(pool.map(draw, pics, chunksize=4))
    skin = kit.Skin(params)
    skin.lists |= {"%s Mode" % n for n in NAMES}
    tabs = [skin.tab(p) for p in pages]
    info = lambda: kit.O(("version", 1), ("type", "CompleteDescription"))
    tui = kit.O(("pageData", kit.O(("version", 1), ("componentDefinitions", kit.O(("version", 2), ("importFiles", []),
                ("localComponentDefinitions", [kit.O(("key", k), ("value", v)) for k, v in skin.defs.items()]))),
                ("replacementStrings", [kit.O(("key", skin.p(n)), ("value", skin.choices[n])) for n in sorted(skin.lists, key=skin.index.get)]), ("info", info()), ("tabs", tabs))))
    program = ["Effect", "Macro 1", "Macro 2", "Output", "Mode", "Macro 3", "Macro 4", "Mix", "Engine", "Flip", "Input"]
    q = kit.O(("version", 4), ("info", info()), ("Screen Mode Q-Links", kit.O(("version", 4), ("map", [
        kit.O(("Tab", p["fn"] + 1), ("SubTab", p["sub"] + 1), ("Bank Direction", "RowTopDown"), ("Q-Links", kit.knobs(skin.index, p["qlinks"]))) for p in pages]))),
        ("Program Mode Q-Links", kit.knobs(skin.index, program)))
    for name, data in (("TUI", tui), ("Q-Links", q)):
        open(os.path.join(OUT, name + ".json"), "w").write(kit.dump_pairs(data) + "\n")
    size = sum(math.prod(Image.open(os.path.join(OUT, f)).size) * 4 for f in os.listdir(OUT) if f.endswith(".png"))
    print("%d pages, %d pictures, %.0f MB once decoded" % (len(pages), len(pics), size / 1e6))


if __name__ == "__main__":
    main()
