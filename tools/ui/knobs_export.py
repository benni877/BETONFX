"""Knob filmstrips for the plugin: the same height-field knob under the same light, one frame per position.
Frames are stacked vertically; shadows are part of each frame."""
import os, sys
os.environ.update({"LIGHT": "1", "REAL": "1", "PSTYLE": "P1"})
os.environ.pop("MODE", None)
sys.argv = ["x", "16", "/dev/null"]
src = open('/tmp/claude-0/sf/full2.py').read().split("# ================================================================== compose")[0]
g = {"__name__": "kx"}; exec(compile(src, "full2", "exec"), g)
L = g["L"]; Image = g["Image"]; S = g["S"]
import numpy as np
N = 101
out = os.environ.get("EXPDIR", "/tmp/claude-0/sf/export")
for name, fn, r, frame in [("knob_big", "chicken_knob", 16, 60), ("knob_small", "small_knob", 9.5, 40)]:
    strip = Image.new("RGBA", (frame * S, frame * S * N), (0, 0, 0, 0))
    for i in range(N):
        L.canvas = Image.new("RGBA", (frame * S, frame * S), (0, 0, 0, 0))
        c = frame / 2 - 2          # a little up/left: the shadow falls down/right
        g[fn](c, c, r, i / (N - 1))
        strip.alpha_composite(L.canvas, (0, i * frame * S))
    # same overall desaturation as the panel (S1)
    a = np.asarray(strip, np.float32) / 255
    l = (a[..., :3] @ np.array([0.2126, 0.7152, 0.0722], np.float32))[..., None]
    a[..., :3] = l + (a[..., :3] - l) * 0.78
    Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).save(f"{out}/{name}.png", optimize=True)
    print(name, strip.size, "centre offset", c)
