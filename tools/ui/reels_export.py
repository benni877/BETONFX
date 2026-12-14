import os, sys, math
os.environ.update({"LIGHT": "1", "REAL": "1", "PSTYLE": "P1"}); os.environ.pop("MODE", None)
sys.argv = ["x", "16", "/dev/null"]
src = open('/tmp/claude-0/sf/full2.py').read().split("# ================================================================== compose")[0]
g = {"__name__": "rx"}; exec(compile(src, "full2", "exec"), g)
Image = g["Image"]; S = g["S"]
N = 24
out = "/tmp/claude-0/sf/export"
for name, pack in [("reel_full", 27), ("reel_empty", 19)]:
    fs = 74
    strip = Image.new("RGBA", (fs * S, fs * S * N), (0, 0, 0, 0))
    for i in range(N):
        img = Image.new("RGBA", (fs * S, fs * S), (0, 0, 0, 0))
        g["reel"](img, fs * S / 2, fs * S / 2, 33, pack, i * (2 * math.pi / 3) / N, S)
        strip.alpha_composite(img, (0, i * fs * S))
    strip.save(f"{out}/{name}.png", optimize=True); print(name, strip.size)
