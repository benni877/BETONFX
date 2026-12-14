"""20 realism options as passes over the chosen draft (vignette C + saturation S1)."""
import sys, math
sys.path.insert(0, "/tmp/claude-0/sf")
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage

import os
SRC = os.environ.get("BASE", "/tmp/claude-0/sf/opt/sat_S1.png")
OUT = "/tmp/claude-0/sf/fx"
M, S = 28, 2
base = np.asarray(Image.open(SRC).convert("RGB"), np.float32) / 255
H, W = base.shape[:2]
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
rng = np.random.default_rng(5)
bw = 1248 / 5

def P(x, y): return (x + M) * S, (y + M) * S
def rect_mask(rects, feather=0):
    m = Image.new("L", (W, H), 0); d = ImageDraw.Draw(m)
    for (x, y, w, h) in rects:
        X, Y = P(x, y); d.rectangle([X, Y, X + w * S, Y + h * S], fill=255)
    if feather: m = m.filter(ImageFilter.GaussianBlur(feather * S))
    return np.asarray(m, np.float32) / 255
def blur(a, s):
    if a.ndim == 3: return np.dstack([ndimage.gaussian_filter(a[..., c], s) for c in range(3)])
    return ndimage.gaussian_filter(a, s)
def lum(a): return a @ np.array([0.2126, 0.7152, 0.0722], np.float32)
def save(a, name): Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(f"{OUT}/{name}.png")

CRTS = [(284, 42, 720, 232), (44, 42, 196, 108)]
VUS = [(1048, 40, 79, 56), (1159, 40, 79, 56)]
WINS = [(16 + bw * k + 16, 408, 218, 96 if k == 2 else (66 if k == 4 else 72)) for k in range(5)]
GLASS = CRTS + VUS + WINS
KEYS = [(600, 302, 96, 28), (16 + 2 * bw + 18, 614, 214, 40), (1096, 232, 154, 26)] + \
       [(138 + i * 41.06, 724, 36.06, 42) for i in range(16)] + [(16 + bw * k + 176, 366, 30, 34) for k in range(5)]
KNOBS = [(82, 536), (200, 536), (16 + bw + 64, 536), (16 + bw + 186, 536), (1088, 164), (1198, 164), (16 + 2 * bw + 46, 548), (16 + 2 * bw + 108, 548)]

def o1_wear(a):
    """Polished, handled spots: key faces and the ring a hand touches around the most used knobs."""
    m = rect_mask(KEYS[:3] + KEYS[3:19:2], 1.5) * 0.9
    ring = Image.new("L", (W, H), 0); d = ImageDraw.Draw(ring)
    for (x, y) in KNOBS:
        X, Y = P(x, y); d.ellipse([X - 26 * S, Y - 26 * S, X + 26 * S, Y + 26 * S], outline=255, width=int(7 * S))
    ring = np.asarray(ring.filter(ImageFilter.GaussianBlur(4 * S)), np.float32) / 255
    sheen = blur(a, 2 * S)
    a = a * (1 - m[..., None] * 0.35) + sheen * m[..., None] * 0.35 + (m * 0.05)[..., None]
    return a * (1 - ring[..., None] * 0.07) + (ring * 0.035)[..., None]
def o2_dust(a):
    """Pale dust settled in crevices, grooves and inside corners."""
    l = lum(a)
    crev = np.clip((blur(l, 2.5 * S) - l) * 6, 0, 1)
    n = ndimage.gaussian_filter(rng.random((H, W)).astype(np.float32), 1.2)
    specks = (rng.random((H, W)) > 0.9965).astype(np.float32)
    specks = ndimage.gaussian_filter(specks, 0.7) * 3
    dust = np.clip(crev * (0.4 + n) * 0.55 + specks * 0.35, 0, 1)
    return a * (1 - dust[..., None] * 0.35) + dust[..., None] * 0.35 * np.array([0.72, 0.70, 0.66], np.float32)
def fingerprint(w, h, seed):
    r = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    cx, cy = w * (0.4 + r.random() * 0.2), h * (0.4 + r.random() * 0.2)
    warp = ndimage.gaussian_filter(r.random((h, w)).astype(np.float32), w / 10) * 40
    rad = np.sqrt(((x - cx) * 1.0) ** 2 + ((y - cy) * 1.35) ** 2) + warp * 6
    ridges = (np.sin(rad / (1.6 * S)) * 0.5 + 0.5) ** 3
    blob = np.exp(-(((x - cx) / (w * 0.32)) ** 2 + ((y - cy) / (h * 0.42)) ** 2))
    return ridges * blob
