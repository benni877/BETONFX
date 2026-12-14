"""Material library for the BETONFX redesign: console surfaces and room backgrounds.
All functions return float32 RGB arrays (h, w, 3) at render resolution."""
import math
import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree

def noise(w, h, cell, seed, order=3):
    """Smooth value noise with features of roughly `cell` pixels."""
    r = np.random.default_rng(seed)
    cell = max(1.0, float(cell))
    gh, gw = int(math.ceil(h / cell)) + 2, int(math.ceil(w / cell)) + 2
    g = r.random((gh, gw)).astype(np.float32)
    out = ndimage.zoom(g, cell, order=order, mode="reflect")
    return out[:h, :w]

def fbm(w, h, cell, seed, octaves=4, gain=0.5):
    tot, amp, norm = np.zeros((h, w), np.float32), 1.0, 0.0
    for o in range(octaves):
        c = max(1.0, cell / (2 ** o))
        tot += noise(w, h, c, seed + o * 17) * amp
        norm += amp; amp *= gain
    return tot / norm

def shade_height(hgt, strength, light=(-0.55, -0.8)):
    gy, gx = np.gradient(hgt)
    return 1.0 + (gx * light[0] + gy * light[1]) * strength

def voronoi(w, h, cell, seed):
    """Returns (F1 distance, F2 distance, cell id) for jittered points with spacing `cell`."""
    r = np.random.default_rng(seed)
    n = int(w * h / (cell * cell))
    pts = np.column_stack([r.random(n) * w, r.random(n) * h])
    tree = cKDTree(pts)
    yy, xx = np.mgrid[0:h, 0:w]
    q = np.column_stack([xx.ravel(), yy.ravel()]).astype(np.float32)
    d, i = tree.query(q, k=2, workers=-1)
    return d[:, 0].reshape(h, w).astype(np.float32), d[:, 1].reshape(h, w).astype(np.float32), i[:, 0].reshape(h, w)

def grain(w, h, seed, amt):
    return np.random.default_rng(seed).normal(0, amt, (h, w)).astype(np.float32)

def lit(w, h, sheen=0.06):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = xx / w, yy / h
    return (1.05 - v * 0.1) + sheen * np.exp(-((u * 0.8 - v + 0.15) / 0.3) ** 2)

def rgb(lum, colour):
    return np.dstack([lum * c for c in colour]).astype(np.float32)

# ================================================================== console surfaces
SURFACES = {
    "S1": "Satin enamel",
    "S2": "Crinkle finish",
    "S3": "Fine hammertone",
    "S4": "Bead-blasted anodised",
    "S5": "Bakelite / phenolic",
    "S6": "Sand-cast, painted",
    "S7": "Worn enamel, chipped edges",
    "S8": "Enamel with patina",
    "S9": "Leatherette",
    "S10": "Spatter coat",
}

