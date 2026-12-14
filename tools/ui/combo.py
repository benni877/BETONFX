"""All chosen realism passes combined, at five overall intensities.
Relative strengths follow the user's notes; 01/02/03 are drawn as vector shapes."""
import sys, math
sys.path.insert(0, "/tmp/claude-0/sf")
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage
import effects as E
from effects import P, W, H, S, rect_mask, blur, lum, xx, yy, GLASS, CRTS, VUS, WINS, KEYS, KNOBS, bw

def lerp(a, b, t): return a + (b - a) * t

# ------------------------------------------------------------------ 01 wear: polished faces + vector rub marks around knobs
def wear(a, s):
    import os
    m = rect_mask(KEYS[:3] + ([] if os.environ.get('NOSTEPWEAR') else KEYS[3:19:2]), 1.5) * 0.9
    a = a * (1 - m[..., None] * 0.3 * s) + blur(a, 2 * S) * m[..., None] * 0.3 * s + (m * 0.04 * s)[..., None]
    r = np.random.default_rng(21)
    lay = Image.new("L", (W * 2, H * 2), 0); d = ImageDraw.Draw(lay)          # vector strokes, drawn at 2x for clean lines
    for (x, y) in KNOBS:
        X, Y = P(x, y); X, Y = X * 2, Y * 2
        for _ in range(26):
            rad = (21 + r.random() * 8) * S * 2
            a0 = r.uniform(-200, 40); span = r.uniform(8, 40)
            d.arc([X - rad, Y - rad, X + rad, Y + rad], a0, a0 + span, fill=int(90 + r.random() * 120), width=int(1 + r.random() * 2))
    for (x, y, w, h) in KEYS[:3]:
        X, Y = P(x, y); X, Y = X * 2, Y * 2
        for _ in range(10):
            x0 = X + r.random() * w * S * 2; y0 = Y + r.random() * h * S * 2
            d.line([x0, y0, x0 + r.uniform(-14, 14) * S, y0 + r.uniform(-3, 3) * S], fill=int(80 + r.random() * 100), width=1)
    st = np.asarray(lay.resize((W, H), Image.LANCZOS).filter(ImageFilter.GaussianBlur(0.4)), np.float32) / 255
    return a + (st * 0.10 * s)[..., None]

# ------------------------------------------------------------------ 02 dust: crevice dust + vector fibres and specks
def dust(a, s):
    l = lum(a)
    crev = np.clip((blur(l, 2.5 * S) - l) * 6, 0, 1)
    n = ndimage.gaussian_filter(np.random.default_rng(3).random((H, W)).astype(np.float32), 1.2)
    base = np.clip(crev * (0.4 + n) * 0.5, 0, 1)
    r = np.random.default_rng(8)
    lay = Image.new("L", (W * 2, H * 2), 0); d = ImageDraw.Draw(lay)
    for _ in range(int(160 * s) + 20):                                       # specks, more along crevices
        x, y = r.random() * W * 2, r.random() * H * 2
        if crev[int(y / 2), int(x / 2)] < 0.15 and r.random() < 0.7: continue
        rad = (0.6 + r.random() ** 3 * 2.2) * S
        d.ellipse([x - rad, y - rad, x + rad, y + rad * (0.6 + r.random() * 0.6)], fill=int(120 + r.random() * 135))
    for _ in range(int(14 * s) + 3):                                         # curled fibres
        x, y = r.random() * W * 2, r.random() * H * 2; ang = r.random() * 6.28; pts = []
        for k in range(int(10 + r.random() * 25)):
            pts.append((x, y)); ang += r.normal(0, 0.35); x += math.cos(ang) * 3 * S; y += math.sin(ang) * 3 * S
        d.line(pts, fill=int(110 + r.random() * 90), width=1)
    v = np.asarray(lay.resize((W, H), Image.LANCZOS).filter(ImageFilter.GaussianBlur(0.35)), np.float32) / 255
    dmask = np.clip(base + v * 0.8, 0, 1) * s
    return a * (1 - dmask[..., None] * 0.35) + dmask[..., None] * 0.35 * np.array([0.74, 0.72, 0.68], np.float32)

