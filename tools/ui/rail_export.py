import os, sys, json
os.environ.update({"LIGHT": "1", "REAL": "1", "PSTYLE": "P1"}); os.environ.pop("MODE", None)
sys.argv = ["x", "16", "/dev/null"]
src = open('/tmp/claude-0/sf/full2.py').read().split("# ================================================================== compose")[0]
g = {"__name__": "rl"}; exec(compile(src, "full2", "exec"), g)
L = g["L"]; Image = g["Image"]; S = g["S"]; RED = g["RED"]
import numpy as np
out = "/home/user/BETONFX/Resources/UI"
info = {}
for n, gap in ((8, 8), (16, 5), (32, 3)):
    kw = (652 - gap * (n - 1)) / n
    pad = 8
    sw, sh = int((kw + 2 * pad) * S), int((42 + 2 * pad) * S)
    strip = Image.new("RGBA", (sw, sh * 3), (0, 0, 0, 0))
    for k, (col, on) in enumerate([(RED, False), (RED, True), ((1.0, 0.72, 0.30), True)]):
        L.canvas = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
        g["step_key"](pad, pad, kw, 42, col, on)
        strip.alpha_composite(L.canvas, (0, k * sh))
    a = np.asarray(strip, np.float32) / 255
    l = (a[..., :3] @ np.array([0.2126, 0.7152, 0.0722], np.float32))[..., None]
    a[..., :3] = l + (a[..., :3] - l) * 0.78
    Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(f"{out}/stepkeys_{n}.png", optimize=True)
    info[n] = (gap, kw, pad)
print(info)