def surface(kind, w, h, colour, seed, S=2):
    base = lit(w, h)
    if kind == "S1":
        peel = noise(w, h, 2.5, seed)
        lum = base * shade_height(peel, 0.35) + grain(w, h, seed, 0.006) + (noise(w, h, 300 * S, seed + 1) - 0.5) * 0.04
        return rgb(lum, colour)
    if kind == "S2":
        n = fbm(w, h, 7 * S, seed, 3)
        ridge = 1 - np.abs(n - 0.5) * 2
        ridge = ridge ** 3
        lum = base * shade_height(ridge * 3.0, 0.9) * (0.96 + ridge * 0.05) + grain(w, h, seed, 0.008)
        return rgb(lum, colour)
    if kind == "S3":
        f1, f2, _ = voronoi(w, h, 5.5 * S, seed)
        dimple = -np.clip(1 - f1 / (3.4 * S), 0, 1) ** 2
        hgt = ndimage.gaussian_filter(dimple, 0.6 * S) * 2.0
        lum = base * shade_height(hgt, 1.6) + grain(w, h, seed, 0.006)
        metal = 0.04 * np.clip(-hgt, 0, 1)
        return rgb(lum + metal, colour)
    if kind == "S4":
        sp = grain(w, h, seed, 0.045)
        sp = ndimage.gaussian_filter(sp, 0.5)
        lum = base * (1 + sp) + (noise(w, h, 220 * S, seed + 2) - 0.5) * 0.05 + 0.05
        c = (colour[0] * 0.95 + 0.03, colour[1] * 0.97 + 0.03, colour[2] + 0.05)
        return rgb(lum, c)
    if kind == "S4g":      # bead-blasted texture in the satin-enamel colour
        sp = ndimage.gaussian_filter(grain(w, h, seed, 0.045), 0.5)
        lum = base * (1 + sp) + (noise(w, h, 220 * S, seed + 2) - 0.5) * 0.05
        return rgb(lum, colour)
    if kind == "S5":
        m = fbm(w, h, 60 * S, seed, 4)
        lum = (0.16 + (m - 0.5) * 0.06) * lit(w, h, 0.25) + grain(w, h, seed, 0.004)
        return np.dstack([lum * 1.25, lum * 0.95, lum * 0.72]).astype(np.float32)
    if kind == "S6":
        n = fbm(w, h, 2.2 * S, seed, 3, 0.6)
        lum = base * shade_height(n * 2.2, 1.4) + grain(w, h, seed, 0.012) + (noise(w, h, 150 * S, seed + 4) - 0.5) * 0.05
        return rgb(lum, colour)
    if kind == "S7":
        lum = base * shade_height(noise(w, h, 2.5, seed), 0.3) + grain(w, h, seed, 0.006)
        out = rgb(lum, colour)
        yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
        edge = np.minimum(np.minimum(xx, w - xx), np.minimum(yy, h - yy)) / (40 * S)
        chips = fbm(w, h, 9 * S, seed + 9, 3)
        bare = (chips - edge * 0.35) > 0.66
        bare = ndimage.binary_opening(bare, iterations=1)
        rim = ndimage.binary_dilation(bare, iterations=int(S)) & ~bare
        metal = 0.62 + (noise(w, h, 4 * S, seed + 3) - 0.5) * 0.1
        out[bare] = np.dstack([metal, metal, metal * 0.98])[bare]
        out[rim] *= 0.55
        grime = np.clip(1 - edge, 0, 1) * 0.12 * fbm(w, h, 30 * S, seed + 11, 3)
        return out * (1 - grime[..., None])
    if kind == "S8":
        lum = base * shade_height(noise(w, h, 2.5, seed), 0.3) + grain(w, h, seed, 0.006)
        stain = fbm(w, h, 70 * S, seed + 5, 5)
        rings = np.abs(np.sin(stain * 24)) < 0.08
        lum = lum * (0.93 + stain * 0.12) - rings * 0.025
        yy = np.mgrid[0:h, 0:w][0].astype(np.float32) / h
        out = rgb(lum, colour)
        out *= (1 - np.clip(yy - 0.6, 0, 1) * 0.25 * fbm(w, h, 25 * S, seed + 6, 3))[..., None]
        out[..., 0] += (stain - 0.5) * 0.03
        return out
    if kind == "S9":
        f1, f2, _ = voronoi(w, h, 3.2 * S, seed)
        pebble = np.clip((f2 - f1) / (1.6 * S), 0, 1)
        hgt = ndimage.gaussian_filter(pebble, 0.5 * S)
        lum = (0.24 * lit(w, h, 0.1)) * shade_height(hgt * 2.5, 1.1) + grain(w, h, seed, 0.006)
        return rgb(lum, (colour[0] * 1.2, colour[1] * 1.2, colour[2] * 1.2))
    if kind == "S10":
        r = np.random.default_rng(seed)
        hgt = np.zeros((h, w), np.float32)
        n = int(w * h / (14 * S * S))
        ys, xs = r.integers(0, h, n), r.integers(0, w, n)
        hgt[ys, xs] = r.random(n) * 2 + 0.5
        hgt = ndimage.gaussian_filter(hgt, 1.6 * S) * 18
        lum = base * shade_height(hgt, 1.2) + grain(w, h, seed, 0.006)
        return rgb(lum, colour)
    raise ValueError(kind)

# ================================================================== room backgrounds
BACKGROUNDS = {
    "B1": "Smooth precast concrete",
    "B2": "Board-formed concrete",
    "B3": "Terrazzo",
    "B4": "Ceramic tiles",
    "B5": "Exposed aggregate",
    "B6": "Tie-hole concrete panels",
    "B7": "Silicate brick",
    "B8": "Oil-painted wall",
    "B9": "Black granite",
    "B10": "Weathered steel",
}