# ------------------------------------------------------------------ 03 fingerprints: vector ridge lines (loop pattern), broken and smeared
def fingerprint_vec(w, h, seed):
    r = np.random.default_rng(seed)
    lay = Image.new("L", (w * 2, h * 2), 0); d = ImageDraw.Draw(lay)
    cx, cy = w, h * 1.05
    tilt = r.uniform(-0.6, 0.6)
    for k in range(1, 26):
        rad = k * 2.1 * S
        pts = []
        for t in np.linspace(math.pi * 0.95, math.pi * 2.05, 90):           # loop: arches over the core
            rr = rad * (1 + 0.06 * math.sin(t * 3 + k * 0.7) + r.normal(0, 0.01))
            px = cx + math.cos(t) * rr * 1.25; py = cy + math.sin(t) * rr * 1.65
            px, py = cx + (px - cx) * math.cos(tilt) - (py - cy) * math.sin(tilt), cy + (px - cx) * math.sin(tilt) + (py - cy) * math.cos(tilt)
            pts.append((px, py))
        i = 0
        while i < len(pts) - 2:                                              # ridge breaks and bifurcations
            seg = int(r.uniform(6, 30)); d.line(pts[i:i + seg], fill=255, width=2); i += seg + int(r.uniform(1, 4))
    m = np.asarray(lay.resize((w, h), Image.LANCZOS).filter(ImageFilter.GaussianBlur(0.7)), np.float32) / 255
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    press = np.exp(-(((x - w * 0.5) / (w * 0.36)) ** 2 + ((y - h * 0.55) / (h * 0.44)) ** 2) ** 1.4)
    smear = ndimage.gaussian_filter(r.random((h, w)).astype(np.float32), w / 14)
    return m * press * (0.55 + smear)

def prints(a, s):
    lay = np.zeros((H, W), np.float32)
    for (x, y, w, h), seed in [((330, 60, 46, 56), 1), ((640, 170, 40, 50), 2), ((80, 80, 34, 42), 3), ((1064, 52, 28, 34), 4), ((16 + bw * 2 + 60, 414, 34, 40), 5)]:
        X, Y = P(x, y); fp = fingerprint_vec(int(w * S), int(h * S), seed)
        lay[int(Y):int(Y) + fp.shape[0], int(X):int(X) + fp.shape[1]] += fp
    # a cloth wipe: a fan of faint parallel streaks
    r = np.random.default_rng(12)
    wl = Image.new("L", (W, H), 0); d = ImageDraw.Draw(wl)
    X0, Y0 = P(560, 200)
    for k in range(40):
        off = k * 1.6 * S
        d.arc([X0 - 260 * S + off, Y0 - 120 * S + off, X0 + 260 * S - off, Y0 + 260 * S - off], 200, 250, fill=int(40 + r.random() * 80), width=1)
    wipe = np.asarray(wl.filter(ImageFilter.GaussianBlur(1.2)), np.float32) / 255
    g = rect_mask(GLASS) * (lay + wipe * 0.5)
    near = 0.5 + 0.8 * np.clip(blur(lum(a), 25 * S) * 1.4 - 0.15, 0, 1)      # grease shows where light reflects
    return a + (g * near * 0.09 * s)[..., None]

# ------------------------------------------------------------------ 06 yellowed labels, but not the backlit amber dials
def yellowed(a, s):
    excl = rect_mask(GLASS, 1)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    paper = ((r > 0.55) & (r - b > 0.07) & (r - b < 0.30) & (g > 0.5)).astype(np.float32) * (1 - excl)
    paper = ndimage.binary_opening(paper > 0.5, iterations=2).astype(np.float32)
    edge = ndimage.gaussian_filter(paper - ndimage.binary_erosion(paper > 0.5, iterations=int(2.5 * S)).astype(np.float32), 1.5 * S)
    mot = ndimage.gaussian_filter(np.random.default_rng(4).random((H, W)).astype(np.float32), 12 * S)
    tint = np.dstack([r * 0.995, g * 0.97, b * 0.88])
    out = a * (1 - paper[..., None]) + tint * paper[..., None]
    out = out * (1 - (edge * 0.15 + (mot - 0.5) * 0.06 * paper)[..., None])
    return lerp(a, out, s)

