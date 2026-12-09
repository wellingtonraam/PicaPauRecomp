"""Gera boxart.tga (placeholder) e tests/inputs/fase1_walk.input."""
import os, struct, tempfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
hdr = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, 64, 64, 24, 0)
px = bytearray()
for y in range(64):
    for x in range(64):
        px += bytes((40, 90, 200) if ((x // 8) + (y // 8)) % 2 == 0 else (30, 60, 150))
open(os.path.join(root, "boxart.tga"), "wb").write(hdr + px)

shot_dir = os.path.join(tempfile.gettempdir(), "picapau_shots")
ev = {}
def add(f, line): ev.setdefault(f, []).append(line)
for f in (900, 1200, 1500, 1800):
    add(f, f"{f} START"); add(f + 5, f"{f + 5} -")
for f in range(2000, 3200, 10):
    add(f, f"{f} RIGHT+C" if (f // 10) % 12 == 0 else f"{f} RIGHT")
add(3200, "3200 -")
for f in range(1800, 3300, 30):
    if f not in ev:  # SCREENSHOT has no frame of its own: anchor it with a frame line
        held = "-"
        for g in sorted(k for k in ev if k < f):
            held = ev[g][0].split(" ", 1)[1] if not ev[g][0].startswith("SCREENSHOT") else held
        add(f, f"{f} {held}")
    add(f, "SCREENSHOT " + os.path.join(shot_dir, f"w{f:05d}.png"))
with open(os.path.join(root, "tests", "inputs", "fase1_walk.input"), "w", newline="\n") as fh:
    for f in sorted(ev):
        for l in ev[f]: fh.write(l + "\n")
    fh.write("3300 -\nEXIT 0\n")