def o3_prints(a):
    """Greasy fingerprints and a wipe on the glass, visible mostly where the light reflects."""
    lay = np.zeros((H, W), np.float32)
    for (x, y, w, h), seed in [((330, 60, 70, 60), 1), ((600, 160, 80, 70), 2), ((70, 70, 60, 50), 3), ((1060, 50, 40, 38), 4), ((16 + bw * 2 + 40, 412, 60, 50), 5)]:
        X, Y = P(x, y)
        fp = fingerprint(int(w * S), int(h * S), seed)
        lay[int(Y):int(Y) + fp.shape[0], int(X):int(X) + fp.shape[1]] += fp
    wipe = np.exp(-(((xx - P(700, 0)[0]) * 0.5 + (yy - P(0, 120)[1])) / (30 * S)) ** 2) * rect_mask(CRTS[:1]) * 0.6
    wipe *= ndimage.gaussian_filter(rng.random((H, W)).astype(np.float32), [0.5, 6]) > 0.5
    g = rect_mask(GLASS) * (lay + wipe * 0.4)
    return a + (g * 0.10)[..., None]
def o4_afterglow(a):
    """Phosphor persistence: bright green traces leave a short decaying tail."""
    m = rect_mask(CRTS + [WINS[3]])
    gr = np.clip((a[..., 1] - a[..., 0] - 0.12) * 3, 0, 1) * m
    tail = np.zeros_like(gr)
    for k in range(1, 14):
        tail = np.maximum(tail, np.roll(gr, -k * 2 * S, axis=1) * (0.85 ** k))
    t = tail[..., None] * np.array([0.25, 0.85, 0.40], np.float32) * 0.35
    return 1 - (1 - a) * (1 - t)
def emitters(a):
    hsv = np.asarray(Image.fromarray((a * 255).astype(np.uint8)).convert("HSV"), np.float32) / 255
    return np.clip((hsv[..., 2] - 0.55) * 3, 0, 1) * np.clip((hsv[..., 1] - 0.35) * 3, 0, 1)
def o5_spill(a):
    """Light from the tubes, VU lamps and lit keys tints the metal around them."""
    e = emitters(a)[..., None] * a
    sp = blur(e, 22 * S) * 1.4 + blur(e, 7 * S) * 0.5
    return 1 - (1 - a) * (1 - np.clip(sp, 0, 1) * 0.55)
def o6_yellowed(a):
    """Aged labels: the paper has yellowed and darkened at its edges."""
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    paper = ((r > 0.55) & (r - b > 0.07) & (r - b < 0.30) & (g > 0.5)).astype(np.float32)
    paper = ndimage.binary_opening(paper > 0.5, iterations=2).astype(np.float32)
    edge = paper - ndimage.binary_erosion(paper > 0.5, iterations=int(2.5 * S)).astype(np.float32)
    edge = ndimage.gaussian_filter(edge, 1.5 * S)
    mot = ndimage.gaussian_filter(rng.random((H, W)).astype(np.float32), 12 * S)
    tint = np.dstack([r * 0.99, g * 0.95, b * 0.80])
    out = a * (1 - paper[..., None]) + tint * paper[..., None]
    out = out * (1 - (edge * 0.22 + (mot - 0.5) * 0.10 * paper)[..., None])
    return out
def o7_edgeblur(a):
    rr = np.sqrt(((xx / W - 0.5) * 2) ** 2 + ((yy / H - 0.5) * 2) ** 2) / math.sqrt(2)
    w = np.clip((rr - 0.45) / 0.55, 0, 1) ** 1.5
    return a * (1 - w[..., None]) + blur(a, 2.2 * S) * w[..., None]
def o8_chroma(a):
    def scale(ch, k):
        im = Image.fromarray((ch * 255).astype(np.uint8)); w2, h2 = int(W * k), int(H * k)
        im = im.resize((w2, h2), Image.BICUBIC); l, t = (w2 - W) // 2, (h2 - H) // 2
        return np.asarray(im.crop((l, t, l + W, t + H)), np.float32) / 255
    return np.dstack([scale(a[..., 0], 1.0022), a[..., 1], scale(a[..., 2], 0.999)]) if False else np.dstack([scale(a[..., 0], 1.0022), a[..., 1], scale(a[..., 2], 1.0)])
def o9_patina(a):
    """Dulled, slightly tarnished aluminium and chrome on the tape deck."""
    m = rect_mask([WINS[2]])
    l = lum(a)
    metal = np.clip((l - 0.45) * 3, 0, 1) * np.clip(0.25 - (a.max(2) - a.min(2)), 0, 1) * 4 * m
    mot = ndimage.gaussian_filter(rng.random((H, W)).astype(np.float32), 3 * S)
    tar = np.dstack([0.92 + mot * 0.06, 0.86 + mot * 0.05, 0.74 + mot * 0.04])
    dull = blur(a, 1.5 * S) * 0.85 + 0.04
    out = a * (1 - metal[..., None]) + (dull * tar) * metal[..., None]
    return out