def filmdust(a, s):
    r = np.random.default_rng(31)
    lay = Image.new("L", (W, H), 0); d = ImageDraw.Draw(lay)
    for _ in range(max(1, int(9 * s))):
        x, y, rad = r.random() * W, r.random() * H, 0.6 + r.random() ** 3 * 2
        d.ellipse([x - rad, y - rad, x + rad, y + rad], fill=255)
    if s > 0.9:
        x, y = r.random() * W, r.random() * H; pts = []
        for k in range(25): pts.append((x, y)); x += math.cos(k * 0.3) * 5; y += math.sin(k * 0.21) * 5
        d.line(pts, fill=170, width=1)
    dk = np.asarray(lay.filter(ImageFilter.GaussianBlur(0.6)), np.float32) / 255
    return a * (1 - dk[..., None] * 0.55)

def barrel(a, s):
    k = 0.035 * s
    u, v = xx / W * 2 - 1, yy / H * 2 - 1
    r2 = u * u + v * v
    sc = 1 / (1 - k * 2) * (1 - 0.0 * k)
    su, sv = u * (1 - k * r2) * sc, v * (1 - k * r2) * sc
    sx, sy = (su + 1) / 2 * (W - 1), (sv + 1) / 2 * (H - 1)
    return np.dstack([ndimage.map_coordinates(a[..., c], [sy, sx], order=1, mode="nearest") for c in range(3)])

def grain(a, s):
    g = ndimage.gaussian_filter(np.random.default_rng(9).normal(0, 1, (H, W)).astype(np.float32), 1.3) * 0.07 * s
    return a + g[..., None] * (0.6 + 0.4 * (1 - lum(a)))[..., None]

# relative strengths from the notes (1 = as in the 20-option sheet)
CHAIN = [
    ("00 reflect", lambda a, s: E.reflections(a, s), 1.0),
    ("02 dust", lambda a, s: dust(a, s), 1.0),
    ("01 wear", lambda a, s: wear(a, s), 1.0),
    ("09 tarnish", lambda a, s: lerp(a, E.o9_patina(a), s), 1.0),
    ("06 yellowed", lambda a, s: yellowed(a, s), 0.5),
    ("03 prints", lambda a, s: prints(a, s), 1.0),
    ("11 scratches", lambda a, s: lerp(a, E.o11_scratches(a), s), 1.0),
    ("04 afterglow", lambda a, s: lerp(a, E.o4_afterglow(a), s), 0.5),
    ("10 roll bar", lambda a, s: lerp(a, E.o10_rollbar(a), s), 1.0),
    ("05 spill", lambda a, s: lerp(a, E.o5_spill(a), s), 1.0),
    ("18 bloom", lambda a, s: lerp(a, E.o18_bloom(a), s), 1.0),
    ("17 window", lambda a, s: lerp(a, E.o17_window(a), s), 0.25),
    ("14 leak", lambda a, s: lerp(a, E.o14_leak(a), s), 0.5),
    ("19 split", lambda a, s: lerp(a, E.o19_split(a), s), 0.5),
    ("15 dof", lambda a, s: lerp(a, E.o15_dof(a), s), 0.7),
    ("07 corners", lambda a, s: lerp(a, E.o7_edgeblur(a), s), 1.0),
    ("16 barrel", lambda a, s: barrel(a, s), 0.15),
    ("08 fringes", lambda a, s: lerp(a, E.o8_chroma(a), s), 0.5),
    ("12 grain", lambda a, s: grain(a, s), 0.2),
    ("13 film dust", lambda a, s: filmdust(a, s), 0.12),
]

if __name__ == "__main__":
    level = float(sys.argv[1]); out = sys.argv[2]
    a = E.base.copy()
    import os
    over = {k: float(v) for k, v in (x.split("=") for x in os.environ.get("OVER", "").split(",") if x)}
    for name, fn, w in CHAIN:
        lv = over.get(name.split()[0], level)
        a = fn(a, min(1.6, w * lv))
    Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(out)
    print("wrote", out, level)
