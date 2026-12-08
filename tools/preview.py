"""Rough mock-up of Glaze's pages for engine E (python3 preview.py [engine])."""
import os, sys, math, random
sys.path.insert(0, os.path.dirname(__file__))
import make_skin as M
from PIL import Image, ImageDraw
SK = M.OUT
ENG = int(sys.argv[1]) if len(sys.argv) > 1 else 0
def get(o, k):
    for kk, v in o.pairs:
        if kk == k: return v
def visible(e):
    b = get(e, "bounds"); inv = get(b, "additionalInvalidatingHandles") or []
    for h in inv:
        if h.startswith("IndexedEnabling/"):
            i = int(h.split("/")[1])
            if i != ENG: return False
    return get(b, "whenVisible") != "WhenFocussed"
rnd = random.Random(3)
def draw(img, comp, ox, oy, defs):
    for e in get(comp, "componentsData"):
        if not visible(e): continue
        cd = get(e, "componentData"); typ = get(cd, "type"); data = get(cd, "data")
        x, y, w, h = [float(v) for v in get(get(e, "bounds"), "bounds").split()]
        X, Y = int(ox + x), int(oy + y)
        d = ImageDraw.Draw(img)
        if typ in defs: draw(img, defs[typ], X, Y, defs); continue
        if typ == "Image":
            im = Image.open(os.path.join(SK, get(data, "image"))).convert("RGBA").resize((int(w), int(h)))
            img.alpha_composite(im, (X, Y))
        elif typ == "Button":
            hn = get(data, "handleName"); bid = get(data, "buttonId")
            on = (bid == ENG) if "Parameter 1" == hn or "Parameter 11" == hn else (bid == 2 if hn == "Parameter 2" else False)
            im = Image.open(os.path.join(SK, get(data, "onImage" if on else "offImage"))).convert("RGBA")
            img.alpha_composite(im, (int(X + (w - im.size[0]) / 2), int(Y + (h - im.size[1]) / 2)))
        elif typ == "HaloDisplay":
            v = rnd.uniform(0.3, 0.9); a0 = -135; a1 = -135 + 270 * v
            col = get(data, "lineColour"); c = (int(col[2:4], 16), int(col[4:6], 16), int(col[6:], 16))
            d.arc([X, Y, X + w, Y + h], a0 - 90 + 90 - 90 + 90 - 135 + 135 - 90, a1 - 90, fill=c, width=int(get(data, "lineWidth")))
            halo_v[0] = v
        elif typ == "Knob" and get(data, "knobType") == "RotatingImage":
            bg = Image.open(os.path.join(SK, get(data, "backgroundImage"))).convert("RGBA"); img.alpha_composite(bg, (X, Y))
            fg = Image.open(os.path.join(SK, get(data, "foregroundImage"))).convert("RGBA").rotate(-(-135 + 270 * halo_v[0]), resample=Image.BICUBIC)
            img.alpha_composite(fg, (X, Y))
        elif typ == "Knob":
            ts = get(data, "textStyle"); f = get(ts, "font")
            d.text((X, Y + h / 2), "02 Crush" if w < 400 else "Cheap Chip", font=M.font(int(get(f, "height") * 0.8)), fill=(236, 236, 244), anchor="lm")
        elif typ == "Label":
            ts = get(data, "textStyle"); f = get(ts, "font"); kind = get(data, "type"); col = get(ts, "colour")
            hn = get(data, "handleName")
            txt = get(data, "text") if kind == "Text" else {"Parameter 15": "Bit Melt", "Parameter 14": "Cheap Chip  [Cheap Chip]"}.get(hn, "MACRO" if kind == "Name" else "62 %")
            if hn in ("Parameter 16", "Parameter 17", "Parameter 18", "Parameter 19"): txt = ["Bits", "Rate", "Filter", "Wet"][int(hn.split()[1]) - 16]
            if get(ts, "case") == "Upper Case": txt = txt.upper()
            just = get(ts, "justification"); fnt = M.font(max(8, int(get(f, "height") * 0.78)))
            c = (int(col[2:4], 16), int(col[4:6], 16), int(col[6:], 16), int(col[:2], 16))
            if "horizontallyCentred" in just: d.text((X + w / 2, Y + h / 2), txt, font=fnt, fill=c, anchor="mm")
            else: d.text((X, Y + h / 2), txt, font=fnt, fill=c, anchor="lm")
halo_v = [0.5]
M.main()
defs = {"bigKnob": M.knob_comp(240, "knob_bg_240.png", 300, 290, name_size=16, value_size=24, halo_w=9),
        "macroKnob": M.knob_comp(110, "knob_bg_110.png", 180, 160, name_kind="Name", name_size=1, value_size=18, halo_w=6),
        "smallKnob": M.knob_comp(64, "knob_bg_64.png", 84, 120, name_size=12, value_size=14, halo_w=4),
        "browseSmall": M.browse_comp(266, 110), "browseBig": M.browse_comp(608, 150)}
mk = defs["macroKnob"]; mk.pairs[-1] = ("componentsData", [c for c in get(mk, "componentsData") if get(get(c, "componentData"), "name") not in ("name",)])
for c in get(mk, "componentsData"):
    if get(get(c, "componentData"), "name") == "value":
        for i, (k, v) in enumerate(c.pairs):
            if k == "bounds": c.pairs[i] = ("bounds", M.bounds("0 134 180 24"))
for name, page in [("main", M.main_page()), ("browse", M.browse_page())]:
    img = Image.new("RGBA", (1280, 628), (0, 0, 0, 255)); draw(img, page, 0, 0, defs)
    img.convert("RGB").save("/tmp/glaze_%s_%d.png" % (name, ENG))
