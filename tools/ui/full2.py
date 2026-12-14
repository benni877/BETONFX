"""BETONFX redesign, iteration 2 (layout B, variant 2).
Changes: no riveted cards (one console, engraved bays), sharp powder-coat + concrete, paper system
(dial plates, tags, numbered headers), unpaged steps, realistic tape deck, visualizers for every module,
all features of the current build. Usage: python3 full2.py <steps 16|32> <out.png>"""
import sys, math
sys.path.insert(0, "/tmp/claude-0/sf")
import betonlib as L
from betonlib import (S, W, H, V, RED, AMBER, OSW, VT, c8, smooth_noise, arr_to_rgba, ss_mask, shadow, glow, text,
                      sphere_shade, pictogram, crt, scope_screen,
                      poster, film, SLICES, PITCH, REV, REP, MUTE, PLAY)
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

# raised objects, recorded for the sun pass (1x coordinates)
SUN = os.environ.get("SUN", "1") == "1" if "os" in dir() else True
OBJ = []      # (kind, x, y, w, h, height)
import betonlib as _B
_ck, _sk, _st, _rk, _lp = _B.chicken_knob, _B.small_knob, _B.step_key, _B.rocker, _B.lamp
import os
LIGHT = os.environ.get("LIGHT") == "1"
def chicken_knob(cx, cy, r, v):
    OBJ.append(("knob", cx, cy, r * 0.95, r * 0.95, 1.0))
    if DYN: return
    if LIGHT: lit_knob(cx, cy, r, v, "chicken")
    else: _ck(cx, cy, r, v)
def small_knob(cx, cy, r, v):
    OBJ.append(("knob", cx, cy, r, r, 0.8))
    if DYN: return
    if LIGHT: lit_knob(cx, cy, r, v, "round")
    else: _sk(cx, cy, r, v)