def o10_rollbar(a):
    out = a.copy()
    for (x, y, w, h) in CRTS:
        X, Y = P(x, y); m = rect_mask([(x, y, w, h)])
        band = np.exp(-((yy - (Y + h * S * 0.62)) / (h * S * 0.09)) ** 2) * m
        out = out + (band * 0.06)[..., None] * np.array([0.6, 1.0, 0.7], np.float32)
        out = out * (1 - (np.exp(-((yy - (Y + h * S * 0.72)) / (2 * S)) ** 2) * m * 0.12))[..., None]
    return out
def o11_scratches(a):
    lay = Image.new("L", (W, H), 0); d = ImageDraw.Draw(lay)
    for (x, y, w, h) in GLASS:
        X, Y = P(x, y)
        for _ in range(int(w * h / 900) + 3):
            x0, y0 = X + rng.random() * w * S, Y + rng.random() * h * S
            ang = rng.random() * math.pi; ln = (4 + rng.random() * 30) * S
            d.line([x0, y0, x0 + math.cos(ang) * ln, y0 + math.sin(ang) * ln], fill=int(80 + rng.random() * 150), width=1)
    s = np.asarray(lay.filter(ImageFilter.GaussianBlur(0.5)), np.float32) / 255
    near = 0.35 + 0.65 * np.clip(blur(lum(a), 20 * S) * 1.4 - 0.2, 0, 1)
    return a + (s * near * 0.22)[..., None]
def o12_grain(a):
    g = ndimage.gaussian_filter(rng.normal(0, 1, (H, W)).astype(np.float32), 1.3) * 0.07
    return a + g[..., None] * (0.6 + 0.4 * (1 - lum(a)))[..., None]
def o13_filmdust(a):
    lay = Image.new("L", (W, H), 0); d = ImageDraw.Draw(lay); lw = Image.new("L", (W, H), 0); dw = ImageDraw.Draw(lw)
    for _ in range(70):
        x, y, r = rng.random() * W, rng.random() * H, 0.6 + rng.random() ** 3 * 3
        (d if rng.random() < 0.7 else dw).ellipse([x - r, y - r, x + r, y + r], fill=255)
    for _ in range(4):
        x, y = rng.random() * W, rng.random() * H; pts = []
        for k in range(30):
            pts.append((x, y)); x += math.cos(k * 0.3 + rng.random()) * 6; y += math.sin(k * 0.2 + rng.random()) * 6
        d.line(pts, fill=200, width=2)
    dk = np.asarray(lay.filter(ImageFilter.GaussianBlur(0.6)), np.float32) / 255
    wh = np.asarray(lw.filter(ImageFilter.GaussianBlur(0.6)), np.float32) / 255
    return a * (1 - dk[..., None] * 0.7) + wh[..., None] * 0.5
def o14_leak(a):
    leak = np.exp(-(((xx - W * 1.02) / (W * 0.22)) ** 2 + ((yy - H * 0.15) / (H * 0.55)) ** 2))
    col = np.array([1.0, 0.45, 0.15], np.float32)
    return 1 - (1 - a) * (1 - leak[..., None] * col * 0.45)
def o15_dof(a):
    f = H * 0.56
    w = np.clip((np.abs(yy - f) / H - 0.22) / 0.30, 0, 1)
    return a * (1 - w[..., None]) + blur(a, 2.6 * S) * w[..., None]
def o16_barrel(a):
    k = 0.035
    u, v = xx / W * 2 - 1, yy / H * 2 - 1
    r2 = u * u + v * v
    su, sv = u * (1 - k * r2) / (1 - k * 2) * 0.985, v * (1 - k * r2) / (1 - k * 2) * 0.985
    sx, sy = (su + 1) / 2 * (W - 1), (sv + 1) / 2 * (H - 1)
    return np.dstack([ndimage.map_coordinates(a[..., c], [sy, sx], order=1, mode="nearest") for c in range(3)])
def o17_window(a):
    """Shadow of a window frame falling across the whole set-up."""
    ang = math.radians(-28)
    u = (xx * math.cos(ang) - yy * math.sin(ang)) / W
    v = (xx * math.sin(ang) + yy * math.cos(ang)) / W
    bars = np.zeros_like(u)
    for c in (0.18, 0.62): bars = np.maximum(bars, np.exp(-((u - c) / 0.018) ** 4))
    bars = np.maximum(bars, np.exp(-((v - 0.36) / 0.016) ** 4))
    bars = ndimage.gaussian_filter(bars, 6 * S)
    return a * (1 - bars[..., None] * 0.28)
