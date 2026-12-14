"""Style-frame renderer for the BETONFX redesign (layout B "Pult").
Pure Python (Pillow + numpy). Usage: python3 render.py <variant 1|2> <out.png>"""
import sys, math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

VARIANT = 2
S = 2                                    # render scale (2560 x 1600)
W, H = 1280 * S, 800 * S
FD = "/tmp/claude-0/sf/fonts/"
RUSSO = "/home/user/BETONFX/Resources/Fonts/RussoOne-Regular.ttf"

V = {
    1: dict(plate=(0.47, 0.47, 0.46), plateDark=(0.36, 0.36, 0.35), phosphor=(0.82, 0.90, 0.98), phosName="cold white"),
    2: dict(plate=(0.40, 0.44, 0.40), plateDark=(0.31, 0.34, 0.31), phosphor=(0.45, 1.00, 0.55), phosName="green phosphor"),
}[VARIANT]

RED = (0.70, 0.13, 0.13); INK = (0.07, 0.07, 0.07); PAPER = (0.89, 0.85, 0.75); AMBER = (1.0, 0.78, 0.42)
rng = np.random.default_rng(7)

def font(path, size, var=None):
    f = ImageFont.truetype(path, int(size * S))
    if var: f.set_variation_by_name(var)
    return f
OSW = lambda s, v="Bold": font(FD + "Oswald.ttf", s, v)
VT = lambda s: font(FD + "VT323.ttf", s)
RU = lambda s: font(RUSSO, s)
def c8(c, a=1.0): return tuple(int(max(0, min(1, x)) * 255) for x in c) + (int(a * 255),)

canvas = Image.new("RGBA", (W, H), (0, 0, 0, 255))