def background(kind, w, h, seed, S=2, split=None):
    r = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    if kind == "B1":
        n = fbm(w, h, 200 * S, seed, 5)
        lum = 0.56 + (n - 0.5) * 0.14 + grain(w, h, seed, 0.02)
        f1, _, _ = voronoi(w, h, 26 * S, seed + 3)
        pore = np.random.default_rng(seed + 3).random(1)  # noqa
        holes = (f1 < 1.1 * S * (0.6 + noise(w, h, 26 * S, seed + 4) * 1.4)) & (noise(w, h, 26 * S, seed + 7) > 0.55)
        lum = np.where(holes, lum * 0.45, lum)
        rim = ndimage.binary_dilation(holes, iterations=int(S)) & ~holes
        lum = np.where(np.roll(rim, int(S), 0), lum * 1.12, lum)
        return np.dstack([lum, lum * 0.985, lum * 0.95])
    if kind == "B2":
        board = 34 * S
        row = (yy // board).astype(int)
        off = np.random.default_rng(seed).random(200)[row % 200]
        grainl = noise(w, h, 3 * S, seed)  # wood fibre imprint
        fib = np.sin((xx / (90 * S) + off * 10) * 6 + grainl * 4 + yy / (6 * S) * 0.2) * 0.5 + 0.5
        fib = ndimage.gaussian_filter(fbm(w, h, 1.5 * S, seed + 1, 2), [0.3 * S, 18 * S]) * 0.6 + fib * 0.1
        lum = 0.55 + (off - 0.5) * 0.06 + (fib - 0.35) * 0.18 + grain(w, h, seed, 0.018) + (fbm(w, h, 160 * S, seed + 2, 4) - 0.5) * 0.1
        joint = (yy % board) < 1.4 * S
        lum = np.where(joint, lum * 0.62, lum)
        lum = np.where(((yy - 1.6 * S) % board) < 1.0 * S, lum * 1.1, lum)
        return np.dstack([lum, lum * 0.985, lum * 0.95])
    if kind == "B3":
        base = 0.80 + (fbm(w, h, 120 * S, seed, 4) - 0.5) * 0.05 + grain(w, h, seed, 0.012)
        out = np.dstack([base * 0.96, base * 0.93, base * 0.86])
        f1, f2, cid = voronoi(w, h, 7 * S, seed + 1)
        rr = np.random.default_rng(seed + 2)
        sel = rr.random(cid.max() + 1)
        cols = np.array([(0.62, 0.15, 0.12), (0.12, 0.12, 0.12), (0.95, 0.94, 0.9), (0.72, 0.55, 0.3), (0.45, 0.47, 0.45)], np.float32)
        pick = rr.integers(0, len(cols), cid.max() + 1)
        size = 0.3 + rr.random(cid.max() + 1) * 0.6
        chip = (f2 - f1) > (1 - size[cid]) * 6 * S
        chip &= sel[cid] < 0.55
        out[chip] = cols[pick[cid]][chip] * (0.9 + 0.2 * np.random.default_rng(1).random(chip.sum()))[:, None]
        return out
    if kind == "B4":
        t = 22 * S
        gx, gy = xx % t, yy % t
        grout = (gx < 1.6 * S) | (gy < 1.6 * S)
        tid = (xx // t) * 977 + (yy // t)
        tone = (np.sin(tid * 12.9898) * 43758.5453) % 1
        glaze = 0.84 + (tone - 0.5) * 0.05 + (noise(w, h, 40 * S, seed) - 0.5) * 0.04
        u, v = gx / t, gy / t
        glaze += 0.08 * np.exp(-((u - 0.3) ** 2 + (v - 0.25) ** 2) / 0.05)          # glaze reflection per tile
        glaze -= 0.05 * ((u > 0.92) | (v > 0.92))
        out = np.dstack([glaze * 0.86, glaze * 0.92, glaze * 0.88])
        out[grout] = 0.45
        return out
    if kind == "B5":
        base = 0.5 + grain(w, h, seed, 0.03)
        out = np.dstack([base, base * 0.97, base * 0.92])
        f1, f2, cid = voronoi(w, h, 6 * S, seed)
        rr = np.random.default_rng(seed + 1)
        tint = rr.random((cid.max() + 1, 3)) * 0.25 + 0.5
        tint[:, 1] = tint[:, 0] * 0.95; tint[:, 2] = tint[:, 0] * (0.8 + rr.random(cid.max() + 1) * 0.2)
        stone = (f2 - f1) > 1.6 * S
        hgt = ndimage.gaussian_filter(np.where(stone, np.clip((f2 - f1) / (4 * S), 0, 1), 0), 0.8 * S)
        sh = shade_height(hgt * 4, 1.2)
        st = tint[cid] * sh[..., None]
        out = np.where(stone[..., None], st, out * 0.8)
        return out
    if kind == "B6":
        pw, ph = 300 * S, 150 * S
        lum = 0.62 + (fbm(w, h, 200 * S, seed, 5) - 0.5) * 0.10 + grain(w, h, seed, 0.014)
        pid = (xx // pw) * 31 + (yy // ph)
        lum += ((np.sin(pid * 7.13) * 999) % 1 - 0.5) * 0.04
        joint = ((xx % pw) < 1.5 * S) | ((yy % ph) < 1.5 * S)
        lum = np.where(joint, lum * 0.6, lum)
        hx, hy = (xx % (pw / 4)) - pw / 8, (yy % (ph / 2)) - ph / 4
        d = np.sqrt(hx ** 2 + hy ** 2)
        hole = d < 4.5 * S
        ring = (d >= 4.5 * S) & (d < 6 * S)
        lum = np.where(hole, 0.22 + (hy / (4.5 * S)) * 0.08, lum)
        lum = np.where(ring & (hy > 0), lum * 1.08, np.where(ring, lum * 0.9, lum))
        return np.dstack([lum, lum * 0.985, lum * 0.95])
    if kind == "B7":
        bw, bh = 62 * S, 21 * S
        row = (yy // bh).astype(int)
        xo = xx + (row % 2) * bw / 2
        bid = (xo // bw).astype(int) * 131 + row
        tone = ((np.sin(bid * 3.77) * 4375.5) % 1)
        lum = 0.80 + (tone - 0.5) * 0.06 + (fbm(w, h, 4 * S, seed, 3) - 0.5) * 0.08 + grain(w, h, seed, 0.02)
        mortar = ((xo % bw) < 2.2 * S) | ((yy % bh) < 2.2 * S)
        lum = np.where(mortar, 0.55 + grain(w, h, seed + 1, 0.03), lum)
        return np.dstack([lum * 0.97, lum * 0.96, lum * 0.92])
    if kind == "B8":
        split = h * 0.55 if split is None else split
        brush = ndimage.gaussian_filter(grain(w, h, seed, 1.0), [6 * S, 0.6 * S]) * 0.25
        low = (0.30 + brush * 0.4 + (fbm(w, h, 120 * S, seed + 1, 4) - 0.5) * 0.06) * lit(w, h, 0.15)
        up = 0.84 + (fbm(w, h, 80 * S, seed + 2, 5) - 0.5) * 0.07 + grain(w, h, seed + 3, 0.01)
        out = np.where((yy < split)[..., None], np.dstack([up * 0.97, up * 0.95, up * 0.88]), np.dstack([low * 0.75, low * 1.05, low * 0.92]))
        line = np.abs(yy - split) < 3 * S
        out[line] = (0.55, 0.12, 0.10)
        return out
    if kind == "B9":
        f1, f2, cid = voronoi(w, h, 3 * S, seed)
        rr = np.random.default_rng(seed + 1)
        t = rr.random(cid.max() + 1)
        lum = 0.08 + np.where(t[cid] > 0.85, 0.22, np.where(t[cid] > 0.6, 0.06, 0.0)) + grain(w, h, seed, 0.01)
        lum = lum + 0.06 * lit(w, h, 0.2) - 0.06
        return np.dstack([lum, lum, lum * 1.02])
    if kind == "B10":
        n = fbm(w, h, 60 * S, seed, 6)
        rust = np.clip((n - 0.45) * 3, 0, 1)
        pit = fbm(w, h, 2 * S, seed + 3, 2)
        lum = 0.35 + (pit - 0.5) * 0.12 + grain(w, h, seed, 0.02)
        steel = np.dstack([lum * 0.9, lum * 0.92, lum * 0.95])
        rc = np.dstack([0.42 + pit * 0.1, 0.20 + pit * 0.05, 0.10 + pit * 0.02]) * (0.9 + 0.2 * noise(w, h, 8 * S, seed + 9))[..., None]
        return steel * (1 - rust[..., None]) + rc * rust[..., None]
    raise ValueError(kind)