def o18_bloom(a):
    b = blur(np.clip(a - 0.62, 0, 1), 10 * S) * 1.6 + blur(np.clip(a - 0.62, 0, 1), 3 * S) * 0.6
    return 1 - (1 - a) * (1 - np.clip(b, 0, 1) * np.array([1.0, 0.92, 0.80], np.float32))
def o19_split(a):
    l = lum(a)[..., None]
    sh = np.array([-0.012, 0.004, 0.028], np.float32); hi = np.array([0.025, 0.008, -0.022], np.float32)
    return a + (1 - l) ** 2 * sh + l ** 2 * hi
def o20_combo(a):
    for f in (o2_dust, o1_wear, o3_prints, o4_afterglow, o5_spill, o7_edgeblur):
        a = f(a)
    return a

OPTS = [("01", "Worn, handled spots", o1_wear), ("02", "Dust in crevices", o2_dust), ("03", "Fingerprints on glass", o3_prints),
        ("04", "Phosphor afterglow", o4_afterglow), ("05", "Light spill from lamps and tubes", o5_spill), ("06", "Yellowed labels", o6_yellowed),
        ("07", "Soft corners (lens)", o7_edgeblur), ("08", "Chromatic fringes", o8_chroma), ("09", "Tarnished aluminium", o9_patina),
        ("10", "CRT roll bar", o10_rollbar), ("11", "Scratches in the glass", o11_scratches), ("12", "Coarse 16 mm grain", o12_grain),
        ("13", "Film dust and hair", o13_filmdust), ("14", "Light leak", o14_leak), ("15", "Depth of field", o15_dof),
        ("16", "Lens distortion", o16_barrel), ("17", "Window-frame shadow", o17_window), ("18", "Stronger bloom", o18_bloom),
        ("19", "Split toning", o19_split), ("20", "Combination 1+2+3+4+5+7", o20_combo)]

if __name__ == "__main__":
    import os
    os.makedirs(OUT, exist_ok=True)
    sel = sys.argv[1:] or [o[0] for o in OPTS]
    for code, name, fn in OPTS:
        if code in sel:
            save(fn(base.copy()), f"Option_{code}"); print("done", code, flush=True)

def reflections(a, s=1.0):
    """Glass mirrors its surroundings: the console below in the lower part of each glass, the window frame faintly in the bright area."""
    out = a.copy()
    def mirror(dst, src, alpha, squash=0.55):
        dx, dy, dw, dh = dst; sx, sy, sw, sh = src
        X, Y = int(P(dx, dy)[0]), int(P(dx, dy)[1]); Wd, Hd = int(dw * S), int(dh * S)
        SX, SY = int(P(sx, sy)[0]), int(P(sx, sy)[1])
        piece = a[SY:SY + int(sh * S), SX:SX + int(sw * S)][::-1]
        hh = int(min(Hd * 0.45, piece.shape[0] * squash))
        piece = np.asarray(Image.fromarray((np.clip(piece, 0, 1) * 255).astype(np.uint8)).resize((Wd, hh), Image.BILINEAR)
                           .filter(ImageFilter.GaussianBlur(1.2 * S)), np.float32) / 255
        fade = np.linspace(0, 1, hh, dtype=np.float32)[:, None, None] ** 1.5
        region = out[Y + Hd - hh:Y + Hd, X:X + Wd]
        out[Y + Hd - hh:Y + Hd, X:X + Wd] = region + piece * fade * alpha * s
    mirror((284, 42, 720, 232), (284, 290, 720, 130), 0.17)
    mirror((44, 42, 196, 108), (44, 190, 196, 100), 0.14)
    for (x, y, w, h) in VUS: mirror((x, y, w, h), (x - 6, 118, w + 12, 90), 0.15)
    for (x, y, w, h) in WINS: mirror((x, y, w, h), (x, 500, w, 90), 0.035)
    # the window frame, very faint, in the upper left of the big tube
    m = rect_mask([CRTS[0]])
    u, v = (xx - P(284, 0)[0]) / (720 * S), (yy - P(0, 42)[1]) / (232 * S)
    frame = np.maximum(np.exp(-((u - 0.18) / 0.012) ** 2), np.exp(-((v - 0.30) / 0.03) ** 2)) * np.exp(-((u - 0.2) ** 2 + (v - 0.3) ** 2) / 0.05)
    out = out + (ndimage.gaussian_filter(frame, 3 * S) * m * 0.10 * s)[..., None]
    return out
