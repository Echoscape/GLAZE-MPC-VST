#!/usr/bin/env python3
"""make_skin.py - draws Glaze's artwork and writes its MPC skin (TUI.json + Q-Links.json).

Run:  python3 plugins/Glaze/tools/make_skin.py      (writes plugins/Glaze/skins/)

Layout: one big EFFECT knob, four macro knobs, a 12-mode grid and an engine selector. Each of the
six engines has its own glow colour; the colour-coded parts switch with the Engine parameter.
All artwork is original and generated here.
Parameter indices MUST match src/Glaze.cpp.
"""
import json, math, os, sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "skins"); os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, os.path.join(HERE, "..", "src"))

# ---- parameters (src/Glaze.cpp)
OUTPUT, ENGINE, MODE, EFFECT, M1, M2, M3, M4, INPUT, MIX, FLIP, BANK, FOLDER, PRESET, LOADED, MODENAME, L1, L2, L3, L4 = range(20)
ENGINES = ["NEO", "RETRO", "DYNAMO", "FLUXX", "BOOST", "MICRO"]
TAGLINE = ["spread  crush  swirl  shape", "filter  drive  age  ambience", "chop  glitch  pump  repeat",
           "sequenced modulation lab", "risers  impacts  transitions", "subtle finishing touches"]
ACC = [(255, 70, 230), (255, 172, 60), (255, 226, 50), (60, 255, 160), (255, 84, 44), (130, 212, 255)]
ACC2 = [(70, 230, 255), (255, 110, 70), (255, 140, 30), (40, 170, 255), (255, 200, 60), (210, 240, 255)]

def read_modes():
    """Pull the recipe names out of glaze_recipes.h so the grid labels always match the code."""
    src = open(os.path.join(HERE, "..", "src", "glaze_recipes.h")).read()
    import re
    names = re.findall(r'^\s*\{ "([^"]+)", \{"', src, re.M)
    assert len(names) == 72, len(names)
    return [names[e * 12:(e + 1) * 12] for e in range(6)]
MODES = read_modes()

BG = (10, 10, 14); PANEL = (20, 20, 27); LINE = (48, 48, 60); TEXT = (236, 236, 244); DIM = (130, 130, 146)
def hx(rgb, a=255): return "%02x%02x%02x%02x" % (a, rgb[0], rgb[1], rgb[2])
def font(size, bold=True):
    for f in (["/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"] if bold else ["/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"]):
        try: return ImageFont.truetype(f, size)
        except Exception: pass
    return ImageFont.load_default()
SS = 3
def save(img, name): img.save(os.path.join(OUT, name), optimize=True); return name

# ================================================================ artwork
def background(kind):
    W, H = 1280, 628
    img = Image.new("RGBA", (W, H), BG + (255,)); d = ImageDraw.Draw(img, "RGBA")
    # soft vertical sheen + fine grid
    for y in range(H):
        t = y / H
        d.line([(0, y), (W, y)], fill=(255, 255, 255, int(10 * (1 - t) ** 2)))
    for x in range(0, W, 32): d.line([(x, 0), (x, H)], fill=(255, 255, 255, 6))
    for y in range(0, H, 32): d.line([(0, y), (W, y)], fill=(255, 255, 255, 6))
    def panel(box, r=18):
        d.rounded_rectangle(box, radius=r, fill=PANEL + (235,), outline=LINE + (255,), width=2)
        x0, y0, x1, y1 = box
    if kind == "main":
        panel((16, 86, 404, 444)); panel((414, 86, 972, 444)); panel((16, 456, 972, 620)); panel((984, 86, 1266, 620))
        for y in (300,):
            d.line([(996, y), (1254, y)], fill=LINE + (255,), width=2)
    else:
        panel((16, 86, 652, 444)); panel((664, 86, 1266, 444)); panel((16, 456, 972, 620)); panel((984, 456, 1266, 620))
    d.text((24, 640 - 20), "", font=font(10))
    return img