def lit_knob(cx, cy, r, value, kind):
    jr = _jit(cx, cy, r) if REAL else None
    if REAL: value = value + jr.uniform(-0.006, 0.006)
    """Bakelite knob shaded from a height field under the one soft light: broad mirror image of the light on the rounded
    edges, contact shadow plus a short soft shadow. Rendered at 2x the render scale, then reduced for clean edges."""
    from betonlib import LIGHT_DIR, softbox
    SS = 2
    ext = r * 1.2
    n = int(2 * ext * S * SS)
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    u = (xx - n / 2) / (S * SS) / r; v = (yy - n / 2) / (S * SS) / r          # in knob radii
    d = np.sqrt(u * u + v * v)
    ang = math.radians(-135 + 270 * value)
    ca, sa = math.cos(-ang), math.sin(-ang)
    ru, rv = u * ca - v * sa, u * sa + v * ca
    along = -rv
    th = np.arctan2(v, u)
    def fluted_body(NF, R0, H, e0, depth):
        """Round bakelite body with NF flutes on the side: scalloped outline, grooves, rounded top edge."""
        fl = 0.5 + 0.5 * np.cos(NF * (th - ang))                    # 1 on a rib, 0 in a groove; turns with the knob
        Rout = R0 * (1 - 0.055 * (1 - fl))
        rr = d / Rout
        side = np.clip((rr - e0) / (1 - e0), 0, 1)
        h = np.where(rr < 1, H * np.sqrt(np.clip(1 - side ** 2, 0, 1)) + 0.05 * (1 - d * d), 0)
        h = h - depth * (1 - fl) * np.clip((rr - 0.5) / 0.5, 0, 1) * (rr < 1)
        return np.maximum(h, 0), rr < 1, fl, side
    if kind == "chicken":
        hs, cov_s, fl, side = fluted_body(14, 0.82, 0.24, 0.62, 0.05)
        halfw = np.interp(along, [-0.45, 0, 1.05], [0.30, 0.24, 0.10])
        inside = (np.abs(ru) <= halfw) & (along >= -0.45) & (along <= 1.05)
        across = np.clip(ru / np.maximum(halfw, 1e-3), -1, 1)
        endf = np.clip(np.minimum(along + 0.45, 1.05 - along) / 0.14, 0, 1)
        hh = np.where(inside, 0.28 + 0.62 * np.sqrt(np.clip(1 - across ** 2, 0, 1)) * np.sqrt(endf), 0)
        hgt = np.maximum(hs, hh)
        cover = cov_s | inside
        inlay = inside & (np.abs(ru) < 0.045) & (along > 0.25) & (along < 0.98)
    else:
        hgt, cover, fl, side = fluted_body(10, 1.0, 0.55, 0.66, 0.09)
        inside = np.zeros_like(cover)
        inlay = (np.abs(ru) < 0.085) & (along > 0.18) & (along < 0.70)
    gy, gx = np.gradient(hgt * r * S * SS)
    nz = 1 / np.sqrt(1 + gx * gx + gy * gy)
    nx_, ny_ = -gx * nz, -gy * nz
    diff = np.clip(nx_ * LIGHT_DIR[0] + ny_ * LIGHT_DIR[1] + nz * LIGHT_DIR[2], 0, 1)
    rx, ry, rz = 2 * nz * nx_, 2 * nz * ny_, 2 * nz * nz - 1
    spec_broad = softbox(rx, ry, rz, 0.55, 0.40)                       # the whole window
    spec_core = softbox(rx, ry, rz, 0.20, 0.13)                        # its bright middle
    env = np.clip(-ry, 0, 1) * 0.12                                    # ceiling brighter than the floor
    fres = (1 - nz) ** 3
    ao = 1 - 0.30 * (1 - fl) * side                                    # grooves catch less light
    if kind == "chicken":                                              # occlusion where the head meets the skirt
        hm = Image.fromarray((inside * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.09 * r * S * SS))
        ao = ao * (1 - 0.55 * (np.asarray(hm, np.float32) / 255) * (~inside))
    alb = np.where(inlay, 0.86, 0.075)
    gv = jr.uniform(0.82, 1.15) if REAL else 1.0
    lum = (alb * (0.26 + 1.0 * diff) + (spec_broad * 0.45 + spec_core * 0.75) * gv + env + fres * 0.14) * ao
    col = np.dstack([lum * np.where(inlay, 1.0, 1.06), lum * np.where(inlay, 0.97, 1.0), lum * np.where(inlay, 0.88, 0.94)])
    img = arr_to_rgba(col, cover.astype(np.float32))
    img = img.resize((n // SS, n // SS), Image.LANCZOS)
    X, Y = int((cx - ext) * S), int((cy - ext) * S)
    m = img.getchannel("A")
    _B.shadow(X, Y, m, (0.6, 1.0), 0.9, 0.85)           # contact
    _B.shadow(X, Y, m, (3.0, 4.2), 3.6, 0.65)           # short soft shadow away from the light
    if REAL:                                             # seen slightly from above: the side wall below the top face
        side = Image.new("RGBA", img.size, (40, 36, 32, 255)); side.putalpha(m)
        for k in range(1, int((3.4 if kind == "chicken" else 2.6) * S) + 1):
            L.canvas.alpha_composite(side, (X, Y + k))
    L.canvas.alpha_composite(img, (X, Y))
KEYS_ON = []
MODE = os.environ.get("MODE", "")          # "", static, lit, black, white
DYN = MODE != ""
EXP = {"knobs": [], "keys": [], "rockers": [], "lamps": [], "texts": [], "counters": [], "crts": [], "vus": [], "windows": [], "rail": None}
EXPDIR = os.environ.get("EXPDIR", "/tmp/claude-0/sf/export")
DYN_TEXT = {}                                # tag text -> id (printed by the plugin, not baked)
DYN_HDR = {"MELODIC  -  SIGNAL MINOR": "preset"}
REAL = os.environ.get("REAL") == "1"
def _jit(*k):
    return np.random.default_rng(abs(hash(tuple(round(v, 1) for v in k))) % (2 ** 32))
def _side(x, y, w, h, col, depth):
    d = D()
    for k in range(1, int(depth * S) + 1):
        d.rectangle([x * S, y * S + k, (x + w) * S, (y + h) * S + k], fill=col)
def step_key(x, y, w, h, colour, on):
    if DYN: on = (MODE == "lit")
    if REAL:
        j = _jit(x, y, w)
        x += j.uniform(-0.3, 0.3); y += j.uniform(-0.5, 0.5)
        colour = tuple(min(1, c * j.uniform(0.96, 1.04)) for c in colour)
        sc = tuple(int(c * 255 * (0.30 if on else 0.0)) + 14 for c in colour) + (255,)
        _side(x, y, w, h, sc, 2.6)
    OBJ.append(("key", x, y, w, h, 0.45)); KEYS_ON.append((x, y, w, h, bool(on))); _st(x, y, w, h, colour, on)
def rocker(x, y, on, label, sub=None):
    if DYN: on = (MODE == "lit")
    if REAL: _side(x, y, 26, 40, (30, 30, 30, 255), 2.4)
    OBJ.append(("key", x, y, 26, 40, 0.6)); _rk(x, y, on, label, sub)
def lamp(cx, cy, r, colour, on, id=None):
    if DYN:
        on = (MODE == "lit"); EXP["lamps"].append({"id": id, "x": cx - r - 6, "y": cy - r - 6, "w": 2 * r + 12, "h": 2 * r + 12})
    _lp(cx, cy, r, colour, on)
NSTEPS = int(sys.argv[1]) if len(sys.argv) > 1 else 16
OUT = sys.argv[2] if len(sys.argv) > 2 else "/tmp/claude-0/sf/full2.png"
CREAM = (226, 218, 196, 255); INK = (24, 22, 20, 245); LIGHT = (232, 226, 210, 255)
STOPS = {13}
import os
import materials as MAT
SURF = os.environ.get("SURF", "")
BGK = os.environ.get("BG", "")
PSTYLE = os.environ.get("PSTYLE", "P0")
if PSTYLE == "P7":
    INK = (232, 224, 205, 255)
P = V["phosphor"]; P8 = tuple(int(c * 255) for c in P)

def D(): return ImageDraw.Draw(L.canvas)
def put(img, x, y): L.canvas.alpha_composite(img, (int(round(x * S)), int(round(y * S))))

# ------------------------------------------------------------------ materials (full resolution)
def concrete(w, h, seed=1, base=0.58):
    r = np.random.default_rng(seed)
    n = smooth_noise(w, h, 160 * S, seed) * 0.45 + smooth_noise(w, h, 30 * S, seed + 1) * 0.25 + smooth_noise(w, h, 6, seed + 2) * 0.15
    px = r.normal(0, 1, (h, w)).astype(np.float32)
    v = base + (n - 0.42) * 0.16 + px * 0.022
    # aggregate: sharp light/dark specks at pixel scale
    sp = r.random((h, w))
    v += np.where(sp > 0.9985, 0.10, 0) - np.where(sp < 0.0015, 0.12, 0)
    img = arr_to_rgba(np.dstack([v, v * 0.985, v * 0.95]))
    d = ImageDraw.Draw(img)
    for _ in range(int(w * h / (700 * S * S))):            # pores with a lit lower rim
        x, y = r.random() * w, r.random() * h
        rad = (0.5 + r.random() ** 3 * 3.0) * S
        d.ellipse([x - rad, y - rad + 0.6 * S, x + rad, y + rad + 0.6 * S], fill=(190, 186, 178, 120))
        d.ellipse([x - rad, y - rad, x + rad, y + rad], fill=(52, 50, 47, 220))
    return img

def powder(w, h, colour, seed):
    """Smooth powder-coated steel: pixel-sharp fine grain, faint orange peel, broad metallic sheen. No line texture."""
    r = np.random.default_rng(seed)
    peel = smooth_noise(w, h, 3, seed)
    gy, gx = np.gradient(peel)
    shade = 1.0 + (-gx - gy) * 0.9
    grain = r.normal(0, 1, (h, w)).astype(np.float32) * 0.018
    mott = (smooth_noise(w, h, 180 * S, seed + 5) - 0.5) * 0.06
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = xx / w, yy / h
    sheen = 0.07 * np.exp(-((u * 0.8 - v + 0.15) / 0.28) ** 2)
    vert = (1.05 - v * 0.10)
    lum = shade * vert + grain + mott + sheen
    return np.dstack([lum * c for c in colour])

def console(x, y, w, h, colour, seed, bays=()):
    """One continuous panel with a rolled edge, engraved bay grooves at the given x positions."""
    X, Y, Wp, Hp = int(x * S), int(y * S), int(w * S), int(h * S)
    m = ss_mask(Wp, Hp, lambda d, ss: d.rounded_rectangle([0, 0, Wp * ss - 1, Hp * ss - 1], radius=6 * S * ss, fill=255))
    shadow(X, Y, m, (3, 6), 9, 0.7)
    arr = MAT.surface(SURF, Wp, Hp, colour, seed) if SURF else powder(Wp, Hp, colour, seed)
    b = int(2.5 * S)
    arr[:b] *= 1.28; arr[:, :b] *= 1.15; arr[-b:] *= 0.55; arr[:, -b:] *= 0.65
    img = arr_to_rgba(arr, np.asarray(m, np.float32) / 255)
    d = ImageDraw.Draw(img)
    for bx in bays:
        gx = (bx - x) * S
        d.line([gx - S, 8 * S, gx - S, Hp - 8 * S], fill=(8, 8, 8, 230), width=int(2.2 * S))
        d.line([gx + 1.2 * S, 8 * S, gx + 1.2 * S, Hp - 8 * S], fill=(255, 255, 255, 60), width=S)
    L.canvas.alpha_composite(img, (X, Y))
    D().rounded_rectangle([X, Y, X + Wp - 1, Y + Hp - 1], radius=6 * S, outline=(8, 8, 8, 255), width=int(1.6 * S))

def paper_img(w, h, seed=0, mask=None):
    n = smooth_noise(int(w * S), int(h * S), 3, seed) * 0.5 + smooth_noise(int(w * S), int(h * S), 40 * S, seed + 1) * 0.5
    fib = np.random.default_rng(seed).normal(0, 1, (int(h * S), int(w * S))).astype(np.float32) * 0.018
    v = 0.95 + (n - 0.5) * 0.07 + fib
    hh, ww = v.shape
    yy, xx = np.mgrid[0:hh, 0:ww].astype(np.float32)
    if PSTYLE == "P3":     # aged, glued: yellowed rim, glue spots
        e = np.minimum(np.minimum(xx, ww - xx), np.minimum(yy, hh - yy)) / (5 * S)
        v *= 0.86 + 0.14 * np.clip(e, 0, 1)
        v -= (smooth_noise(ww, hh, 9 * S, seed + 4) > 0.78) * 0.04
        arr = np.dstack([v * 0.90, v * 0.83, v * 0.66])
    elif PSTYLE == "P5":   # screen print straight onto the metal: ink thinned by the surface texture
        tex = smooth_noise(ww, hh, 2, seed + 5)
        v = 0.88 + (tex - 0.5) * 0.12 + fib * 0.5
        arr = np.dstack([v * 0.90, v * 0.86, v * 0.74])
    elif PSTYLE == "P6":   # vitreous enamel: smooth, glossy
        v = 0.96 + (n - 0.5) * 0.015
        arr = np.dstack([v * 0.93, v * 0.90, v * 0.80])
        arr += (0.12 * np.exp(-((xx / ww * 0.5 - yy / hh + 0.25) / 0.12) ** 2))[..., None]
    elif PSTYLE == "P7":   # black traffolyte
        v = 0.10 + (n - 0.5) * 0.02
        arr = np.dstack([v, v, v * 1.05])
        arr += (0.10 * np.exp(-((xx / ww * 0.5 - yy / hh + 0.25) / 0.15) ** 2))[..., None]
    else:
        edge = np.ones_like(v); e = int(2 * S)
        edge[:e] *= 0.93; edge[-e:] *= 0.9; edge[:, :e] *= 0.93; edge[:, -e:] *= 0.93
        v *= edge
        arr = np.dstack([v * 0.90, v * 0.86, v * 0.76])
    if PSTYLE == "P4":     # lacquered onto the panel: picks up the panel light and a gloss streak
        arr *= (1.04 - yy / hh * 0.10)[..., None]
        arr += (0.10 * np.exp(-((xx / ww * 0.35 - yy / hh + 0.35) / 0.09) ** 2))[..., None]
    a = None if mask is None else np.asarray(mask, np.float32) / 255
    if PSTYLE == "P5":
        wear = smooth_noise(ww, hh, 2, seed + 8) > 0.86
        a = (np.ones((hh, ww), np.float32) if a is None else a) * np.where(wear, 0.35, 0.97)
    return arr_to_rgba(arr, a)

def frame_around(x, y, w, h, mask=None, kind="metal", pad=3.0):
    """Metal frame (P2, P8) or recess pocket (P1) around a paper element."""
    X, Y = int((x - pad) * S), int((y - pad) * S)
    Wp, Hp = int((w + 2 * pad) * S), int((h + 2 * pad) * S)
    if mask is None:
        m = ss_mask(Wp, Hp, lambda d, ss: d.rounded_rectangle([0, 0, Wp * ss - 1, Hp * ss - 1], radius=2 * S * ss, fill=255))
    else:
        m = ss_mask(Wp, Hp, lambda d, ss: d.ellipse([0, 0, Wp * ss - 1, Hp * ss - 1], fill=255))
    shadow(X, Y, m, (1.5, 2.5), 2.5, 0.7)
    yy, xx = np.mgrid[0:Hp, 0:Wp].astype(np.float32)
    if kind == "brass":
        lum = 0.55 + 0.35 * (1 - yy / Hp) - 0.1 * (xx / Wp)
        arr = np.dstack([lum * 0.95, lum * 0.78, lum * 0.45])
    else:
        lum = 0.5 + 0.4 * np.cos((xx / Wp * 1.2 + yy / Hp) * 3.0) ** 2 * 0.6 + 0.2 * (1 - yy / Hp)
        arr = np.dstack([lum * 0.95, lum * 0.96, lum])
    L.canvas.alpha_composite(arr_to_rgba(arr, np.asarray(m, np.float32) / 255), (X, Y))
    D().rounded_rectangle([X, Y, X + Wp - 1, Y + Hp - 1], radius=2 * S, outline=(15, 15, 15, 255), width=S) if mask is None else \
        D().ellipse([X, Y, X + Wp - 1, Y + Hp - 1], outline=(15, 15, 15, 255), width=S)

def pocket(x, y, w, h, mask=None):
    """Shallow milled recess: dark lip top-left, lit lip bottom-right, paper sits flush inside."""
    pad = 2.0
    X, Y = (x - pad) * S, (y - pad) * S
    X2, Y2 = (x + w + pad) * S, (y + h + pad) * S
    d = D()
    if mask is None:
        d.rectangle([X, Y, X2, Y2], fill=POCKET)
        d.line([X, Y2, X2, Y2], fill=LIP, width=S); d.line([X2, Y, X2, Y2], fill=LIP, width=S)
    else:
        d.ellipse([X, Y, X2, Y2], fill=POCKET)
        d.arc([X, Y, X2, Y2], 0, 180, fill=LIP, width=S)

def inner_shadow(x, y, w, h, mask=None, depth=3.0, alpha=0.55):
    Wp, Hp = int(w * S), int(h * S)
    m = Image.new("L", (Wp, Hp), 255) if mask is None else mask
    inv = Image.new("L", (Wp + 40 * S, Hp + 40 * S), 255)
    hole = Image.new("L", inv.size, 0); hole.paste(m, (20 * S, 20 * S))
    inv.paste(0, (0, 0), hole)
    inv = inv.filter(ImageFilter.GaussianBlur(depth * S))
    sh = inv.crop((20 * S - int(depth * S * 0.6), 20 * S - int(depth * S * 0.9), 20 * S - int(depth * S * 0.6) + Wp, 20 * S - int(depth * S * 0.9) + Hp))
    a = np.asarray(sh, np.float32) / 255 * (np.asarray(m, np.float32) / 255) * alpha
    L.canvas.alpha_composite(arr_to_rgba(np.zeros((Hp, Wp, 3), np.float32), a), (int(x * S), int(y * S)))

def glass_over(x, y, w, h):
    Wp, Hp = int(w * S), int(h * S)
    yy, xx = np.mgrid[0:Hp, 0:Wp].astype(np.float32)
    u, v = xx / Wp, yy / Hp
    a = 0.30 * np.exp(-((u * 0.4 - v + 0.55) / 0.10) ** 2) + 0.12 * np.exp(-((u * 0.4 - v + 0.2) / 0.05) ** 2) + 0.05
    L.canvas.alpha_composite(arr_to_rgba(np.ones((Hp, Wp, 3), np.float32), a), (int(x * S), int(y * S)))

def lifted_corner(x, y, w, h):
    """Bottom-right corner peeling off the panel."""
    c = min(10, h * 0.45)
    d = D()
    X2, Y2 = (x + w) * S, (y + h) * S
    d.polygon([(X2 - c * S, Y2), (X2, Y2 - c * S), (X2, Y2)], fill=(0, 0, 0, 0))
    lay = Image.new("RGBA", L.canvas.size, (0, 0, 0, 0)); ld = ImageDraw.Draw(lay)
    ld.polygon([(X2 - c * S + 2 * S, Y2 + 2 * S), (X2 + 2 * S, Y2 - c * S + 2 * S), (X2 + 1 * S, Y2 + 1 * S)], fill=(0, 0, 0, 150))
    L.canvas.alpha_composite(lay.filter(ImageFilter.GaussianBlur(2 * S)))
    d.polygon([(X2 - c * S, Y2), (X2, Y2 - c * S), (X2 - c * S * 0.85, Y2 - c * S * 0.85)], fill=(200, 188, 160, 255))
    d.line([(X2 - c * S, Y2), (X2, Y2 - c * S)], fill=(120, 110, 90, 255), width=S)

PAPER_BOXES = []
ALL_PAPER = []
POCKETS = []
POCKET = (50, 55, 50, 255)
LIP = (150, 158, 148, 255)
def paper(x, y, w, h, seed=0, mask=None):
    st = PSTYLE
    if st in ("P2", "P8"):
        frame_around(x, y, w, h, mask, "brass" if st == "P8" else "metal", 2.5 if st == "P2" else 3.5)
    elif st == "P1":
        pocket(x, y, w, h, mask)
    img = paper_img(w, h, seed, mask)
    if st in ("P0", "P3"):
        shadow(int(x * S), int(y * S), img.getchannel("A"), (0.8, 1.5), 1.5, 0.55)
    elif st == "P4":
        shadow(int(x * S), int(y * S), img.getchannel("A"), (0.3, 0.6), 0.8, 0.35)
    elif st == "P6":
        shadow(int(x * S), int(y * S), img.getchannel("A"), (1.5, 2.8), 2.5, 0.7)
    elif st == "P7":
        shadow(int(x * S), int(y * S), img.getchannel("A"), (1.0, 2.0), 1.8, 0.7)
    put(img, x, y)
    if st == "P1":
        inner_shadow(x, y, w, h, mask, 2.5, 0.6)
    if st == "P6" or st == "P7":
        d = D()
        if mask is None:
            d.rectangle([x * S, y * S, (x + w) * S - 1, (y + h) * S - 1], outline=(255, 255, 255, 70), width=S)
    if st == "P3" and mask is None and w > 60:
        lifted_corner(x, y, w, h)
    PAPER_BOXES.append((x, y, w, h, mask)); ALL_PAPER.append((x, y, w, h, mask is not None))

def paper_finish():
    """Glass covers (P2) go on after the print."""
    if PSTYLE == "P2":
        for (x, y, w, h, mask) in PAPER_BOXES:
            if mask is None: glass_over(x, y, w, h)
    PAPER_BOXES.clear()

def _rotated(draw, cx, cy, deg):
    save = L.canvas
    L.canvas = Image.new("RGBA", save.size, (0, 0, 0, 0))
    try:
        draw()
    finally:
        lay, L.canvas = L.canvas, save
    bb = lay.getbbox()
    if not bb: return
    crop = lay.crop(bb)
    rot = crop.rotate(deg, resample=Image.BICUBIC, expand=True)
    ox = bb[0] - (rot.width - crop.width) // 2; oy = bb[1] - (rot.height - crop.height) // 2
    L.canvas.alpha_composite(rot, (max(0, ox), max(0, oy)))

def tag(cx, y, s, size=8.5, num=None, w=None):
    if REAL:
        j = _jit(cx, y)
        return _rotated(lambda: _tag(cx, y, s, size, num, w), cx, y, j.choice([-1, 1]) * j.uniform(0.35, 0.9))
    return _tag(cx, y, s, size, num, w)

def _tag(cx, y, s, size=8.5, num=None, w=None):
    """Small paper tag with black print; optional red number block."""
    d = D()
    tw = d.textlength(s, font=OSW(size)) / S + len(s) * 0.8 + 10
    nb = 0
    if num:
        nb = d.textlength(num, font=OSW(size)) / S + 8
    w = w or tw + nb
    x = cx - w / 2
    paper(x, y, w, size + 6, seed=int(cx * 7 + y) % 97)
    d = D()
    did = DYN_TEXT.get(s) if DYN else None
    if did:
        EXP["texts"].append({"id": did, "x": x + nb, "y": y, "w": w - nb, "h": size + 6, "size": size, "align": "c", "spacing": 0.8})
        s = ""
    if num:
        d.rectangle([x * S, y * S, (x + nb) * S, (y + size + 6) * S], fill=c8(RED))
        text(d, ((x + nb / 2) * S, (y + (size + 6) / 2) * S), num, OSW(size), CREAM, "mm")
    text(d, ((x + nb + (w - nb) / 2) * S, (y + (size + 6) / 2) * S), s, OSW(size), INK, "mm", 0.8)
    paper_finish()

def header(x, y, w, num, name, kind=None, size=19, h=34):
    if REAL:
        j = _jit(x, y, w)
        return _rotated(lambda: _header(x, y, w, num, name, kind, size, h), x, y, j.choice([-1, 1]) * j.uniform(0.25, 0.6))
    return _header(x, y, w, num, name, kind, size, h)

def _header(x, y, w, num, name, kind=None, size=19, h=34):
    paper(x, y, w, h, seed=hash(name) % 100)
    d = D()
    nb = h + 4
    d.rectangle([x * S, y * S, (x + nb) * S, (y + h) * S], fill=c8(RED))
    text(d, ((x + nb / 2 + 0.6) * S, (y + h / 2 + 0.6) * S), num, OSW(size + 1), CREAM, "mm")
    did = DYN_HDR.get(name) if DYN else None
    if did:
        EXP["texts"].append({"id": did, "x": x + nb + 9, "y": y, "w": w - nb - 9, "h": h, "size": size, "align": "l", "spacing": 1.5})
        name = ""
    text(d, ((x + nb + 9) * S, (y + h / 2) * S), name, OSW(size), INK, "lm", 1.5)
    if kind: pictogram(d, kind, x + w - h + 6, y + 6, h - 12, INK, c8(RED))
    paper_finish()

def dial(cx, cy, R, labels, knob_r, ticks=None):
    """Cream dial plate. Ticks sit close to the knob; every number is sized to fit between ticks and rim."""
    size = int(2 * R * S)
    m = ss_mask(size, size, lambda d, ss: d.ellipse([0, 0, size * ss - 1, size * ss - 1], fill=255))
    paper(cx - R, cy - R, 2 * R, 2 * R, seed=int(cx + cy) % 50, mask=m)
    d = D()
    if PSTYLE not in ("P1", "P5"):
        d.ellipse([(cx - R) * S, (cy - R) * S, (cx + R) * S, (cy + R) * S], outline=(20, 18, 16, 255), width=int(1.0 * S))
    n = len(labels)
    nt = ticks or (n if n > 6 else (n - 1) * 2 + 1)
    t1 = knob_r + 2.5
    t2 = t1 + R * (0.11 if R >= 34 else 0.13)
    for i in range(nt):
        a = math.radians(-135 + 270 * i / (nt - 1))
        major = (i % 2 == 0) or nt == n
        r2 = t2 if major else t1 + (t2 - t1) * 0.55
        d.line([(cx + math.sin(a) * t1) * S, (cy - math.cos(a) * t1) * S, (cx + math.sin(a) * r2) * S, (cy - math.cos(a) * r2) * S],
               fill=INK, width=int((1.1 if major else 0.8) * S))
    b_in, b_out = t2 + 1.8, R - 2.6
    mid = (b_in + b_out) / 2
    half = (b_out - b_in) / 2
    if R < 34:
        # small dial: end values sit horizontally in the open gap below the scale, a middle value on top
        f = OSW(7.2, "SemiBold")
        ends = [labels[0], labels[-1]]
        for lab, sgn in zip(ends, (-1, 1)):
            if not lab: continue
            d.text(((cx + sgn * R * 0.36) * S, (cy + R * 0.66) * S), lab, font=f, fill=INK, anchor="mm")
        top = labels[len(labels) // 2] if len(labels) % 2 == 1 else ""
        if top:
            d.text((cx * S, (cy - mid) * S), top, font=f, fill=INK, anchor="mm")
        paper_finish()
        return
    base = 9.0 if R >= 44 else 8.0
    fs = base
    for i, lab in enumerate(labels):          # one size for the whole dial: the largest that fits every label
        if not lab: continue
        a = math.radians(-135 + 270 * i / (n - 1))
        while fs > 4.8:
            bb = OSW(fs, "SemiBold").getbbox(lab, anchor="mm")
            tw, th = (bb[2] - bb[0]) / S, (bb[3] - bb[1]) / S
            if abs(math.sin(a)) * tw / 2 + abs(math.cos(a)) * th / 2 <= half: break
            fs -= 0.3
    f = OSW(fs, "SemiBold")
    for i, lab in enumerate(labels):
        if not lab: continue
        a = math.radians(-135 + 270 * i / (n - 1))
        d.text(((cx + math.sin(a) * mid) * S, (cy - math.cos(a) * mid) * S), lab, font=f, fill=INK, anchor="mm")
    paper_finish()

def bigknob(cx, cy, val, labels, name, num=None, R=40, id=None, tw=None):
    EXP["knobs"].append({"id": id, "cx": cx, "cy": cy, "r": 16, "kind": "big"})
    dial(cx, cy, R, labels, 16.8); chicken_knob(cx, cy, 16, val); tag(cx, cy + R + 4, name, 8.5, num, w=tw)

SMALL_R = 24.5
def smallknob(cx, cy, val, labels, name, id=None):
    EXP["knobs"].append({"id": id, "cx": cx, "cy": cy, "r": 9.5, "kind": "small"})
    dial(cx, cy, SMALL_R, labels, 9.7); small_knob(cx, cy, 9.5, val); tag(cx, cy + SMALL_R + 4, name, 8)

def key(x, y, w, h, label, on=False, colour=RED, size=10, dark_text=False, id=None):
    EXP["keys"].append({"id": id, "x": x, "y": y, "w": w, "h": h, "amber": colour != RED})
    if DYN: dark_text = (MODE == "lit" and colour != RED)
    step_key(x, y, w, h, colour, on)
    text(D(), ((x + w / 2) * S, (y + h / 2) * S), label, OSW(size), (25, 20, 15, 255) if dark_text else LIGHT, "mm", 1)

def tri_key(x, y, w, h, id=None):
    EXP["keys"].append({"id": id, "x": x, "y": y, "w": w, "h": h, "amber": False})
    step_key(x, y, w, h, RED, False)
    d = D(); cx, cy = (x + w / 2) * S, (y + h / 2) * S
    d.polygon([(cx - 5 * S, cy - 3 * S), (cx + 5 * S, cy - 3 * S), (cx, cy + 4 * S)], fill=LIGHT)

def rock(x, y, on, name, id=None):
    EXP["rockers"].append({"id": id, "x": x, "y": y, "w": 26, "h": 40})
    rocker(x, y, on, "")
    tag(x + 13, y + 46, name, 8)


def recessed(draw_fn, x, y, w, h, radius=2.0):
    POCKETS.append((x, y, w, h))
    """Mount an element flush in a milled pocket (P1 look): no drop shadow, dark lip, light lower edge, inner shadow."""
    if PSTYLE != "P1":
        draw_fn(); return
    pad = 2.5
    d = D()
    X, Y, X2, Y2 = (x - pad) * S, (y - pad) * S, (x + w + pad) * S, (y + h + pad) * S
    d.rounded_rectangle([X, Y, X2, Y2], radius=(radius + pad) * S, fill=POCKET)
    d.line([X + radius * S, Y2, X2 - radius * S, Y2], fill=LIP, width=S)
    d.line([X2, Y + radius * S, X2, Y2 - radius * S], fill=LIP, width=S)
    saved = L.shadow
    L.shadow = lambda *a, **k: None
    try:
        draw_fn()
    finally:
        L.shadow = saved
    Wp, Hp = int(w * S), int(h * S)
    m = ss_mask(Wp, Hp, lambda dd, ss: dd.rounded_rectangle([0, 0, Wp * ss - 1, Hp * ss - 1], radius=radius * S * ss, fill=255))
    inner_shadow(x, y, w, h, m, 4.0, 0.7)
    if REAL:
        D().rectangle([(x + radius) * S, y * S, (x + w - radius) * S, (y + 1.6) * S], fill=(58, 62, 57, 210))

def counter(x, y, digits, name, id=None):
    """Mechanical drum counter: black number wheels behind a slot, set into the panel."""
    dw, h = 13, 22
    w = dw * len(digits) + 6
    EXP["counters"].append({"id": id, "x": x, "y": y, "w": w, "h": h, "digits": len(digits), "dw": dw})
    if DYN: digits = " " * len(digits)
    def draw():
        d = D()
        d.rectangle([x * S, y * S, (x + w) * S, (y + h) * S], fill=(8, 8, 8, 255))
        for k, ch in enumerate(digits):
            X0 = (x + 3 + k * dw) * S
            hh = int(h * S) - 6 * S
            yy = np.linspace(-1, 1, hh, dtype=np.float32)
            lum = (0.05 + 0.16 * np.sqrt(np.clip(1 - yy ** 2, 0, 1)))[:, None].repeat(int((dw - 1.5) * S), 1)
            L.canvas.alpha_composite(arr_to_rgba(np.dstack([lum, lum, lum])), (int(X0), int((y + 3) * S)))
            dd = D()
            dd.text((X0 + (dw - 1.5) * S / 2, (y + h / 2 + 0.5) * S), ch, font=OSW(13, "Medium"), fill=(236, 230, 214, 255), anchor="mm")
        lay = Image.new("RGBA", (int(w * S), int(h * S)), (0, 0, 0, 0))
        a = np.zeros((int(h * S), int(w * S)), np.float32)
        yv = np.linspace(-1, 1, int(h * S), dtype=np.float32)[:, None]
        a[:] = np.clip(np.abs(yv) * 1.25 - 0.45, 0, 1) * 0.85
        L.canvas.alpha_composite(arr_to_rgba(np.zeros((int(h * S), int(w * S), 3), np.float32), a), (int(x * S), int(y * S)))
        D().line([x * S, (y + h * 0.3) * S, (x + w) * S, (y + h * 0.3) * S], fill=(255, 255, 255, 25), width=S)
    recessed(draw, x, y, w, h, 1)
    tag(x + w / 2, y + h + 6, name, 7.5)

# ------------------------------------------------------------------ visualizer window
def window(x, y, w, h, draw, glass=True, id=None):
    EXP["windows"].append({"id": id, "x": x, "y": y, "w": w, "h": h})
    recessed(lambda: _window(x, y, w, h, draw, glass), x - 3, y - 3, w + 6, h + 6, 1)

def _window(x, y, w, h, draw, glass=True):
    """Recessed black window with inner shadow and a glass reflection."""
    X, Y, Wp, Hp = int(x * S), int(y * S), int(w * S), int(h * S)
    d = D()
    d.rectangle([X - 3 * S, Y - 3 * S, X + Wp + 3 * S, Y + Hp + 3 * S], fill=(10, 10, 10, 255))
    d.line([X - 3 * S, Y + Hp + 3 * S, X + Wp + 3 * S, Y + Hp + 3 * S], fill=(255, 255, 255, 70), width=S)
    img = Image.new("RGBA", (Wp, Hp), (6, 6, 6, 255))
    draw(img, Wp, Hp)
    if MODE == "static":
        os.makedirs(EXPDIR, exist_ok=True); img.save(f"{EXPDIR}/win_{EXP['windows'][-1]['id']}.png")
    a = np.asarray(img, np.float32) / 255
    if MODE in ("black", "white"): a[..., :3] = 0.0 if MODE == "black" else 1.0
    yy, xx = np.mgrid[0:Hp, 0:Wp].astype(np.float32)
    inner = np.clip(np.minimum(np.minimum(xx, yy), np.minimum(Wp - xx, Hp - yy)) / (7 * S), 0, 1)
    inner = 0.45 + 0.55 * inner ** 0.6
    inner = np.minimum(inner, 0.6 + 0.4 * np.clip(yy / (10 * S), 0, 1))      # top shadow from the lip
    rgb = a[..., :3] * inner[..., None]
    if glass and LIGHT:
        pass
    elif glass:
        u, v = xx / Wp, yy / Hp
        rgb += (0.07 * np.clip(1 - (u * 0.6 + v * 1.4), 0, 1) ** 2)[..., None]
        rgb += (0.45 * np.exp(-(((u - 0.065) / 0.02) ** 2 + ((v - 0.12) / 0.06) ** 2)))[..., None]
    L.canvas.alpha_composite(arr_to_rgba(rgb), (X, Y))
    if glass and LIGHT:
        _B.flat_glass(X, Y, Wp, Hp, 0.8)

def phosphor(img, w, h, draw, blur=4):
    lay = Image.new("RGB", (w, h), (int(P[0] * 10), int(P[1] * 14), int(P[2] * 12)))
    draw(ImageDraw.Draw(lay), w, h)
    a = np.asarray(lay, np.float32) / 255
    b = np.asarray(lay.filter(ImageFilter.GaussianBlur(blur * S)), np.float32) / 255
    a = a + b * 0.9
    a *= np.where((np.arange(h) // S) % 3 == 2, 0.65, 1.0)[:, None, None]
    img.paste(arr_to_rgba(a), (0, 0))

# --- 01 SLICER: film strip in an amber viewer, blade at the playhead
def film_view(img, w, h):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    lum = 0.55 + 0.45 * np.exp(-(((xx - w / 2) / (w * 0.55)) ** 2 + ((yy - h / 2) / (h * 0.9)) ** 2))
    back = np.dstack([lum * 1.0, lum * 0.80, lum * 0.50])
    img.paste(arr_to_rgba(back), (0, 0))
    if DYN: return
    d = ImageDraw.Draw(img)
    s = S
    top, bot = 10 * s, h - 10 * s
    d.rectangle([0, top, w, bot], fill=(26, 20, 14, 245))
    fw = 30 * s
    off = w / 2 - fw / 2 - 3 * fw + 9 * s           # playhead frame centred, strip mid-motion
    for k in range(-1, 9):
        i = PLAY - 3 + k
        fx = off + k * fw
        for hx in (fx + 6 * s, fx + 18 * s):          # sprocket holes
            d.rounded_rectangle([hx, top + 2.5 * s, hx + 6 * s, top + 7 * s], radius=1.2 * s, fill=(235, 200, 140, 255))
            d.rounded_rectangle([hx, bot - 7 * s, hx + 6 * s, bot - 2.5 * s], radius=1.2 * s, fill=(235, 200, 140, 255))
        if not 0 <= i < 16: continue
        fr = [fx + 2.5 * s, top + 10 * s, fx + fw - 2.5 * s, bot - 10 * s]
        if i in MUTE:
            d.rectangle(fr, fill=(8, 6, 4, 255)); d.line([fr[0], fr[1], fr[2], fr[3]], fill=(120, 40, 30, 255), width=s)
            continue
        col = (250, 225, 175, 255) if i != PLAY else (255, 245, 215, 255)
        d.rectangle(fr, fill=(150, 110, 60, 255) if i in REV else (205, 165, 100, 255))
        cx, cy = (fr[0] + fr[2]) / 2, (fr[1] + fr[3]) / 2
        lab = f"{SLICES[i]:02d}"
        if i in REV:
            t = Image.new("RGBA", (int(fw), int(fw)), (0, 0, 0, 0))
            ImageDraw.Draw(t).text((fw / 2, fw / 2), lab, font=VT(19), fill=(70, 20, 10, 255), anchor="mm")
            t = t.transpose(Image.FLIP_LEFT_RIGHT)
            img.alpha_composite(t, (int(cx - fw / 2), int(cy - fw / 2)))
        else:
            d.text((cx, cy), lab, font=VT(19), fill=(40, 26, 14, 255), anchor="mm")
        if i in REP:
            for q in range(1, REP[i]):
                yq = fr[1] + (fr[3] - fr[1]) * q / REP[i]
                d.line([fr[0], yq, fr[2], yq], fill=(40, 26, 14, 255), width=s)
    # blade + cut line
    bx = w / 2
    d.polygon([(bx - 6 * s, 0), (bx + 6 * s, 0), (bx, 11 * s)], fill=(200, 30, 25, 255))
    d.polygon([(bx - 6 * s, h), (bx + 6 * s, h), (bx, h - 11 * s)], fill=(200, 30, 25, 255))
    d.line([bx, 11 * s, bx, h - 11 * s], fill=(220, 40, 30, 200), width=s)

# --- 02 PITCH: radio tuning dial
NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
AMIN = {9, 11, 0, 2, 4, 5, 7}
def radio_dial(img, w, h):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    lum = 0.62 + 0.38 * np.exp(-(((xx - w * 0.5) / (w * 0.6)) ** 2 + ((yy - h * 0.55) / (h * 0.8)) ** 2))
    img.paste(arr_to_rgba(np.dstack([lum * 0.98, lum * 0.86, lum * 0.62])), (0, 0))
    if DYN: return
    d = ImageDraw.Draw(img); s = S
    x0, x1 = 12 * s, w - 12 * s
    d.line([x0, 30 * s, x1, 30 * s], fill=(40, 30, 20, 255), width=s)
    notes = list(range(-12, 13))       # around A3
    for k, n in enumerate(notes):
        x = x0 + (x1 - x0) * k / (len(notes) - 1)
        pc = (9 + n) % 12
        inkey = pc in AMIN
        d.line([x, 30 * s, x, (24 if inkey else 27) * s], fill=(40, 30, 20, 255), width=s)
        if inkey:
            d.text((x, 20 * s), NOTE[pc], font=OSW(7.5, "SemiBold"), fill=(35, 25, 15, 255), anchor="ms")
        else:
            d.ellipse([x - 1.2 * s, 18 * s, x + 1.2 * s, 20.4 * s], fill=(110, 90, 65, 255))
    for k, n in enumerate(range(-12, 13, 12)):
        x = x0 + (x1 - x0) * (n + 12) / 24
        d.text((x, 40 * s), ("A2", "A3", "A4")[k], font=OSW(6.5, "Medium"), fill=(90, 70, 45, 255), anchor="mm")
    # band of station-like segments: steps of the current pattern
    for i in range(16):
        x = x0 + (x1 - x0) * (PITCH[i] + 12) / 24
        d.rectangle([x - 1.5 * s, 46 * s, x + 1.5 * s, 52 * s], fill=(150, 40, 25, 200 if i != PLAY else 255))
    # ghost pointer = input, red needle = output
    xin = x0 + (x1 - x0) * 12 / 24
    d.line([xin, 8 * s, xin, 56 * s], fill=(70, 60, 45, 150), width=int(1.4 * s))
    xo = x0 + (x1 - x0) * (12 + 3) / 24
    d.line([xo + 1.5 * s, 6 * s, xo + 1.5 * s, 58 * s], fill=(0, 0, 0, 60), width=2 * s)
    d.line([xo, 6 * s, xo, 58 * s], fill=(200, 25, 20, 255), width=2 * s)
    d.text((w / 2, h - 7 * s), "A MINOR   -   A3  >  C4   -   100 % IN KEY", font=OSW(7.6, "Medium"), fill=(45, 32, 20, 255), anchor="mm")

# --- 03 TIME: reel-to-reel deck
def reel(img, cx, cy, R, pack, rot, s):
    size = int(2 * R * s) + 4
    c = size / 2
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    dx, dy = xx - c, yy - c
    rr = np.sqrt(dx * dx + dy * dy) / s
    th = np.arctan2(dy, dx)
    # tape pack behind the flange
    packm = np.clip((pack - rr) * s, 0, 1)
    pk = 0.16 + 0.05 * np.cos(rr * 9) * 0 + 0.04 * np.clip(1 - np.abs(rr - pack + 1) , 0, 1)
    back = np.dstack([pk * 1.6, pk * 1.05, pk * 0.65])
    # flange: aluminium disc with 3 windows
    ang = (th - rot) % (2 * math.pi / 3)
    window_ = (rr > R * 0.33) & (rr < R * 0.86) & (np.abs(ang - math.pi / 3) < 0.62 - 0.05 * (rr / R))
    flange = (rr < R) & ~window_
    if LIGHT:
        th0 = math.atan2(-0.55, -0.42)
        dth = np.angle(np.exp(1j * 2 * (th - th0))) / 2          # distance to the light axis, both wedges
        sheen = 0.40 + 0.55 * np.exp(-(dth / 0.22) ** 2) + 0.06 * (rr / R)
    else:
        sheen = 0.58 + 0.22 * np.cos(2 * (th + 0.9)) + 0.08 * np.cos(4 * (th - 0.3))     # anisotropic spun-metal sheen
    lum = sheen * (0.9 + 0.1 * rr / R)
    rim = np.clip(1 - np.abs(rr - R + 0.8) / 1.2, 0, 1)
    lum = lum + rim * 0.25 * (0.5 - dy / (R * s) * 0.5)
    hub = rr < R * 0.22
    lum = np.where(hub, 0.35 + 0.25 * np.cos(2 * (th + 0.9)), lum)
    notch = hub & (rr < R * 0.12) & (np.abs(((th - rot) % (2 * math.pi / 3)) - math.pi / 3) < 0.25)
    lum = np.where(notch | (rr < R * 0.06), 0.06, lum)
    met = np.dstack([lum * 0.95, lum * 0.96, lum])
    out = np.where(flange[..., None], met, back)
    alpha = np.clip((R - rr) * s, 0, 1)
    alpha = np.where(window_, packm * alpha + (1 - packm) * 0, alpha)
    out = np.where((window_ & (packm < 0.5))[..., None], 0.04, out)
    alpha = np.where(window_ & (packm < 0.5), np.clip((R - rr) * s, 0, 1), alpha)
    im = arr_to_rgba(out, alpha)
    sh = Image.new("RGBA", im.size, (0, 0, 0, 0)); sh.putalpha(im.getchannel("A").filter(ImageFilter.GaussianBlur(2 * s)).point(lambda v: int(v * 0.7)))
    img.alpha_composite(sh, (int(cx - c + 2 * s), int(cy - c + 3 * s)))
    img.alpha_composite(im, (int(cx - c), int(cy - c)))

def deck(img, w, h):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    lum = 0.17 + 0.05 * (1 - yy / h) + 0.03 * np.exp(-(((xx / w) - 0.5) / 0.3) ** 2)
    img.paste(arr_to_rgba(np.dstack([lum, lum, lum * 0.97])), (0, 0))
    s = S; d = ImageDraw.Draw(img)
    R = 33
    lc, rc = (44 * s, 41 * s), (w - 44 * s, 41 * s)
    # tape path: left pack -> guide -> head -> capstan -> guide -> right pack
    g1, hd, cp, g2 = (84 * s, 70 * s), (w / 2, 74 * s), (w / 2 + 22 * s, 71 * s), (w - 84 * s, 70 * s)
    tape = (92, 58, 32, 255)
    d.line([(lc[0] - 2 * s, lc[1] + 27 * s), g1], fill=tape, width=int(1.8 * s))
    d.line([g1, (hd[0] - 10 * s, 72 * s), (hd[0] + 10 * s, 72 * s), cp, g2], fill=tape, width=int(1.8 * s))
    d.line([g2, (rc[0] + 2 * s, rc[1] + 19 * s)], fill=tape, width=int(1.8 * s))
    for gx, gy, rr in [(g1[0], g1[1] + 3 * s, 3.5), (g2[0], g2[1] + 3 * s, 3.5)]:   # chrome guides
        col, a = sphere_shade(int(rr * 2 * s), (0.7, 0.7, 0.7), 0.6, gloss=14)
        img.alpha_composite(arr_to_rgba(col, a), (int(gx - rr * s), int(gy - rr * s)))
    # head block with chrome face
    d.rounded_rectangle([hd[0] - 11 * s, 73 * s, hd[0] + 11 * s, 86 * s], radius=2 * s, fill=(30, 30, 30, 255))
    d.rectangle([hd[0] - 8 * s, 72.5 * s, hd[0] + 8 * s, 76 * s], fill=(190, 190, 185, 255))
    d.line([hd[0], 72 * s, hd[0], 76 * s], fill=(40, 40, 40, 255), width=s)
    # capstan + rubber pinch roller
    d.ellipse([cp[0] - 1.6 * s, cp[1] - 1.6 * s + 3 * s, cp[0] + 1.6 * s, cp[1] + 1.6 * s + 3 * s], fill=(210, 210, 205, 255))
    d.ellipse([cp[0] - 5.5 * s, cp[1] - 9.5 * s, cp[0] + 5.5 * s, cp[1] + 1.5 * s], fill=(18, 18, 18, 255), outline=(60, 60, 60, 255), width=s)
    if DYN:
        d = ImageDraw.Draw(img)
        d.rounded_rectangle([w / 2 - 22 * s, 30 * s, w / 2 + 22 * s, 46 * s], radius=2 * s, fill=(12, 10, 6, 255), outline=(70, 70, 70, 255), width=s)
        d.text((w / 2, 14 * s), "SPEED", font=OSW(6.5, "Medium"), fill=(170, 165, 155, 255), anchor="mm")
        return
    reel(img, lc[0], lc[1], R, 27, 0.35, s)
    reel(img, rc[0], rc[1], R, 19, 1.4, s)
    # speed readout window
    d.rounded_rectangle([w / 2 - 22 * s, 30 * s, w / 2 + 22 * s, 46 * s], radius=2 * s, fill=(12, 10, 6, 255), outline=(70, 70, 70, 255), width=s)
    d.text((w / 2, 38.5 * s), "1.00x", font=VT(17), fill=(255, 175, 70, 255), anchor="mm")
    glow_lay = Image.new("RGBA", img.size, (0, 0, 0, 0))
    ImageDraw.Draw(glow_lay).text((w / 2, 38.5 * s), "1.00x", font=VT(17), fill=(255, 150, 50, 160), anchor="mm")
    img.alpha_composite(glow_lay.filter(ImageFilter.GaussianBlur(3 * s)))
    d = ImageDraw.Draw(img)
    d.text((w / 2, 14 * s), "SPEED", font=OSW(6.5, "Medium"), fill=(170, 165, 155, 255), anchor="mm")

# --- 04 GRAIN: phosphor grain field (position x pitch)
def grain_view(img, w, h):
    rng = np.random.default_rng(11)
    if DYN:
        img.paste(Image.new("RGBA", img.size, (int(P[0] * 10), int(P[1] * 14), int(P[2] * 12), 255)), (0, 0)); return
    def dr(d, w, h):
        dim = tuple(int(c * 0.28) for c in P8)
        for i in range(1, 8): d.line([i * w / 8, 0, i * w / 8, h], fill=dim, width=1)
        d.line([0, h * 0.55, w, h * 0.55], fill=dim, width=1)
        for k in range(46):
            x = (0.35 + rng.normal(0, 0.18)) * w
            semis = rng.choice([0, 0, 0, 3, 7, -5, 12], p=[.35, .15, .1, .12, .12, .08, .08])
            y = h * 0.55 - semis * h * 0.03 + rng.normal(0, 1.2) * S
            age = rng.random()
            ln = (6 + rng.random() * 18) * S
            c = tuple(int(v * (1 - age * 0.8)) for v in P8)
            d.rounded_rectangle([x - ln / 2, y - 1.4 * S, x + ln / 2, y + 1.4 * S], radius=1.4 * S, fill=c)
        d.text((5 * S, 4 * S), "GRAINS 46/64", font=VT(14), fill=tuple(int(c * 0.65) for c in P8))
        d.text((w - 5 * S, 4 * S), "IN SCALE", font=VT(14), fill=tuple(int(c * 0.65) for c in P8), anchor="ra")
        d.text((5 * S, h - 15 * S), "POS >", font=VT(13), fill=tuple(int(c * 0.45) for c in P8))
    phosphor(img, w, h, dr, 3)

# --- 05 SPACE: echo lamps (left / right) + reverb tail bar
def echo_view(img, w, h):
    d = ImageDraw.Draw(img); s = S
    img.paste(Image.new("RGBA", img.size, (14, 13, 12, 255)), (0, 0))
    d = ImageDraw.Draw(img)
    d.text((8 * s, 15 * s), "L", font=OSW(8), fill=(180, 175, 165, 255), anchor="mm")
    d.text((8 * s, 33 * s), "R", font=OSW(8), fill=(180, 175, 165, 255), anchor="mm")
    lay = Image.new("RGBA", img.size, (0, 0, 0, 0)); ld = ImageDraw.Draw(lay)
    for k in range(10):
        x = (22 + k * 19) * s
        for row, y in ((0, 15 * s), (1, 33 * s)):
            on = (k % 2 == row)
            lvl = (0.62 ** k if on else 0) if not DYN else 0
            base = (55, 40, 25)
            col = tuple(int(b + (c - b) * lvl) for b, c in zip(base, (255, 200, 110)))
            d.ellipse([x - 5.5 * s, y - 5.5 * s, x + 5.5 * s, y + 5.5 * s], fill=(8, 8, 8, 255))
            d.ellipse([x - 4.2 * s, y - 4.2 * s, x + 4.2 * s, y + 4.2 * s], fill=col + (255,))
            d.ellipse([x - 2.4 * s, y - 3.2 * s, x - 0.4 * s, y - 1.6 * s], fill=(255, 255, 255, int(60 + 120 * lvl)))
            if lvl > 0.05: ld.ellipse([x - 9 * s, y - 9 * s, x + 9 * s, y + 9 * s], fill=(255, 170, 70, int(200 * lvl)))
    img.alpha_composite(lay.filter(ImageFilter.GaussianBlur(4 * s)))
    d = ImageDraw.Draw(img)
    # reverb tail: frosted bar fading out
    y0, y1 = 48 * s, 60 * s
    x0, x1 = 22 * s, w - 10 * s
    d.rectangle([x0 - s, y0 - s, x1 + s, y1 + s], fill=(6, 6, 6, 255))
    xs = np.linspace(0, 1, int(x1 - x0), dtype=np.float32)
    v = np.exp(-xs * 3.2)[None, :].repeat(int(y1 - y0), 0) * (0 if DYN else 1)
    bar = np.dstack([0.15 + v * 0.85, 0.12 + v * 0.62, 0.08 + v * 0.30])
    img.alpha_composite(arr_to_rgba(bar), (int(x0), int(y0)))
    d.text((8 * s, 54 * s), "T", font=OSW(8), fill=(180, 175, 165, 255), anchor="mm")
    if not DYN: d.text((x1 - 2 * s, 54 * s), "2.5 S", font=OSW(7), fill=(150, 140, 120, 255), anchor="rm")

# ------------------------------------------------------------------ main monitor content (with STOP lane)
def matrix(d, w, h, P8_):
    P_ = P8_
    dim = tuple(int(c * 0.32) for c in P_); mid = tuple(int(c * 0.6) for c in P_)
    x = 22 * S
    for i, t in enumerate(["MATRIX", "SCOPE", "RECIPE", "PRESETS"]):
        tw = d.textlength(t, font=VT(21))
        if i == 0:
            d.rectangle([x - 6 * S, 10 * S, x + tw + 6 * S, 32 * S], fill=P_); d.text((x, 10 * S), t, font=VT(21), fill=(10, 14, 14))
        else: d.text((x, 10 * S), t, font=VT(21), fill=mid)
        x += tw + 24 * S
    d.text((w - 22 * S, 10 * S), f"BAR 03  STEP 06/{NSTEPS}  120.0 BPM", font=VT(19), fill=mid, anchor="ra")
    d.line([16 * S, 37 * S, w - 16 * S, 37 * S], fill=dim, width=S)
    gx0, gx1 = 74 * S, w - 22 * S
    n = NSTEPS
    cw = (gx1 - gx0) / n
    fs = 16 if n == 16 else 13
    rows = [("SLICE", 46), ("PITCH", 116), ("REV", 160), ("REP", 176), ("MUTE", 192), ("STOP", 208)]
    for name, ry in rows: d.text((20 * S, ry * S), name, font=VT(17), fill=mid)
    sl = SLICES * 2; pi = PITCH + [p_ - 2 for p_ in PITCH]
    rv = REV | {i + 16 for i in REV}; rp = {**REP, **{k + 16: v for k, v in REP.items()}}; mu = MUTE | {i + 16 for i in MUTE}
    st = STOPS | {i + 16 for i in STOPS}
    for i in range(n):
        cx = gx0 + cw * i
        if i == PLAY: d.rectangle([cx, 42 * S, cx + cw, 222 * S], fill=tuple(int(c * 0.16) for c in P_))
        bh = sl[i] / n * 44 * S if n == 32 else sl[i] / 16 * 44 * S
        d.rectangle([cx + cw * 0.2, 92 * S - bh, cx + cw * 0.8, 92 * S], fill=P_ if i == PLAY else mid)
        d.text((cx + cw / 2, 95 * S), f"{sl[i]:02d}", font=VT(fs), fill=P_ if i == PLAY else mid, anchor="ma")
    pts = []
    for i in range(n):
        cx = gx0 + cw * (i + 0.5); py = (134 - pi[i] * 1.0) * S
        pts.append((cx, py)); d.rectangle([cx - 2.5 * S, py - 2.5 * S, cx + 2.5 * S, py + 2.5 * S], fill=P_)
        d.text((cx, py + 5 * S), (f"+{pi[i]}" if pi[i] > 0 else str(pi[i])), font=VT(13 if n == 16 else 11), fill=mid, anchor="ma")
    d.line(pts, fill=mid, width=S)
    for i in range(n):
        cx = gx0 + cw * (i + 0.5)
        for (ry, on, sym) in [(160, i in rv, "<<"), (176, i in rp, f"{rp.get(i, 1)}x"), (192, i in mu, "##"), (208, i in st, "v")]:
            d.text((cx, (ry + 1) * S), sym if on else ".", font=VT(fs), fill=P_ if on else dim, anchor="ma")

# ================================================================== compose
L.canvas = Image.new("RGBA", (W, H), (0, 0, 0, 0 if os.environ.get("MARGIN") else 255))
MARGIN = int(os.environ.get("MARGIN", "0"))
if not MARGIN:
    L.canvas.alpha_composite(arr_to_rgba(MAT.background(BGK, W, H, 3)) if BGK else concrete(W, H, 3, 0.58))

# --- monitor wall
DYN_TEXT.update({"KEY  -  A": "keyName", "SCALE  -  MINOR": "scaleName", f"STEPS  1 - {NSTEPS}   -   EDITING: REVERSE": "laneName",
                 "CHAOS": "macro1Name", "SPACE": "macro2Name", "DRIFT": "macro3Name", "MACRO 4": "macro4Name"})
console(16, 14, 1248, 330, V["plateDark"], 11, bays=())
# one inner padding for every console: 14 px from the edge
EXP["crts"].append({"id": "scope", "x": 44, "y": 42, "w": 196, "h": 108})
recessed(lambda: crt(44, 42, 196, 108, scope_screen), 30, 28, 224, 136, 6)
tag(142, 170, "MONITOR 2  -  OUTPUT", 8, "2")
recessed(lambda: poster(30, 190, 224, 140), 30, 190, 224, 140, 1)
EXP["crts"].append({"id": "main", "x": 284, "y": 42, "w": 720, "h": 232})
recessed(lambda: crt(284, 42, 720, 232, matrix), 270, 28, 748, 260, 6)

# preset strip
header(270, 302, 262, "P", "MELODIC  -  SIGNAL MINOR", None, size=13, h=28)
key(538, 302, 26, 28, "<", id="prev"); key(568, 302, 26, 28, ">", id="next")
key(600, 302, 96, 28, "GENERATE", True, id="generate")
key(700, 302, 26, 28, "...", id="genMenu")
key(732, 302, 50, 28, "SAVE", id="save")
key(786, 302, 50, 28, "DEL", id="delete")
tag(870, 309, "UI", 8)
for i, s_ in enumerate(["100", "150", "200"]):
    key(886 + i * 44, 304, 40, 24, s_, i == 0, (1.0, 0.72, 0.30), 9.5, dark_text=(i == 0), id="scale" + s_)

# master column (x 1036 .. 1250)
recessed(lambda: L.vu(1036, 28, 103, 86, "IN", -6), 1036, 28, 103, 86, 1)
recessed(lambda: L.vu(1147, 28, 103, 86, "OUT", -2), 1147, 28, 103, 86, 1)
bigknob(1088, 164, 1.0, ["0", "", "", "", "", "50", "", "", "", "", "100"], "DRY / WET", R=38, id="dry_wet")
bigknob(1198, 164, 0.667, ["-24", "", "-12", "", "0", "+12"], "OUTPUT", R=38, id="out_gain")
smallknob(1062, 254, 0.5, ["0", "", "", "", "100"], "AMOUNT", id="rnd_amount")
key(1096, 232, 154, 26, "RANDOMIZE", False, id="randomize")
key(1096, 264, 108, 22, "BYPASS", False, size=9, id="master_bypass")
lamp(1222, 273, 4, (1.0, 0.75, 0.3), True, id="power")
lamp(1242, 273, 4, RED, True, id="signal")
text(D(), (1222 * S, 289 * S), "PWR", OSW(6.5), (215, 210, 200, 230), "mm")
text(D(), (1242 * S, 289 * S), "SIG", OSW(6.5), (215, 210, 200, 230), "mm")
header(1036, 302, 214, "M", "MASTER", None, size=13, h=28)

# --- desk with five bays
bw = 1248 / 5
console(16, 352, 1248, 334, V["plate"], 20, bays=[16 + bw * k for k in range(1, 5)])
mods = [("01", "SLICER", "slicer", True), ("02", "PITCH", "pitch", True), ("03", "TIME", "time", True),
        ("04", "GRAIN", "grain", False), ("05", "SPACE", "space", True)]
for i, (num, name, kind, on) in enumerate(mods):
    bx = 16 + bw * i
    header(bx + 14, 366, 158, num, name, kind)
    key(bx + 176, 366, 30, 34, "ON", on, size=9, id=["slc_on", "pit_on", "tim_on", "grn_on", "spc_on"][i])
    tri_key(bx + 210, 366, 26, 34, id="modpresets" + str(i))

bx = 16
window(bx + 16, 408, 218, 72, film_view, glass=False, id="film")
bigknob(bx + 66, 536, 0.5, ["1", "2", "4"], "BARS", id="slc_bars")
bigknob(bx + 184, 536, 0.5, ["8", "16", "32"], "STEPS", id="slc_steps")
smallknob(bx + 66, 634, 0.25, ["1", "", "3", "", "5"], "XFADE MS", id="slc_xfade")
counter(bx + 128, 612, "07", "SLICE", id="slice")
counter(bx + 178, 612, "06", "STEP", id="step")

bx = 16 + bw
window(bx + 16, 408, 218, 72, radio_dial, glass=True, id="radio")
bigknob(bx + 64, 536, 9 / 11, ["C", "", "D", "", "E", "F", "", "G", "", "A", "", "B"], "KEY  -  A", R=45, id="pit_key", tw=78)
bigknob(bx + 186, 536, 1 / 7, ["MAJ", "MIN", "DOR", "PHR", "HMI", "PMA", "PMI", "CHR"], "SCALE  -  MINOR", R=45, id="pit_scale", tw=124)
rock(bx + 53, 610, True, "INT / DET", id="pit_mode")
counter(bx + 104, 612, "+03", "SHIFT ST", id="shift")
counter(bx + 174, 612, "100", "IN KEY %", id="inkey")

bx = 16 + bw * 2
window(bx + 16, 408, 218, 96, deck, glass=True, id="deck")
smallknob(bx + 46, 548, 0.5, [".5", "", "1", "", "2"], "STRETCH", id="tim_stretch")
smallknob(bx + 108, 548, 0.3, ["20", "", "", "", "2k"], "STOP MS", id="tim_stopdur")
rock(bx + 150, 522, False, "HALF", id="tim_half")
rock(bx + 196, 522, True, "LOCK", id="tim_lock")
key(bx + 18, 614, 214, 40, "TAPE  STOP", False, size=13, id="tim_stop")

bx = 16 + bw * 3
window(bx + 16, 408, 218, 72, grain_view, glass=True, id="grain")
for k, (nm, v, lab) in enumerate([("SIZE", 0.45, ["10", "", "", "", "500"]), ("DENSITY", 0.5, ["1", "", "", "", "100"]),
                                   ("SCATTER", 0.2, ["0", "", "", "", "100"]), ("MIX", 0.35, ["0", "", "", "", "100"])]):
    smallknob(bx + 40 + k * 56, 526, v, lab, nm, id=["grn_size", "grn_density", "grn_posjit", "grn_mix"][k])
smallknob(bx + 42, 622, 0.1, ["0", "", "", "", "12"], "PITCH JIT", id="grn_pitjit")
smallknob(bx + 96, 622, 0.5, ["0", "", "", "", "100"], "SPREAD", id="grn_spread")
rock(bx + 168, 596, True, "QUANT", id="grn_quant")

bx = 16 + bw * 4
window(bx + 16, 408, 218, 66, echo_view, glass=True, id="echo")
tag(bx + 48, 482, "REVERB", 7.5, "5.1")
for k, (nm, v) in enumerate([("SIZE", 0.5), ("DECAY", 0.3), ("DAMP", 0.4), ("MIX", 0.25)]):
    smallknob(bx + 40 + k * 56, 530, v, ["0", "", "", "", "10"], nm, id=["rev_size", "rev_decay", "rev_damp", "rev_mix"][k])
tag(bx + 46, 580, "DELAY", 7.5, "5.2")
for k, (nm, v, lab) in enumerate([("TIME", 8 / 12, ["1/32", "", "", "", "1/1"]), ("FDBK", 0.35, ["0", "", "", "", "95"]),
                                   ("MIX", 0.2, ["0", "", "", "", "10"])]):
    smallknob(bx + 40 + k * 56, 628, v, lab, nm, id=["dly_time", "dly_fb", "dly_mix"][k])
key(bx + 184, 600, 50, 24, "FREEZE", False, size=8.5, id="rev_freeze")
key(bx + 184, 630, 50, 24, "PING-PONG", True, size=7.5, id="dly_pp")

# --- front rail: lane select, all steps (no pages), macros with assign
console(16, 694, 1248, 92, V["plateDark"], 30, bays=(124, 804))
tag(72, 704, "LANE", 8, "L")
for k, nm in enumerate(["MUTE", "REV", "REP", "STOP"]):
    key(30 + (k % 2) * 47, 724 + (k // 2) * 26, 45, 22, nm, nm == "REV", size=8.5, id="lane" + nm)
tag(464, 704, f"STEPS  1 - {NSTEPS}   -   EDITING: REVERSE", 8, "S")
x0, x1 = 138, 790
gap = 5 if NSTEPS == 16 else 3
kw = (x1 - x0 - gap * (NSTEPS - 1)) / NSTEPS
EXP["rail"] = {"x": x0, "y": 724, "w": x1 - x0, "h": 42, "numY": 775}
for i in range(0 if DYN else NSTEPS):
    on = (i % 16) in REV or i == PLAY
    col = (1.0, 0.72, 0.30) if i == PLAY else RED
    xk = x0 + i * (kw + gap)
    step_key(xk, 724, kw, 42, col, on)
    if NSTEPS == 16 or i % 4 == 0 or i == NSTEPS - 1:
        text(D(), ((xk + kw / 2) * S, 775 * S), f"{i + 1:02d}", OSW(7.5, "Medium"), (215, 210, 200, 225), "mm")
names = ["CHAOS", "SPACE", "DRIFT", "MACRO 4"]
for k in range(4):
    cx = 914 + k * 90
    cx = 844 + k * 108
    EXP["knobs"].append({"id": "macro" + str(k + 1), "cx": cx, "cy": 740, "r": 9.5, "kind": "small"})
    dial(cx, 740, SMALL_R, ["0", "", "5", "", "10"], 9.7); small_knob(cx, 740, 9.5, [0.3, 0.0, 0.55, 0.15][k])
    tag(cx + 53, 718, names[k], 7.5, str(k + 1), w=48)
    key(cx + 30, 742, 46, 20, "ASSIGN", k == 1, (1.0, 0.72, 0.30), 7.5, dark_text=(k == 1), id="assign" + str(k + 1))


# ================================================================== sun pass: low warm sun from the upper left
def sun_pass(img, m):
    """Directional light, long cast shadows, glass flashes, metal glints and a lens flare. Colours and textures stay as they are:
    everything here is light added or taken away."""
    Wt, Ht = img.size
    arr = np.asarray(img.convert("RGB"), np.float32) / 255
    yy, xx = np.mgrid[0:Ht, 0:Wt].astype(np.float32)
    sx, sy = -0.18 * Wt, -0.30 * Ht                     # sun position, outside the frame
    warm = np.array([1.0, 0.86, 0.66], np.float32)
    P = lambda x, y: ((x + m) * S, (y + m) * S)
    # 1) light falloff: lit upper left, a touch darker lower right
    d = np.sqrt((xx - sx) ** 2 + (yy - sy) ** 2) / np.hypot(Wt, Ht)
    light = np.clip(1.10 - d * 0.32, 0.86, 1.12)
    arr = arr * (1 + (light - 1)[..., None] * (0.6 + 0.4 * warm))
    # 2) long cast shadows away from the sun
    sh = Image.new("L", (Wt, Ht), 0); foot = Image.new("L", (Wt, Ht), 0)
    ds, df = ImageDraw.Draw(sh), ImageDraw.Draw(foot)
    for kind, x, y, w, h, hgt in OBJ:
        ox, oy = 15 * hgt * S, 20 * hgt * S
        if kind == "knob":
            (cx, cy) = P(x, y); r = w * S
            for k in range(6):                       # sweep = shadow of a cylinder
                t = k / 5
                ds.ellipse([cx - r + ox * t, cy - r + oy * t, cx + r + ox * t, cy + r + oy * t], fill=200)
            df.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
        else:
            (X, Y) = P(x, y)
            ds.polygon([(X, Y + h * S), (X + w * S, Y), (X + w * S + ox, Y + oy), (X + w * S + ox, Y + h * S + oy), (X + ox, Y + h * S + oy)], fill=200)
            ds.rectangle([X + ox * 0.5, Y + oy * 0.5, X + w * S + ox, Y + h * S + oy], fill=200)
            df.rectangle([X, Y, X + w * S, Y + h * S], fill=255)
    shm = np.asarray(sh.filter(ImageFilter.GaussianBlur(3.2 * S)), np.float32) / 255
    fm = np.asarray(foot.filter(ImageFilter.GaussianBlur(0.6 * S)), np.float32) / 255
    shadow_a = np.clip(shm * 1.3, 0, 1) * (1 - fm) * 0.62
    arr *= (1 - shadow_a)[..., None]
    # 3) rim light: edges of the consoles that face the sun
    rim = Image.new("L", (Wt, Ht), 0); dr = ImageDraw.Draw(rim)
    for (x, y, w, h) in [(16, 14, 1248, 330), (16, 352, 1248, 334), (16, 694, 1248, 92)]:
        X, Y = P(x, y)
        dr.line([X + 6 * S, Y + 1.5 * S, X + w * S - 6 * S, Y + 1.5 * S], fill=255, width=int(1.3 * S))
        dr.line([X + 1.5 * S, Y + 6 * S, X + 1.5 * S, Y + h * S - 6 * S], fill=255, width=int(1.3 * S))
    rimm = np.asarray(rim.filter(ImageFilter.GaussianBlur(0.7 * S)), np.float32) / 255
    rimm *= np.clip(1.25 - d * 1.1, 0, 1)
    arr += rimm[..., None] * 0.45 * warm
    # 4) specular glints on the bakelite knobs (sun side)
    gl = Image.new("L", (Wt, Ht), 0); dg = ImageDraw.Draw(gl)
    for kind, x, y, w, h, hgt in OBJ:
        if kind != "knob": continue
        cx, cy = P(x - w * 0.36, y - w * 0.40); r = max(1.5, w * 0.15) * S
        dg.ellipse([cx - r * 1.3, cy - r, cx + r * 1.3, cy + r], fill=255)
    glm = np.asarray(gl.filter(ImageFilter.GaussianBlur(0.8 * S)), np.float32) / 255
    glb = np.asarray(gl.filter(ImageFilter.GaussianBlur(4 * S)), np.float32) / 255
    arr += (glm * 0.95 + glb * 0.35)[..., None] * warm
    # 5) metal: reels and guides of the tape deck catch the sun (anisotropic band + star glints)
    bx = 16 + (1248 / 5) * 2
    stars = []
    for (rx, ry) in [(bx + 16 + 44, 408 + 41), (bx + 16 + 218 - 44, 408 + 41)]:
        cx, cy = P(rx, ry)
        R = 33 * S
        dd = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
        ang = np.arctan2(yy - cy, xx - cx)
        band = np.clip(np.cos(2 * (ang + 2.3)), 0, 1) ** 6 * (dd < R) * (dd > R * 0.25)
        arr += (band * 0.28)[..., None] * warm
        stars.append(P(rx - 33 * 0.62, ry - 33 * 0.62))
    stars += [P(bx + 16 + 84, 408 + 73), P(bx + 16 + 218 - 84, 408 + 73)]
    # 6) glass: sun flashes on the CRTs, VU glass and windows
    flash = np.zeros((Ht, Wt), np.float32)
    def hot(x, y, rx, ry, a):
        cx, cy = P(x, y)
        return a * np.exp(-(((xx - cx) / (rx * S)) ** 2 + ((yy - cy) / (ry * S)) ** 2))
    flash += hot(60, 112, 8, 5, 1.0) + hot(80, 100, 40, 30, 0.2)            # scope tube
    flash += hot(298, 128, 10, 7, 0.9) + hot(380, 110, 150, 70, 0.09)        # main tube, haze across the upper left
    flash += hot(1052, 44, 6, 4, 0.8) + hot(1163, 44, 6, 4, 0.8)            # VU glass
    for k in range(5):                                                       # module windows
        wx = 16 + (1248 / 5) * k + 16
        flash += hot(wx + 14, 416, 7, 4, 0.55)
    arr += flash[..., None] * warm
    stars += [P(60, 112), P(298, 128), P(1052, 44), P(1163, 44)]
    # 7) star glints (4 rays) on the brightest points
    st = Image.new("L", (Wt, Ht), 0); dst = ImageDraw.Draw(st)
    for (cx, cy) in stars:
        L1 = 16 * S
        dst.line([cx - L1, cy, cx + L1, cy], fill=255, width=S)
        dst.line([cx, cy - L1 * 0.8, cx, cy + L1 * 0.8], fill=200, width=S)
        dst.ellipse([cx - 1.6 * S, cy - 1.6 * S, cx + 1.6 * S, cy + 1.6 * S], fill=255)
    stm = np.asarray(st.filter(ImageFilter.GaussianBlur(0.9 * S)), np.float32) / 255
    sl = (xx[0:1, :] * 0)  # noqa
    arr += (stm * 0.7)[..., None] * warm
    # 8) lens flare: bloom at the sun side + faint ghosts on the line through the centre
    bloom = np.exp(-(((xx - 0.02 * Wt) / (0.22 * Wt)) ** 2 + ((yy - 0.0 * Ht) / (0.20 * Ht)) ** 2)) * 0.16
    arr = 1 - (1 - arr) * (1 - (bloom[..., None] * warm))
    vx, vy = Wt * 0.5 - 0.02 * Wt, Ht * 0.5
    for t, rad, a in [(0.55, 26, 0.05), (0.95, 12, 0.07), (1.35, 46, 0.035), (1.7, 18, 0.05)]:
        gx, gy = 0.02 * Wt + vx * t, vy * t
        g = np.clip(1 - np.sqrt((xx - gx) ** 2 + (yy - gy) ** 2) / (rad * S), 0, 1) ** 1.5 * a
        arr += g[..., None] * np.array([0.75, 0.9, 1.0], np.float32)
    return arr_to_rgba(arr)

if MARGIN:
    big_w, big_h = W + 2 * MARGIN * S, H + 2 * MARGIN * S
    bg = arr_to_rgba(MAT.background(BGK or "B1", big_w, big_h, 3, split=(348 + MARGIN) * S))
    if LIGHT:
        # the consoles stand in front of the wall: contact occlusion + a wide soft shadow away from the window
        cm = Image.new("L", (big_w, big_h), 0); dc = ImageDraw.Draw(cm)
        for (x, y, w, h) in [(16, 14, 1248, 330), (16, 352, 1248, 334), (16, 694, 1248, 92)]:
            X, Y = (x + MARGIN) * S, (y + MARGIN) * S
            dc.rounded_rectangle([X, Y, X + w * S, Y + h * S], radius=6 * S, fill=255)
        far = Image.new("L", cm.size, 0); far.paste(cm, (int(16 * S), int(24 * S)))
        far = np.asarray(far.filter(ImageFilter.GaussianBlur(20 * S)), np.float32) / 255
        near = np.asarray(cm.filter(ImageFilter.GaussianBlur(5 * S)), np.float32) / 255
        a = np.clip(far * 0.55 + near * 0.40, 0, 0.8)
        bg.alpha_composite(arr_to_rgba(np.zeros((big_h, big_w, 3), np.float32), a))
    bg.alpha_composite(L.canvas, (MARGIN * S, MARGIN * S))
    L.canvas = bg
def vignette(img, kind):
    """Whole-plugin falloff. P: pool of the window light (bright up left, falling off away from it).
    O: optical vignette of a lens (corners). PO: both."""
    Wt, Ht = img.size
    arr = np.asarray(img.convert("RGB"), np.float32) / 255
    yy, xx = np.mgrid[0:Ht, 0:Wt].astype(np.float32)
    f = np.ones((Ht, Wt), np.float32)
    if "P" in kind:
        dp = np.sqrt(((xx - 0.24 * Wt) / (1.05 * Wt)) ** 2 + ((yy + 0.05 * Ht) / (1.25 * Ht)) ** 2)
        f *= 1.06 - 0.40 * np.clip(dp, 0, 1.2) ** 1.5
    if "O" in kind:
        rr = np.sqrt(((xx / Wt - 0.5) * 2) ** 2 + ((yy / Ht - 0.5) * 2) ** 2) / math.sqrt(2)
        f *= 1 - 0.42 * rr ** 2.4
    out = arr * f[..., None]
    return arr_to_rgba(out)

if LIGHT and os.environ.get("VIG", "PO"):
    L.canvas = vignette(L.canvas, os.environ.get("VIG", "PO"))
if os.environ.get("SUN", "0") == "1":
    L.canvas = sun_pass(L.canvas, MARGIN)
if MODE == "static":
    import json
    os.makedirs(EXPDIR, exist_ok=True)
    json.dump(EXP, open(f"{EXPDIR}/layout.json", "w"), indent=1)
if os.environ.get("NOFILM") == "1":
    import json
    L.canvas.save(OUT)
    json.dump({"obj": OBJ, "keys": KEYS_ON, "paper": ALL_PAPER, "pockets": POCKETS, "margin": MARGIN, "S": S},
              open(OUT + ".json", "w"))
else:
    film(L.canvas).save(OUT)
print("wrote", OUT)