# ------------------------------------------------------------------ helpers
def smooth_noise(w, h, cell, seed):
    r = np.random.default_rng(seed).random((h // cell + 3, w // cell + 3)).astype(np.float32)
    im = Image.fromarray((r * 255).astype(np.uint8)).resize(((w // cell + 3) * cell, (h // cell + 3) * cell), Image.BICUBIC)
    return np.asarray(im, np.float32)[:h, :w] / 255.0

def arr_to_rgba(arr, alpha=None):
    a = np.clip(arr, 0, 1)
    rgb = (a * 255).astype(np.uint8)
    if alpha is None: alpha = np.ones(a.shape[:2], np.float32)
    return Image.fromarray(np.dstack([rgb, (np.clip(alpha, 0, 1) * 255).astype(np.uint8)]), "RGBA")

def ss_mask(w, h, draw_fn, ss=4):
    m = Image.new("L", (w * ss, h * ss), 0)
    draw_fn(ImageDraw.Draw(m), ss)
    return m.resize((w, h), Image.LANCZOS)

def shadow(x, y, mask, offset=(4, 6), blur=10, opacity=0.6):
    pad = int(blur * 3 * S); x, y = int(x), int(y)
    m = Image.new("L", (mask.width + pad * 2, mask.height + pad * 2), 0)
    m.paste(mask, (pad, pad))
    m = m.filter(ImageFilter.GaussianBlur(blur * S))
    sh = Image.new("RGBA", m.size, (0, 0, 0, 0))
    sh.putalpha(m.point(lambda v: int(v * opacity)))
    canvas.alpha_composite(sh, (int(x - pad + offset[0] * S), int(y - pad + offset[1] * S)))

def glow(x, y, r, colour, strength=0.6):
    size = int(r * 2)
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    d = np.sqrt((xx - r) ** 2 + (yy - r) ** 2) / r
    a = np.clip(1 - d, 0, 1) ** 2 * strength
    img = arr_to_rgba(np.dstack([np.full((size, size), c, np.float32) for c in colour]), a)
    canvas.alpha_composite(img, (int(x - r), int(y - r)))

def text(d, xy, s, f, fill, anchor="la", spacing=0):
    if spacing:
        x, y = xy
        total = sum(d.textlength(ch, font=f) for ch in s) + spacing * S * (len(s) - 1)
        if anchor[0] == "m": x -= total / 2
        elif anchor[0] == "r": x -= total
        for ch in s:
            d.text((x, y), ch, font=f, fill=fill, anchor="l" + anchor[1])
            x += d.textlength(ch, font=f) + spacing * S
    else:
        d.text(xy, s, font=f, fill=fill, anchor=anchor)

# ------------------------------------------------------------------ materials
def concrete(w, h, seed=1, base=0.60):
    n = smooth_noise(w, h, 90 * S, seed) * 0.5 + smooth_noise(w, h, 22 * S, seed + 1) * 0.3 + smooth_noise(w, h, 4 * S, seed + 2) * 0.2
    v = base + (n - 0.5) * 0.18 + (np.random.default_rng(seed).random((h, w)) - 0.5) * 0.05
    arr = np.dstack([v * 1.0, v * 0.985, v * 0.95])
    img = arr_to_rgba(arr)
    d = ImageDraw.Draw(img)
    r = np.random.default_rng(seed + 9)
    for _ in range(int(w * h / (900 * S * S))):          # bug holes
        x, y = r.random() * w, r.random() * h
        rad = (0.6 + r.random() ** 2 * 2.5) * S
        d.ellipse([x - rad, y - rad, x + rad, y + rad], fill=(60, 57, 54, 200))
    return img

def hammertone(w, h, colour, seed):
    fine = smooth_noise(w, h, 4 * S, seed)
    med = smooth_noise(w, h, 9 * S, seed + 3)
    height = fine * 0.55 + med * 0.45
    gy, gx = np.gradient(height * 6.0)
    shade = 1.0 + (-gx * 0.55 - gy * 0.75) * 0.75
    mott = smooth_noise(w, h, 120 * S, seed + 5)
    vert = np.linspace(1.06, 0.92, h, dtype=np.float32)[:, None]
    lum = shade * (0.94 + mott * 0.12) * vert
    return np.dstack([lum * c for c in colour])

def plate(x, y, w, h, colour, seed, screws=True, sh=True):
    X, Y, Wp, Hp = x * S, y * S, w * S, h * S
    if sh: shadow(X, Y, Image.new("L", (Wp, Hp), 255), (3, 5), 7, 0.65)
    arr = hammertone(Wp, Hp, colour, seed)
    # bevel: lit top/left edge, dark bottom/right edge
    b = 3 * S
    arr[:b, :, :] *= 1.35; arr[:, :b, :] *= 1.2
    arr[-b:, :, :] *= 0.55; arr[:, -b:, :] *= 0.65
    img = arr_to_rgba(arr)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, Wp - 1, Hp - 1], outline=(10, 10, 10, 255), width=2 * S)
    canvas.alpha_composite(img, (X, Y))
    if screws:
        for sx, sy in [(10, 10), (w - 10, 10), (10, h - 10), (w - 10, h - 10)]:
            screw(x + sx, y + sy, 4.2, (sx * 7 + sy * 3) % 6)

def sphere_shade(size, base, spec=0.35, light=(-0.5, -0.65, 0.58), gloss=40):
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    r = size / 2
    nx, ny = (xx - r + 0.5) / r, (yy - r + 0.5) / r
    d2 = nx ** 2 + ny ** 2
    inside = np.clip((1 - d2) * r, 0, 1)
    nz = np.sqrt(np.clip(1 - d2, 0, 1))
    L = np.array(light, np.float32); L /= np.linalg.norm(L)
    diff = np.clip(nx * L[0] + ny * L[1] + nz * L[2], 0, 1)
    # Blinn specular
    Hv = L + np.array([0, 0, 1], np.float32); Hv /= np.linalg.norm(Hv)
    sp = np.clip(nx * Hv[0] + ny * Hv[1] + nz * Hv[2], 0, 1) ** gloss * spec
    col = np.dstack([c * (0.25 + 0.85 * diff) + sp for c in base])
    return col, inside

def screw(cx, cy, r, rot):
    size = int(r * 2 * S) + 2
    col, a = sphere_shade(size, (0.62, 0.61, 0.58), 0.5, gloss=18)
    img = arr_to_rgba(col, a)
    d = ImageDraw.Draw(img)
    ang = rot * 0.5
    dx, dy = math.cos(ang) * size * 0.42, math.sin(ang) * size * 0.42
    d.line([size / 2 - dx, size / 2 - dy, size / 2 + dx, size / 2 + dy], fill=(25, 24, 22, 255), width=max(2, int(1.3 * S)))
    shadow(int((cx - r) * S), int((cy - r) * S), img.getchannel("A"), (1, 1.5), 1.5, 0.6)
    canvas.alpha_composite(img, (int((cx - r) * S), int((cy - r) * S)))

# ------------------------------------------------------------------ controls
def knob_scale(cx, cy, r, labels=None, ink=(18, 18, 18, 235)):
    d = ImageDraw.Draw(canvas)
    labels = labels or [str(i) for i in range(11)]
    n = len(labels)
    for i, lab in enumerate(labels):
        a = math.radians(-135 + 270 * i / (n - 1))
        x1, y1 = cx + math.sin(a) * (r + 3), cy - math.cos(a) * (r + 3)
        x2, y2 = cx + math.sin(a) * (r + 7), cy - math.cos(a) * (r + 7)
        d.line([x1 * S, y1 * S, x2 * S, y2 * S], fill=ink, width=int(1.3 * S))
        tx, ty = cx + math.sin(a) * (r + 15), cy - math.cos(a) * (r + 15)
        d.text((tx * S, ty * S), lab, font=OSW(8.5, "SemiBold"), fill=ink, anchor="mm")

def chicken_knob(cx, cy, r, value):
    """Black bakelite chicken-head knob, value 0..1 over 270 degrees."""
    size = int(r * 2.3 * S)
    ang = math.radians(-135 + 270 * value)
    # round skirt
    col, a = sphere_shade(int(r * 1.55 * S), (0.10, 0.10, 0.10), 0.55, gloss=26)
    skirt = arr_to_rgba(col, a)
    sx, sy = int((cx - r * 0.775) * S), int((cy - r * 0.775) * S)
    # head: tapered bar, shaded like a rounded ridge
    hs = size
    yy, xx = np.mgrid[0:hs, 0:hs].astype(np.float32)
    u = (xx - hs / 2) / S; v = (yy - hs / 2) / S
    ca, sa = math.cos(-ang), math.sin(-ang)
    ru, rv = u * ca - v * sa, u * sa + v * ca            # rotate into knob frame (pointer = -rv)
    along = -rv                                          # 0 centre .. +r tip
    halfw = np.interp(along, [-r * 0.45, 0, r * 1.05], [r * 0.30, r * 0.24, r * 0.10])
    inside = (np.abs(ru) <= halfw) & (along >= -r * 0.45) & (along <= r * 1.05)
    m = np.clip((halfw - np.abs(ru)) * S * 0.8, 0, 1) * inside
    across = np.clip(ru / np.maximum(halfw, 1e-3), -1, 1)
    nz = np.sqrt(np.clip(1 - across ** 2, 0, 1))
    Lx, Ly = -0.5, -0.65
    lx = Lx * ca + Ly * sa                               # light direction in knob frame (x component)
    diff = np.clip(across * lx * 0.9 + nz * 0.6, 0, 1)
    spec = np.clip(1 - np.abs(across + 0.35), 0, 1) ** 8 * 0.5
    head = np.dstack([0.12 * (0.3 + diff) + spec] * 3)
    # white pointer inlay
    inlay = (np.abs(ru) < r * 0.045) & (along > r * 0.25) & (along < r * 0.98)
    head[inlay] = (0.92, 0.90, 0.84)
    headimg = arr_to_rgba(head, m)
    full = Image.new("RGBA", (hs, hs), (0, 0, 0, 0))
    full.alpha_composite(skirt, (sx - int((cx - r * 1.15) * S), sy - int((cy - r * 1.15) * S)))
    full.alpha_composite(headimg)
    X, Y = int((cx - r * 1.15) * S), int((cy - r * 1.15) * S)
    shadow(X, Y, full.getchannel("A"), (3, 5), 4, 0.7)
    canvas.alpha_composite(full, (X, Y))

def small_knob(cx, cy, r, value):
    size = int(r * 2 * S)
    col, a = sphere_shade(size, (0.09, 0.09, 0.09), 0.5, gloss=30)
    img = arr_to_rgba(col, a)
    d = ImageDraw.Draw(img)
    ang = math.radians(-135 + 270 * value)
    c = size / 2
    d.line([c + math.sin(ang) * c * 0.25, c - math.cos(ang) * c * 0.25, c + math.sin(ang) * c * 0.88, c - math.cos(ang) * c * 0.88],
           fill=(235, 230, 215, 255), width=int(2 * S))
    X, Y = int((cx - r) * S), int((cy - r) * S)
    shadow(X, Y, img.getchannel("A"), (2, 4), 3, 0.7)
    canvas.alpha_composite(img, (X, Y))

def lamp(cx, cy, r, colour, on):
    d = ImageDraw.Draw(canvas)
    R = (r + 2.5) * S
    d.ellipse([cx * S - R, cy * S - R, cx * S + R, cy * S + R], fill=(12, 12, 12, 255))
    if on: glow(cx * S, cy * S, r * 4 * S, colour, 0.45)
    base = colour if on else tuple(c * 0.22 for c in colour)
    col, a = sphere_shade(int(r * 2 * S), base, 0.9 if on else 0.6, gloss=22)
    if on:
        col = col + 0.25
    canvas.alpha_composite(arr_to_rgba(col, a), (int((cx - r) * S), int((cy - r) * S)))

def rocker(x, y, on, label, sub=None):
    """Rocker switch in a black bezel, label printed below."""
    d = ImageDraw.Draw(canvas)
    w, h = 26, 40
    shadow(x * S, y * S, Image.new("L", (w * S, h * S), 255), (2, 3), 3, 0.6)
    d.rectangle([x * S, y * S, (x + w) * S, (y + h) * S], fill=(14, 14, 14, 255))
    t = 1.0 if on else 0.0
    top = [x + 4, y + 4, x + w - 4, y + h / 2]
    bot = [x + 4, y + h / 2, x + w - 4, y + h - 4]
    red = tuple(int(255 * (0.25 + 0.6 * t) * c / 0.7) for c in RED) + (255,)
    d.rectangle([v * S for v in top], fill=red if on else (70, 22, 20, 255))
    d.rectangle([v * S for v in bot], fill=(52, 51, 49, 255) if on else (40, 39, 37, 255))
    d.line([(x + 4) * S, (y + h / 2) * S, (x + w - 4) * S, (y + h / 2) * S], fill=(0, 0, 0, 255), width=S)
    d.line([(x + w / 2) * S, (y + 8) * S, (x + w / 2) * S, (y + h / 2 - 4) * S], fill=(240, 235, 220, 255), width=int(1.6 * S))
    d.ellipse([(x + w / 2 - 4) * S, (y + h * 0.72 - 4) * S, (x + w / 2 + 4) * S, (y + h * 0.72 + 4) * S], outline=(200, 196, 186, 255), width=int(1.4 * S))
    if on: glow((x + w / 2) * S, (y + h / 4) * S, 18 * S, RED, 0.35)
    text(d, ((x + w / 2) * S, (y + h + 9) * S), label, OSW(10), (20, 20, 20, 240), "mm", 1)
    if sub: text(d, ((x + w / 2) * S, (y + h + 21) * S), sub, OSW(7.5, "Regular"), (30, 30, 30, 200), "mm", 0.5)

def step_key(x, y, w, h, colour, on):
    d = ImageDraw.Draw(canvas)
    shadow(x * S, y * S, Image.new("L", (int(w * S), int(h * S)), 255), (2, 4), 3, 0.7)
    if on:
        glow((x + w / 2) * S, (y + h / 2) * S, min(w, h * 1.4) * 1.1 * S, colour, 0.35)
        top = tuple(min(1, c * 1.25 + 0.15) for c in colour); bot = tuple(c * 0.75 for c in colour)
    else:
        top, bot = (0.30, 0.29, 0.28), (0.15, 0.15, 0.14)
    gh = int(h * S)
    g = np.linspace(0, 1, gh, dtype=np.float32)[:, None, None]
    arr = np.array(top, np.float32) * (1 - g) + np.array(bot, np.float32) * g
    arr = np.repeat(arr, int(w * S), axis=1)
    if on:   # bright translucent centre
        yy, xx = np.mgrid[0:gh, 0:int(w * S)].astype(np.float32)
        dd = np.sqrt(((xx - w * S / 2) / (w * S / 2)) ** 2 + ((yy - gh / 2) / (gh / 2)) ** 2)
        arr = arr + np.clip(1 - dd, 0, 1)[..., None] * 0.35
    img = arr_to_rgba(arr)
    dd = ImageDraw.Draw(img)
    dd.rectangle([0, 0, img.width - 1, img.height - 1], outline=(5, 5, 5, 255), width=int(1.5 * S))
    dd.line([2 * S, 2 * S, img.width - 2 * S, 2 * S], fill=(255, 255, 255, 70), width=S)
    canvas.alpha_composite(img, (int(x * S), int(y * S)))

# ------------------------------------------------------------------ paper labels & pictograms
def pictogram(d, kind, x, y, s, ink, red):
    X, Y, s = x * S, y * S, s * S
    if kind == "slicer":     # blade cutting a bar
        d.rectangle([X, Y + s * 0.55, X + s, Y + s * 0.8], fill=ink)
        d.polygon([(X + s * 0.55, Y), (X + s * 0.75, Y), (X + s * 0.62, Y + s * 0.95)], fill=red)
    elif kind == "pitch":    # stairs
        pts = [(X, Y + s)]
        for i in range(4):
            pts += [(X + s * i / 4, Y + s - s * (i + 1) / 4), (X + s * (i + 1) / 4, Y + s - s * (i + 1) / 4)]
        pts += [(X + s, Y + s)]
        d.polygon(pts, fill=ink); d.ellipse([X + s * 0.78, Y - s * 0.05, X + s * 1.0, Y + s * 0.17], fill=red)
    elif kind == "time":     # reel
        d.ellipse([X, Y, X + s, Y + s], fill=ink)
        for k in range(3):
            a = k * 2 * math.pi / 3
            cx, cy = X + s / 2 + math.cos(a) * s * 0.26, Y + s / 2 + math.sin(a) * s * 0.26
            d.ellipse([cx - s * 0.12, cy - s * 0.12, cx + s * 0.12, cy + s * 0.12], fill=red)
    elif kind == "grain":    # dot cloud
        rr = np.random.default_rng(3)
        for k in range(11):
            cx, cy = X + rr.random() * s, Y + rr.random() * s
            q = s * (0.05 + rr.random() * 0.08)
            d.ellipse([cx - q, cy - q, cx + q, cy + q], fill=red if k % 3 == 0 else ink)
    elif kind == "space":    # arches
        for k in range(3):
            q = s * (0.35 + k * 0.32)
            d.arc([X + s / 2 - q / 2 * 1.5, Y + s - q, X + s / 2 + q / 2 * 1.5, Y + s + q], 180, 360, fill=red if k == 0 else ink, width=int(s * 0.1))
    elif kind == "macro":    # lever
        d.rectangle([X, Y + s * 0.8, X + s, Y + s], fill=ink)
        d.line([X + s * 0.3, Y + s * 0.85, X + s * 0.8, Y + s * 0.1], fill=ink, width=int(s * 0.12))
        d.ellipse([X + s * 0.68, Y, X + s * 0.92, Y + s * 0.24], fill=red)

def paper(x, y, w, h, seed=0):
    n = smooth_noise(int(w * S), int(h * S), 3 * S, seed) * 0.6 + smooth_noise(int(w * S), int(h * S), 30 * S, seed + 1) * 0.4
    fib = (np.random.default_rng(seed).random((int(h * S), int(w * S))) - 0.5) * 0.05
    v = 0.93 + (n - 0.5) * 0.08 + fib
    arr = np.dstack([v * PAPER[0] / 0.89 * 0.97, v * PAPER[1] / 0.89 * 0.95, v * PAPER[2] / 0.89 * 0.92]) * 0.95
    img = arr_to_rgba(arr)
    shadow(int(x * S), int(y * S), Image.new("L", img.size, 255), (1, 2), 2, 0.5)
    canvas.alpha_composite(img, (int(x * S), int(y * S)))

def module_label(x, y, w, num, name, kind):
    paper(x, y, w, 34, seed=hash(name) % 100)
    d = ImageDraw.Draw(canvas)
    red8 = c8(RED); ink8 = (24, 22, 20, 240)
    d.rectangle([x * S, y * S, (x + 38) * S, (y + 34) * S], fill=red8)            # colour block
    text(d, ((x + 19 + 0.6) * S, (y + 17 + 0.6) * S), num, OSW(20), (226, 218, 196, 255), "mm")   # slight misregistration
    text(d, ((x + 48) * S, (y + 17) * S), name, OSW(19), ink8, "lm", 1.5)
    pictogram(d, kind, x + w - 30, y + 6, 22, ink8, red8)
    d.line([(x + 38) * S, (y + 31) * S, (x + w - 38) * S, (y + 31) * S], fill=(24, 22, 20, 120), width=S)

def printed_label(cx, cy, s, size=10):
    d = ImageDraw.Draw(canvas)
    text(d, (cx * S, cy * S), s, OSW(size), (20, 20, 20, 235), "mm", 1)

# ------------------------------------------------------------------ CRT
# ---------------- one light for everything: a large soft window up left, in front of the panel
LIGHT_DIR = np.array([-0.42, -0.55, 0.72], np.float32); LIGHT_DIR /= np.linalg.norm(LIGHT_DIR)

def softbox(rx, ry, rz, hw=0.30, hh=0.20):
    """Mirror image of the soft light: a rounded rectangle around the light direction, seen in reflection vector R."""
    dx = (rx - LIGHT_DIR[0]) / hw
    dy = (ry - LIGHT_DIR[1]) / hh
    return np.exp(-(dx ** 4 + dy ** 4)) * (rz > 0)

def convex_glass(arr, Wp, Hp):
    """Curved tube glass: inner shadow of the bezel, faint room reflection, Fresnel at the edge, the light's mirror image
    (clipped core) and the veiling glare that washes out the picture around it, like the glare on a globe dome."""
    yy, xx = np.mgrid[0:Hp, 0:Wp].astype(np.float32)
    u, v = xx / Wp * 2 - 1, yy / Hp * 2 - 1
    gx, gy = (xx - Wp / 2) / (1.3 * Hp), (yy - Hp / 2) / (0.9 * Hp)      # slope of the bulging face, same glass radius everywhere
    nz = 1 / np.sqrt(1 + gx * gx + gy * gy)
    nx_, ny_ = -gx * nz * -1, gy * nz
    nx_ = gx * nz
    rx, ry, rz = 2 * nz * nx_, 2 * nz * ny_, 2 * nz * nz - 1
    sh = 1 - 0.38 * np.exp(-yy / (12 * S)) - 0.22 * np.exp(-xx / (12 * S))
    arr = arr * sh[..., None]
    room = 0.035 * np.clip(-ry, 0, 1) + 0.05 * (u * u + v * v) ** 2
    dd = (rx - LIGHT_DIR[0]) ** 2 + (ry - LIGHT_DIR[1]) ** 2
    core = np.exp(-dd / (2 * 0.030 ** 2))
    halo = np.exp(-dd / (2 * 0.11 ** 2))
    veil = np.exp(-dd / (2 * 0.22 ** 2))
    arr = arr + room[..., None]
    arr = arr + (veil * 0.32 + halo * 0.40)[..., None] * (1 - np.clip(arr, 0, 1))      # glare washes the picture out
    arr = arr + (core * 1.1)[..., None] * np.array([1.0, 0.98, 0.94], np.float32)
    return arr

def flat_glass(X, Y, Wp, Hp, strength=1.0):
    """Flat cover glass (VU, windows): shadow of the upper bezel on the face, the soft window mirrored as a broad pale band."""
    yy, xx = np.mgrid[0:int(Hp), 0:int(Wp)].astype(np.float32)
    u, v = xx / Wp, yy / Hp
    dark = 0.42 * np.exp(-yy / (8 * S)) + 0.18 * np.exp(-xx / (8 * S))
    canvas.alpha_composite(arr_to_rgba(np.zeros((int(Hp), int(Wp), 3), np.float32), dark), (int(X), int(Y)))
    band = np.exp(-(((u + v * 0.55) - 0.32) / 0.20) ** 4) * np.clip(1.2 - v * 1.4, 0, 1)
    edge = np.exp(-(((u + v * 0.55) - 0.12) / 0.035) ** 2) * np.clip(1 - v, 0, 1)
    a = (band * 0.13 + edge * 0.10) * strength
    canvas.alpha_composite(arr_to_rgba(np.ones((int(Hp), int(Wp), 3), np.float32), a), (int(X), int(Y)))

def crt(x, y, w, h, draw_content, title=None):
    X, Y, Wp, Hp = x * S, y * S, w * S, h * S
    bez = 14 * S
    # thick black bezel with shadow
    shadow(X - bez, Y - bez, Image.new("L", (Wp + 2 * bez, Hp + 2 * bez), 255), (4, 7), 9, 0.75)
    bz = np.zeros((Hp + 2 * bez, Wp + 2 * bez, 3), np.float32) + 0.06
    g = np.linspace(1.6, 0.7, Hp + 2 * bez, dtype=np.float32)[:, None, None]
    bz *= g
    canvas.alpha_composite(arr_to_rgba(bz), (X - bez, Y - bez))
    P = V["phosphor"]
    content = Image.new("RGB", (Wp, Hp), (int(P[0] * 14), int(P[1] * 16), int(P[2] * 16)))
    cd = ImageDraw.Draw(content)
    MODE_ = os.environ.get("MODE", "")
    if not MODE_: draw_content(cd, Wp, Hp, tuple(int(c * 255) for c in P))
    arr = np.asarray(content, np.float32) / 255.0
    bloom = np.asarray(content.filter(ImageFilter.GaussianBlur(5 * S)), np.float32) / 255.0
    arr = arr + bloom * 0.9
    if MODE_ in ("black", "white"): arr = np.full_like(arr, 0.0 if MODE_ == "black" else 1.0)
    # scanlines
    lines = (np.arange(Hp) // S) % 3
    arr *= np.where(lines == 2, 0.62, 1.0)[:, None, None].astype(np.float32)
    # barrel distortion
    yy, xx = np.mgrid[0:Hp, 0:Wp].astype(np.float32)
    nx, ny = (xx / Wp) * 2 - 1, (yy / Hp) * 2 - 1
    r2 = nx * nx + ny * ny
    k = 0.06
    sx = ((nx * (1 + k * r2)) + 1) / 2 * (Wp - 1)
    sy = ((ny * (1 + k * r2)) + 1) / 2 * (Hp - 1)
    valid = (sx >= 0) & (sx < Wp - 1) & (sy >= 0) & (sy < Hp - 1)
    xi, yi = np.clip(sx.astype(int), 0, Wp - 1), np.clip(sy.astype(int), 0, Hp - 1)
    arr = arr[yi, xi] * valid[..., None]
    # vignette inside the tube
    vig = np.clip(1.15 - r2 * 0.45, 0, 1)
    arr *= vig[..., None]
    # rounded tube mask
    mask = ss_mask(Wp, Hp, lambda dd, ss: dd.rounded_rectangle([0, 0, Wp * ss - 1, Hp * ss - 1], radius=28 * S * ss, fill=255))
    m = np.asarray(mask, np.float32) / 255
    # glass: soft diagonal reflection + hard sun flash
    if os.environ.get("LIGHT") == "1":
        arr = convex_glass(arr, Wp, Hp)
        refl = 0
    else:
        refl = np.clip(1 - (nx * 0.7 + ny + 1.2), 0, 1) ** 2 * 0.10
        arr += refl[..., None]
    fx, fy = -0.93, -0.30
    fl = np.exp(-(((nx - fx) / 0.05) ** 2 + ((ny - fy) / 0.08) ** 2)) * 0.85 + np.exp(-(((nx - fx) / 0.25) ** 2 + ((ny - fy) / 0.3) ** 2)) * 0.12
    if os.environ.get("LIGHT") != "1":
        arr += fl[..., None]
    canvas.alpha_composite(arr_to_rgba(arr, m), (X, Y))
    # inner bezel lip
    d = ImageDraw.Draw(canvas)
    d.rounded_rectangle([X - 3 * S, Y - 3 * S, X + Wp + 3 * S, Y + Hp + 3 * S], radius=30 * S, outline=(40, 40, 38, 255), width=3 * S)
    if title:   # small plate under the tube, like image 4
        tw = d.textlength(title, font=OSW(9)) / S + 22
        px, py = x + w / 2 - tw / 2, y + h + bez / S - 2
        d.rectangle([px * S, py * S, (px + tw) * S, (py + 14) * S], fill=(150, 146, 138, 255), outline=(10, 10, 10, 255), width=S)
        text(d, ((x + w / 2) * S, (py + 7) * S), title, OSW(9), (20, 20, 20, 255), "mm", 1.5)

# ------------------------------------------------------------------ screen contents
SLICES = [1, 5, 2, 6, 3, 7, 4, 8, 9, 13, 10, 14, 11, 15, 12, 16]
PITCH = [0, -5, 3, 0, 7, 0, -2, 5, 0, 3, 7, 10, 12, 7, 3, 0]
REV = {3, 9}; REP = {6: 2, 14: 4}; MUTE = {11}
PLAY = 5

def matrix_screen(d, w, h, P):
    dim = tuple(int(c * 0.35) for c in P); mid = tuple(int(c * 0.6) for c in P)
    tabs = ["MATRIX", "SCOPE", "RECIPE", "PRESETS"]
    x = 22 * S
    for i, t in enumerate(tabs):
        tw = d.textlength(t, font=VT(22))
        if i == 0:
            d.rectangle([x - 6 * S, 12 * S, x + tw + 6 * S, 36 * S], fill=P)
            d.text((x, 12 * S), t, font=VT(22), fill=(10, 14, 14))
        else:
            d.text((x, 12 * S), t, font=VT(22), fill=mid)
        x += tw + 26 * S
    d.text((w - 22 * S, 12 * S), "BAR 03  STEP 06/16  120.0 BPM", font=VT(20), fill=mid, anchor="ra")
    d.line([16 * S, 42 * S, w - 16 * S, 42 * S], fill=dim, width=S)
    gx0, gx1 = 74 * S, w - 20 * S
    cw = (gx1 - gx0) / 16
    rows = [("SLICE", 58), ("PITCH", 140), ("REV", 186), ("REP", 204), ("MUTE", 222)]
    for name, ry in rows:
        d.text((20 * S, ry * S), name, font=VT(19), fill=mid)
    # slice bars
    for i in range(16):
        cx = gx0 + cw * i
        if i == PLAY:
            d.rectangle([cx, 50 * S, cx + cw, 240 * S], fill=tuple(int(c * 0.16) for c in P))
        bh = SLICES[i] / 16 * 58 * S
        d.rectangle([cx + cw * 0.2, 114 * S - bh, cx + cw * 0.8, 114 * S], fill=P if i == PLAY else mid)
        d.text((cx + cw / 2, 117 * S), f"{SLICES[i]:02d}", font=VT(17), fill=P if i == PLAY else mid, anchor="ma")
    # pitch curve
    pts = []
    for i in range(16):
        cx = gx0 + cw * (i + 0.5)
        py = (160 - PITCH[i] * 1.3) * S
        pts.append((cx, py))
        d.rectangle([cx - 3 * S, py - 3 * S, cx + 3 * S, py + 3 * S], fill=P)
        d.text((cx, py + 6 * S), (f"+{PITCH[i]}" if PITCH[i] > 0 else str(PITCH[i])), font=VT(15), fill=mid, anchor="ma")
    d.line(pts, fill=mid, width=S)
    for i in range(16):
        cx = gx0 + cw * (i + 0.5)
        if i in REV: d.text((cx, 185 * S), "<<", font=VT(17), fill=P, anchor="ma")
        else: d.text((cx, 185 * S), "·", font=VT(17), fill=dim, anchor="ma")
        d.text((cx, 203 * S), (f"{REP[i]}x" if i in REP else "·"), font=VT(17), fill=P if i in REP else dim, anchor="ma")
        d.text((cx, 221 * S), ("■" if i in MUTE else "·"), font=VT(17), fill=P if i in MUTE else dim, anchor="ma")
    return
    base = h - 22 * S
    wv = []
    for k in range(0, int(gx1 - gx0), 3 * S):
        t = k / (gx1 - gx0)
        env = abs(math.sin(t * 16 * math.pi)) ** 0.5
        wv.append((gx0 + k, base - env * (8 + 6 * math.sin(t * 90)) * S))
    for (a, b) in wv:
        d.line([a, b, a, base + (base - b) * 0.0 + 1], fill=mid, width=S)
    d.text((20 * S, h - 34 * S), "INPUT", font=VT(16), fill=dim)

def scope_screen(d, w, h, P):
    dim = tuple(int(c * 0.28) for c in P)
    for i in range(1, 6): d.line([i * w / 6, 6 * S, i * w / 6, h - 6 * S], fill=dim, width=1)
    for i in range(1, 4): d.line([6 * S, i * h / 4, w - 6 * S, i * h / 4], fill=dim, width=1)
    pts = [(x, h / 2 + math.sin(x / w * 7 * math.pi) * h * 0.28 * math.cos(x / w * 1.6)) for x in range(0, w, 2)]
    d.line(pts, fill=P, width=int(1.6 * S))
    d.text((10 * S, 6 * S), "SCOPE  OUT", font=VT(17), fill=tuple(int(c * 0.6) for c in P))

def vu(x, y, w, h, label, needle):
    X, Y = x * S, y * S
    d = ImageDraw.Draw(canvas)
    shadow(X, Y, Image.new("L", (w * S, h * S), 255), (4, 6), 8, 0.7)
    d.rectangle([X, Y, X + w * S, Y + h * S], fill=(10, 10, 10, 255))
    fx, fy, fw, fh = x + 12, y + 12, w - 24, h - 30
    # warm backlit face
    yy, xx = np.mgrid[0:fh * S, 0:fw * S].astype(np.float32)
    dd = np.sqrt(((xx - fw * S / 2) / (fw * S * 0.7)) ** 2 + ((yy - fh * S * 0.75) / (fh * S * 0.9)) ** 2)
    lum = np.clip(1.05 - dd * 0.45, 0.45, 1.05)
    face = np.dstack([lum * AMBER[0], lum * AMBER[1] * 0.98, lum * AMBER[2] * 0.85])
    img = arr_to_rgba(face)
    fd = ImageDraw.Draw(img)
    pv = (fw * S / 2, fh * S * 1.25)
    R = fh * S * 0.95
    def pos(v):  # VU value -> angle
        lo, hi = 10 ** (-20 / 20), 10 ** (3 / 20)
        p = (10 ** (v / 20) - lo) / (hi - lo)
        return -0.78 + 1.56 * p
    fd.arc([pv[0] - R, pv[1] - R, pv[0] + R, pv[1] + R], math.degrees(pos(-20)) - 90, math.degrees(pos(0)) - 90, fill=(25, 20, 12, 255), width=int(1.4 * S))
    fd.arc([pv[0] - R, pv[1] - R, pv[0] + R, pv[1] + R], math.degrees(pos(0)) - 90, math.degrees(pos(3)) - 90, fill=(190, 40, 25, 255), width=int(4 * S))
    for v in [-20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3]:
        a = pos(v)
        c = (190, 40, 25, 255) if v > 0 else (25, 20, 12, 255)
        p1 = (pv[0] + math.sin(a) * R, pv[1] - math.cos(a) * R)
        p2 = (pv[0] + math.sin(a) * (R + 7 * S), pv[1] - math.cos(a) * (R + 7 * S))
        fd.line([p1, p2], fill=c, width=int(1.3 * S))
        compact = w < 150
        if v in ((-20, -10, -5, 0, 3) if compact else (-20, -10, -7, -5, -3, 0, 3)):
            tp = (pv[0] + math.sin(a) * (R + 14 * S), pv[1] - math.cos(a) * (R + 14 * S))
            fd.text(tp, (f"+{v}" if v > 0 else str(v)), font=OSW(7.5 if compact else 8, "Medium"), fill=c, anchor="mm")
    if w < 150:
        fd.text((7 * S, fh * S - 7 * S), "VU", font=OSW(9), fill=(25, 20, 12, 255), anchor="lm")
    else:
        fd.text((fw * S / 2, fh * S * 0.62), "VU", font=OSW(16), fill=(25, 20, 12, 255), anchor="mm")
    a = pos(needle)
    MODE_ = os.environ.get("MODE", "")
    if not MODE_:
        fd.line([pv[0] + 3 * S, pv[1] + 2 * S, pv[0] + math.sin(a) * R * 1.02 + 3 * S, pv[1] - math.cos(a) * R * 1.02 + 2 * S], fill=(0, 0, 0, 60), width=int(2.4 * S))
        fd.line([pv, (pv[0] + math.sin(a) * R * 1.02, pv[1] - math.cos(a) * R * 1.02)], fill=(15, 12, 8, 255), width=int(1.3 * S))
    if MODE_ == "static":
        ed = os.environ.get("EXPDIR", "/tmp/claude-0/sf/export"); os.makedirs(ed, exist_ok=True)
        img.save(f"{ed}/vu_{label}.png")
        import json
        json.dump({"x": fx, "y": fy, "w": fw, "h": fh, "pivotX": pv[0] / S, "pivotY": pv[1] / S, "R": R / S}, open(f"{ed}/vu_{label}.json", "w"))
    if MODE_ in ("black", "white"):
        img = Image.new("RGBA", img.size, (0, 0, 0, 255) if MODE_ == "black" else (255, 255, 255, 255))
    canvas.alpha_composite(img, (fx * S, fy * S))
    glow((fx + fw / 2) * S, (fy + fh / 2) * S, fw * 0.8 * S, AMBER, 0.12)
    # glass flash
    gl = np.zeros((fh * S, fw * S, 3), np.float32) + 1
    nx, ny = xx / (fw * S) * 2 - 1, yy / (fh * S) * 2 - 1
    if os.environ.get("LIGHT") == "1":
        flat_glass(fx * S, fy * S, fw * S, fh * S)
    else:
        ga = np.exp(-(((nx + 0.55) / 0.06) ** 2 + ((ny + 0.55) / 0.12) ** 2)) * 0.8 + np.clip(0.18 - (nx + ny) * 0.12, 0, 0.18)
        canvas.alpha_composite(arr_to_rgba(gl, ga), (fx * S, fy * S))
    text(d, ((x + w / 2) * S, (y + h - 9) * S), label, OSW(9), (200, 196, 186, 255), "mm", 2)

# ------------------------------------------------------------------ logo poster (colour blocking + halftone)
def poster(x, y, w, h):
    paper(x, y, w, h, seed=42)
    X, Y, Wp, Hp = x * S, y * S, w * S, h * S
    layer = Image.new("RGBA", (Wp, Hp), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    red8 = c8(RED); ink8 = (22, 20, 18, 255)
    d.polygon([(0, Hp * 0.18), (Wp * 0.85, 0), (Wp, 0), (Wp, Hp * 0.42), (0, Hp * 0.70)], fill=red8)    # diagonal red block
    # halftone water tower (grayscale shape -> dot screen)
    tw = Image.new("L", (Wp, Hp), 0)
    td = ImageDraw.Draw(tw)
    cx = Wp * 0.70
    td.rectangle([cx - Wp * 0.035, Hp * 0.30, cx + Wp * 0.035, Hp * 0.95], fill=170)        # shaft
    td.polygon([(cx - Wp * 0.17, Hp * 0.26), (cx + Wp * 0.17, Hp * 0.26), (cx + Wp * 0.09, Hp * 0.42), (cx - Wp * 0.09, Hp * 0.42)], fill=230)
    td.rectangle([cx - Wp * 0.17, Hp * 0.12, cx + Wp * 0.17, Hp * 0.26], fill=200)
    td.rectangle([cx - Wp * 0.17, Hp * 0.12, cx - Wp * 0.05, Hp * 0.26], fill=255)            # shadow side darker
    for k in range(5):
        td.line([cx - Wp * 0.035, Hp * (0.45 + k * 0.1), cx + Wp * 0.035, Hp * (0.5 + k * 0.1)], fill=255, width=S)
    tw = tw.filter(ImageFilter.GaussianBlur(1 * S))
    ta = np.asarray(tw, np.float32) / 255
    step = 4 * S
    for yy in range(0, Hp, step):
        for xx in range(0, Wp, step):
            v = ta[min(Hp - 1, yy + step // 2), min(Wp - 1, xx + step // 2)]
            if v > 0.05:
                rr = step * 0.55 * math.sqrt(v)
                d.ellipse([xx + step / 2 - rr, yy + step / 2 - rr, xx + step / 2 + rr, yy + step / 2 + rr], fill=ink8)
    # black bar with title
    d.rectangle([0, Hp * 0.72, Wp, Hp], fill=ink8)
    text(d, (10 * S, Hp * 0.86), "BETONFX", OSW(34), (226, 218, 196, 255), "lm", 1)
    text(d, (10 * S, Hp * 0.08 + 6 * S), "MELODY", OSW(11), (22, 20, 18, 255), "lm", 2)
    text(d, (10 * S, Hp * 0.08 + 20 * S), "TRANSFORMER", OSW(11), (22, 20, 18, 255), "lm", 2)
    canvas.alpha_composite(layer, (X, Y))


def film(canvas):
    W, H = canvas.size

    arr = np.asarray(canvas.convert("RGB"), np.float32) / 255
    bright = np.clip(arr - 0.75, 0, 1)
    hal = np.asarray(Image.fromarray((bright * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(14 * S)), np.float32) / 255
    arr = arr + hal * np.array([0.55, 0.30, 0.18], np.float32)            # warm halation
    arr = arr * np.array([1.03, 1.0, 0.95], np.float32) + np.array([0.012, 0.008, 0.0], np.float32)   # warm grade, lifted blacks
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    vig = 1 - (((xx / W - 0.5) ** 2 + (yy / H - 0.5) ** 2) * (0.0 if os.environ.get("LIGHT") == "1" else 0.55))
    arr *= vig[..., None]
    grain = np.random.default_rng(99).normal(0, 0.022, (H, W)).astype(np.float32)
    arr += grain[..., None]
    out = Image.fromarray((np.clip(arr, 0, 1) * 255).astype(np.uint8))
    return out