def glow_panel(e, w=388, h=358):
    """Engine-coloured radial glow behind the big knob (shown only for that engine)."""
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    cx, cy = w / 2, h / 2 + 10
    for r in range(180, 0, -6):
        a = int(70 * (1 - r / 180) ** 1.6)
        d.ellipse([cx - r * 1.05, cy - r, cx + r * 1.05, cy + r], fill=ACC[e] + (a,))
    img = img.filter(ImageFilter.GaussianBlur(14))
    d = ImageDraw.Draw(img)
    d.text((16, 10), ENGINES[e], font=font(20), fill=ACC[e] + (255,))
    return img

def knob_bg(size, e=None):
    S = size * SS
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    c = S / 2
    # ticks around a 270 degree arc
    for k in range(31):
        a = math.radians(135 + 270 * k / 30)
        r0, r1 = S * (0.455 if k % 5 else 0.43), S * 0.49
        d.line([(c + math.cos(a) * r0, c + math.sin(a) * r0), (c + math.cos(a) * r1, c + math.sin(a) * r1)], fill=(150, 150, 168, 255), width=max(1, SS * (2 if k % 5 == 0 else 1)))
    # body: dark disc with a soft top highlight
    R = S * 0.36
    body = Image.new("RGBA", (S, S), (0, 0, 0, 0)); bd = ImageDraw.Draw(body)
    bd.ellipse([c - R - S * 0.02, c - R, c + R + S * 0.02, c + R + S * 0.05], fill=(0, 0, 0, 160))
    body = body.filter(ImageFilter.GaussianBlur(S * 0.03)); img.alpha_composite(body)
    for i in range(40):
        t = i / 39
        col = (int(58 - 30 * t), int(58 - 30 * t), int(70 - 34 * t), 255)
        rr = R * (1 - 0.004 * i)
        d.ellipse([c - rr, c - rr, c + rr, c + rr], fill=col)
    d.ellipse([c - R, c - R, c + R, c + R], outline=(90, 90, 108, 255), width=SS * 2)
    return img.resize((size, size), Image.LANCZOS)

def knob_fg(size):
    """Pointer cap, drawn pointing straight up (the MPC rotates it with the value)."""
    S = size * SS
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    c = S / 2; R = S * 0.30
    for i in range(30):
        t = i / 29
        g = int(44 + 40 * (1 - t))
        rr = R * (1 - 0.012 * i)
        d.ellipse([c - rr, c - rr - S * 0.01 * t, c + rr, c + rr - S * 0.01 * t], fill=(g, g, g + 10, 255))
    d.rounded_rectangle([c - S * 0.018, c - R * 0.95, c + S * 0.018, c - R * 0.35], radius=S * 0.018, fill=(245, 245, 255, 255))
    return img.resize((size, size), Image.LANCZOS)

def pill(e, on, w=150, h=52, label=None):
    S = SS
    img = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    box = (3 * S, 3 * S, (w - 3) * S, (h - 3) * S)
    if on:
        gl = Image.new("RGBA", img.size, (0, 0, 0, 0)); gd = ImageDraw.Draw(gl)
        gd.rounded_rectangle(box, radius=h * S / 2, fill=ACC[e] + (200,))
        img.alpha_composite(gl.filter(ImageFilter.GaussianBlur(4 * S)))
        d.rounded_rectangle(box, radius=h * S / 2, fill=ACC[e] + (255,))
        d.rounded_rectangle((box[0] + 4 * S, box[1] + 3 * S, box[2] - 4 * S, box[1] + (h // 2) * S), radius=h * S / 3, fill=(255, 255, 255, 60))
        col = (18, 14, 20, 255)
    else:
        d.rounded_rectangle(box, radius=h * S / 2, fill=(30, 30, 38, 255), outline=(60, 60, 74, 255), width=2 * S)
        col = ACC[e] + (255,) if label else DIM + (255,)
    if label:
        d.text((w * S / 2, h * S / 2), label, font=font(17 * S), fill=col, anchor="mm")
    return img.resize((w, h), Image.LANCZOS)

def mode_btn(e, on, w=176, h=76):
    S = SS
    img = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    box = (4 * S, 4 * S, (w - 4) * S, (h - 4) * S)
    if on:
        gl = Image.new("RGBA", img.size, (0, 0, 0, 0)); gd = ImageDraw.Draw(gl)
        gd.rounded_rectangle(box, radius=14 * S, fill=ACC[e] + (170,))
        img.alpha_composite(gl.filter(ImageFilter.GaussianBlur(5 * S)))
        d.rounded_rectangle(box, radius=14 * S, fill=(40, 34, 46, 255), outline=ACC[e] + (255,), width=3 * S)
        d.rounded_rectangle((box[0] + 10 * S, box[3] - 9 * S, box[2] - 10 * S, box[3] - 5 * S), radius=2 * S, fill=ACC[e] + (255,))
    else:
        d.rounded_rectangle(box, radius=14 * S, fill=(26, 26, 33, 255), outline=(52, 52, 64, 255), width=2 * S)
    return img.resize((w, h), Image.LANCZOS)

def flip_btn(on, w=120, h=44):
    S = SS
    img = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    box = (2 * S, 2 * S, (w - 2) * S, (h - 2) * S)
    d.rounded_rectangle(box, radius=h * S / 2, fill=(235, 235, 245, 255) if on else (30, 30, 38, 255), outline=(80, 80, 96, 255), width=2 * S)
    d.text((w * S / 2, h * S / 2), "FLIP", font=font(16 * S), fill=(20, 20, 26, 255) if on else DIM + (255,), anchor="mm")
    return img.resize((w, h), Image.LANCZOS)

def logo(w=300, h=60):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    txt = Image.new("RGBA", (w, h), (0, 0, 0, 0)); td = ImageDraw.Draw(txt)
    td.text((4, h // 2), "GLAZE", font=font(40), fill=(255, 255, 255, 255), anchor="lm")
    # gradient fill through the text
    grad = Image.new("RGBA", (w, h)); gd = ImageDraw.Draw(grad)
    for x in range(w):
        t = x / w
        c = tuple(int(ACC[0][i] * (1 - t) + ACC2[0][i] * t) for i in range(3))
        gd.line([(x, 0), (x, h)], fill=c + (255,))
    img.paste(grad, (0, 0), txt)
    img.alpha_composite(img.filter(ImageFilter.GaussianBlur(6)))
    d = ImageDraw.Draw(img)
    d.text((172, h // 2 + 8), "by ECHOSCAPE", font=font(12), fill=DIM + (255,), anchor="lm")
    return img

# ================================================================ JSON helpers (ordered, duplicate keys allowed)
class O:
    def __init__(self, *pairs): self.pairs = list(pairs)
def dumps(v, ind=0):
    sp = "  " * ind
    if isinstance(v, O):
        if not v.pairs: return "{}"
        return "{\n" + ",\n".join("%s  %s: %s" % (sp, json.dumps(k), dumps(x, ind + 1)) for k, x in v.pairs) + "\n" + sp + "}"
    if isinstance(v, list):
        if not v: return "[]"
        if all(not isinstance(x, (O, list)) for x in v): return "[" + ", ".join(dumps(x) for x in v) + "]"
        return "[\n" + ",\n".join(sp + "  " + dumps(x, ind + 1) for x in v) + "\n" + sp + "]"
    if isinstance(v, float): return repr(v)
    return json.dumps(v)
def bgd(colour="0", image=""):
    return O(("version", 1), ("focussed", O(("version", 1), ("colour", colour), ("image", image))), ("unfocussed", O(("version", 1), ("colour", colour), ("image", image))))
def bounds(rect, focus="No", show="Show", when="Always", inval=None):
    p = [("version", 2 if inval else 1), ("acceptsHWFocus", focus), ("showWhenDataModelInvalid", show), ("whenVisible", when), ("boundsType", "Absolute"), ("bounds", rect)]
    if inval: p.append(("additionalInvalidatingHandles", inval))
    return O(*p)
def entry(name, typ, data, rect, remap=None, focus="No", show="Show", when="Always", inval=None):
    return O(("version", 2), ("componentData", O(("version", 1), ("name", name), ("type", typ), ("data", data))),
             ("handle remapping", O(("version", 1), ("map", [O(("key", k), ("value", v)) for k, v in (remap or [])]))),
             ("bounds", bounds(rect, focus, show, when, inval)))
def comp(children, actions=None, bg=None, ignore=False):
    return O(("version", 2), ("actions", actions or []), ("backgroundData", bg or bgd()), ("ignoreMousePresses", ignore), ("disableCoarseDataWheel", False), ("componentsData", children))
def action(on, handler, handle="Data", extra=""):
    return O(("version", 1), ("onAction", on), ("handler", handler), ("handleName", handle), ("additionalData", extra))
def tstyle(size, colour, just="left verticallyCentred", fnt="Nexa", style="Bold", case="Original"):
    return O(("version", 1), ("font", O(("version", 1), ("name", fnt), ("style", style), ("height", float(size)))), ("colour", colour), ("justification", just), ("case", case))
def label(kind, size, colour, just="left verticallyCentred", text=None, handle="Data", fnt="Nexa", style="Bold", case="Original"):
    p = [("version", 1), ("textStyle", tstyle(size, colour, just, fnt, style, case)), ("type", kind), ("handleName", handle)]
    if kind == "Text": p.append(("text", text))
    return O(*p)
def image(img): return O(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", img))
def P(i): return "Parameter %d" % i
def eng_only(e): return ["IndexedEnabling/%d/6/%s" % (e, P(ENGINE))]
FOCUS = O(("version", 1), ("backgroundColour", "14ffffff"), ("outlineColour", "ffffffff"), ("backgroundInset", 2.0), ("outlineThickness", 2.0))
STD = lambda ov: [action("Mouse Down", "Q-Link"), action("Double Click", "Show Overlay", "Data", ov), action("Enter Pressed", "Show Overlay", "Data", ov)]

def halo(e, width):
    return O(("version", 1), ("lineWidth", float(width)), ("lineColour", hx(ACC[e])), ("clipColour", hx(ACC2[e])),
             ("style", "Circular"), ("handleName", "Data"), ("arcMin", -0.75), ("arcMax", 0.75))

def knob_comp(size, bgimg, w, h, name_kind="Name", name_size=14, value_size=18, halo_w=5, name_handle=None, layout="below"):
    """RotatingImage knob + six engine-coloured halos + name/value labels."""
    kx = (w - size) // 2 if layout == "below" else 0
    ky = 0 if layout == "below" else (h - size) // 2
    kids = [entry("focus", "Focus", FOCUS, "0 0 %d %d" % (w, h), when="WhenFocussed")]
    for e in range(6):
        kids.append(entry("halo%d" % e, "HaloDisplay", halo(e, halo_w), "%d %d %d %d" % (kx + 2, ky + 2, size - 4, size - 4), inval=eng_only(e)))
    kids.append(entry("knob", "Knob", O(("version", 4), ("knobType", "RotatingImage"), ("foregroundImage", "knob_fg_%d.png" % size),
                                       ("backgroundImage", bgimg), ("imageScale", 1.0), ("dragOrientation", "Vertical"), ("handleName", "Data")),
                      "%d %d %d %d" % (kx, ky, size, size)))
    if layout == "below":
        nh = name_handle or "Data"
        kids.append(entry("name", "Label", label(name_kind, name_size, hx(TEXT, 220), "horizontallyCentred verticallyCentred", handle=nh, case="Upper Case"), "0 %d %d %d" % (size + 2, w, name_size + 6)))
        kids.append(entry("value", "Label", label("Value", value_size, hx(DIM), "horizontallyCentred verticallyCentred", fnt="Titillium Web", style="SemiBold"), "0 %d %d %d" % (size + name_size + 8, w, value_size + 6)))
    else:
        kids.append(entry("name", "Label", label("Name", name_size, hx(TEXT, 220), case="Upper Case"), "%d %d %d %d" % (size + 10, h // 2 - name_size - 4, w - size - 12, name_size + 4)))
        kids.append(entry("value", "Label", label("Value", value_size, hx(DIM), fnt="Titillium Web", style="SemiBold"), "%d %d %d %d" % (size + 10, h // 2 + 1, w - size - 12, value_size + 6)))
    return comp(kids, STD("knob overlay"))

def browse_comp(w, h):
    kids = [entry("focus", "Focus", FOCUS, "0 0 %d %d" % (w, h), when="WhenFocussed"),
            entry("name", "Label", label("Name", 13, hx(DIM), case="Upper Case"), "14 6 %d 18" % (w - 28)),
            entry("val", "Knob", O(("version", 4), ("knobType", "ValueSlider"), ("textStyle", tstyle(24, hx(TEXT), "left verticallyCentred", "Titillium Web", "SemiBold")),
                                  ("dragOrientation", "Vertical"), ("handleName", "Data")), "14 26 %d %d" % (w - 28, h - 30))]
    return comp(kids, STD("knob overlay"))

def overlay_knob():
    data = O(("version", 2), ("version", 1), ("actions", [O(("version", 1), ("onAction", "Focus Lost"), ("handler", "Focus Lost"), ("handleName", "Focus Lost"), ("additionalData", ""))]),
             ("overlayType", "Knob With Header"), ("scaleType", "Linear"), ("polarityType", "Unipolar"), ("showMinusSign", True), ("handleName", "Data"))
    return comp([entry("overlay", "KnobOverlay", data, "0 0 1280 800", focus="Yes")], ignore=True)

def ref(name, cname, rect, prm):
    return entry(name, cname, O(("version", 1), ("handleName", "Data")), rect, remap=[("Data", P(prm))], focus="Yes", show="Hide")

def engine_row(y, x0=24, w=150, gap=8):
    out = []
    for e in range(6):
        out.append(entry("eng%d" % e, "Button", O(("version", 2), ("onImage", "eng_on_%d.png" % e), ("offImage", "eng_off_%d.png" % e), ("buttonId", e),
                                                   ("numButtonsInGroup", 6), ("handleName", P(ENGINE)), ("gestureBehaviour", "Instant")),
                         "%d %d %d 52" % (x0 + e * (w + gap), y, w), focus="Yes"))
    return out

def macro_row(kids, y, x0=40, spacing=236):
    for k in range(4):
        kids.append(ref("m%d" % k, "macroKnob", "%d %d 180 156" % (x0 + k * spacing, y), M1 + k))
        # the macro's mode-specific name (read-only parameter) above the value
        kids.append(entry("mname%d" % k, "Label", label("Value", 15, hx(TEXT, 230), "horizontallyCentred verticallyCentred", handle=P(L1 + k), case="Upper Case"),
                          "%d %d 180 20" % (x0 + k * spacing, y + 112)))

# ================================================================ pages
def main_page():
    kids = [entry("bg", "Image", image("bg_main.png"), "0 0 1280 628")]
    kids.append(entry("logo", "Image", image("logo.png"), "980 14 290 58"))
    kids += engine_row(20)
    for e in range(6):
        kids.append(entry("glow%d" % e, "Image", image("glow_%d.png" % e), "16 86 388 358", inval=eng_only(e)))
    kids.append(entry("modename", "Label", label("Value", 22, hx(TEXT), "horizontallyCentred verticallyCentred", handle=P(MODENAME), case="Upper Case"), "40 124 340 30"))
    kids.append(ref("effect", "bigKnob", "60 156 300 286", EFFECT))
    # 12-mode grid (radio buttons on the Mode parameter) + per-engine captions
    for m in range(12):
        c, r = m % 3, m // 3
        x, y = 428 + c * 180, 98 + r * 86
        for e in range(6):
            kids.append(entry("mb%d_%d" % (e, m), "Button", O(("version", 2), ("onImage", "mode_on_%d.png" % e), ("offImage", "mode_off.png"), ("buttonId", m),
                                                              ("numButtonsInGroup", 12), ("handleName", P(MODE)), ("gestureBehaviour", "Instant")),
                              "%d %d 176 76" % (x, y), focus="Yes", inval=eng_only(e)))
            kids.append(entry("ml%d_%d" % (e, m), "Label", label("Text", 17, hx(TEXT), "horizontallyCentred verticallyCentred", text=MODES[e][m], handle="Invalid", case="Upper Case"),
                              "%d %d 176 70" % (x, y), inval=eng_only(e)))
    macro_row(kids, 462)
    # right column: input / output / mix, flip, preset
    for i, prm in enumerate([INPUT, OUTPUT, MIX]):
        kids.append(ref("io%d" % i, "smallKnob", "%d 100 84 120" % (994 + i * 90), prm))
    kids.append(entry("flip", "Button", O(("version", 2), ("onImage", "flip_on.png"), ("offImage", "flip_off.png"), ("buttonId", 1), ("numButtonsInGroup", 1),
                                           ("handleName", P(FLIP)), ("gestureBehaviour", "Instant")), "1066 234 120 44", focus="Yes"))
    kids.append(entry("ptitle", "Label", label("Text", 13, hx(DIM), text="PRESET", handle="Invalid"), "1000 310 240 18"))
    kids.append(entry("loaded", "Label", label("Value", 17, hx(TEXT), handle=P(LOADED), fnt="Titillium Web", style="SemiBold"), "1000 330 256 40"))
    kids.append(ref("folder", "browseSmall", "992 380 266 110", FOLDER))
    kids.append(ref("preset", "browseSmall", "992 498 266 110", PRESET))
    return comp(kids, bg=bgd(hx(BG)))

def browse_page():
    kids = [entry("bg", "Image", image("bg_browse.png"), "0 0 1280 628")]
    kids.append(entry("logo", "Image", image("logo.png"), "980 14 290 58"))
    kids.append(entry("t", "Label", label("Text", 14, hx(DIM), text="PRESET BANK", handle="Invalid"), "24 2 300 18"))
    for e in range(6):
        kids.append(entry("bank%d" % e, "Button", O(("version", 2), ("onImage", "eng_on_%d.png" % e), ("offImage", "eng_off_%d.png" % e), ("buttonId", e),
                                                   ("numButtonsInGroup", 6), ("handleName", P(BANK)), ("gestureBehaviour", "Instant")),
                         "%d 20 150 52" % (24 + e * 158), focus="Yes"))
    kids.append(ref("folder", "browseBig", "30 100 608 150", FOLDER))
    kids.append(ref("preset", "browseBig", "30 270 608 160", PRESET))
    kids.append(entry("lt", "Label", label("Text", 13, hx(DIM), text="LOADED  (preset  [original mode])", handle="Invalid"), "680 100 560 20"))
    kids.append(entry("loaded", "Label", label("Value", 24, hx(TEXT), handle=P(LOADED), fnt="Titillium Web", style="SemiBold"), "680 124 570 40"))
    kids.append(entry("mt", "Label", label("Text", 13, hx(DIM), text="GLAZE MODE", handle="Invalid"), "680 180 560 20"))
    kids.append(entry("mn", "Label", label("Value", 30, hx(TEXT), handle=P(MODENAME), case="Upper Case"), "680 202 570 44"))
    for e in range(6):
        kids.append(entry("en%d" % e, "Label", label("Text", 22, hx(ACC[e]), text=ENGINES[e] + "  ENGINE", handle="Invalid"), "680 250 570 30", inval=eng_only(e)))
        kids.append(entry("tg%d" % e, "Label", label("Text", 14, hx(DIM), text=TAGLINE[e].upper(), handle="Invalid"), "680 282 570 22", inval=eng_only(e)))
    kids.append(entry("help", "Label", label("Text", 14, hx(DIM), text="Turn or drag Folder / Preset to audition. Copy your FIN-* folders to <drive>/UJAM.", handle="Invalid", fnt="Titillium Web", style="Regular"),
                      "680 392 580 40"))
    macro_row(kids, 462)
    kids.append(ref("effect", "smallKnob", "1000 470 84 120", EFFECT))
    kids.append(entry("flip", "Button", O(("version", 2), ("onImage", "flip_on.png"), ("offImage", "flip_off.png"), ("buttonId", 1), ("numButtonsInGroup", 1),
                                           ("handleName", P(FLIP)), ("gestureBehaviour", "Instant")), "1110 510 120 44", focus="Yes"))
    return comp(kids, bg=bgd(hx(BG)))

def qmap(cols):
    q = {}
    for c in range(4):
        for r in range(4): q[13 + c - 4 * r] = cols[c][r]
    return O(*[("Q-Link %d" % n, q[n]) for n in range(1, 17)])

def main():
    save(background("main").convert("RGB"), "bg_main.png")
    save(background("browse").convert("RGB"), "bg_browse.png")
    for e in range(6):
        save(glow_panel(e), "glow_%d.png" % e)
        save(pill(e, True, label=ENGINES[e]), "eng_on_%d.png" % e)
        save(pill(e, False, label=ENGINES[e]), "eng_off_%d.png" % e)
        save(mode_btn(e, True), "mode_on_%d.png" % e)
    save(mode_btn(0, False), "mode_off.png")
    for sz in (240, 110, 64):
        save(knob_bg(sz), "knob_bg_%d.png" % sz); save(knob_fg(sz), "knob_fg_%d.png" % sz)
    save(flip_btn(True), "flip_on.png"); save(flip_btn(False), "flip_off.png")
    save(logo(), "logo.png")

    defs = [
        ("knob overlay", overlay_knob()),
        ("bigKnob", knob_comp(240, "knob_bg_240.png", 300, 290, name_size=16, value_size=24, halo_w=9)),
        ("macroKnob", knob_comp(110, "knob_bg_110.png", 180, 156, name_kind="Text", name_size=1, value_size=18, halo_w=6, name_handle="Invalid")),
        ("smallKnob", knob_comp(64, "knob_bg_64.png", 84, 120, name_size=12, value_size=14, halo_w=4)),
        ("browseSmall", browse_comp(266, 110)),
        ("browseBig", browse_comp(608, 150)),
    ]
    # the macro knob shows its mode-specific name from a separate label, so drop its own (empty) name label
    mk = defs[2][1]
    mk.pairs[-1] = ("componentsData", [c for c in dict(mk.pairs)["componentsData"] if dict(dict(c.pairs)["componentData"].pairs)["name"] != "name"])
    # move the macro value label below the name
    for c in dict(mk.pairs)["componentsData"]:
        cd = dict(dict(c.pairs)["componentData"].pairs)
        if cd["name"] == "value":
            for i, (k, v) in enumerate(c.pairs):
                if k == "bounds": c.pairs[i] = ("bounds", bounds("0 130 180 24"))

    tabs = [O(("version", 1), ("tabName", "GLAZE"), ("fnKeyIndex", 0), ("fnKeySubIndex", 0), ("componentDefinition", main_page()),
              ("qlinkBoundsData", ["12 82 396 366", "32 454 904 172", "988 92 274 190", "988 374 274 240"])),
            O(("version", 1), ("tabName", "PRESETS"), ("fnKeyIndex", 1), ("fnKeySubIndex", 0), ("componentDefinition", browse_page()),
              ("qlinkBoundsData", ["22 94 622 342", "32 454 904 172", "992 462 246 136", "672 94 590 342"]))]
    repl = [O(("key", P(ENGINE)), ("value", ENGINES)), O(("key", P(BANK)), ("value", ENGINES)), O(("key", P(FLIP)), ("value", ["Off", "On"]))]
    tui = O(("pageData", O(("version", 1),
        ("componentDefinitions", O(("version", 2), ("importFiles", []), ("localComponentDefinitions", [O(("key", k), ("value", v)) for k, v in defs]))),
        ("replacementStrings", repl), ("info", O(("version", 1), ("type", "CompleteDescription"))), ("tabs", tabs))))
    open(os.path.join(OUT, "TUI.json"), "w").write(dumps(tui) + "\n")

    maps = [O(("Tab", 1), ("SubTab", 1), ("Bank Direction", "Column"),
              ("Q-Links", qmap([[EFFECT, MODE, ENGINE, FLIP], [M1, M2, M3, M4], [INPUT, OUTPUT, MIX, -1], [BANK, FOLDER, PRESET, -1]]))),
            O(("Tab", 2), ("SubTab", 1), ("Bank Direction", "Column"),
              ("Q-Links", qmap([[BANK, FOLDER, PRESET, EFFECT], [M1, M2, M3, M4], [INPUT, OUTPUT, MIX, FLIP], [ENGINE, MODE, -1, -1]])))]
    prog = [EFFECT, MODE, ENGINE, FLIP, M1, M2, M3, M4, INPUT, OUTPUT, MIX, BANK, FOLDER, PRESET, -1, -1]
    ql = O(("version", 4), ("info", O(("version", 1), ("type", "CompleteDescription"))),
           ("Screen Mode Q-Links", O(("version", 4), ("map", maps))),
           ("Program Mode Q-Links", O(*[("Q-Link %d" % (n + 1), prog[n]) for n in range(16)])))
    open(os.path.join(OUT, "Q-Links.json"), "w").write(dumps(ql) + "\n")
    print("skin written to", os.path.normpath(OUT))

if __name__ == "__main__":
    main()
