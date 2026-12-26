#!/usr/bin/env python3 -I
"""check_scaling.py <game.bmp> <window.bmp> <log> <W> <H> <expect: integer|fit|unsupported>
The game's own frame (what it drew) against the window's picture (what the renderer made of it)."""
import re, struct, sys
def bmp(path):
    d = open(path, 'rb').read(); off = struct.unpack('<I', d[10:14])[0]; w, h = struct.unpack('<ii', d[18:26]); bpp = struct.unpack('<H', d[28:30])[0]
    assert bpp == 32, bpp
    rows = [d[off + i * w * 4: off + (i + 1) * w * 4] for i in range(abs(h))]
    if h > 0: rows = rows[::-1]
    return w, abs(h), [[(r[x*4+2], r[x*4+1], r[x*4]) for x in range(w)] for r in rows]
gw, gh, g = bmp(sys.argv[1]); ww, wh, win = bmp(sys.argv[2]); W, H, expect = int(sys.argv[4]), int(sys.argv[5]), sys.argv[6]
log = open(sys.argv[3]).read()
m = re.search(r"^display: (\d+)x(\d+), game (\d+)x(\d+), (.*)$", log, re.M)
fails = []
def fail(t): fails.append(t); print("FAIL:", t)
if not m: fail("no display line in the log"); sys.exit(1)
print("log:", m.group(0))
if (ww, wh) != (W, H): fail("window is %dx%d, wanted %dx%d" % (ww, wh, W, H))
if (int(m.group(1)), int(m.group(2))) != (W, H): fail("the game saw the output as %sx%s" % (m.group(1), m.group(2)))
what = m.group(5)
kind = "unsupported" if what.startswith("not supported") else "integer" if what.startswith("integer") else "fit"
if kind != expect: fail("mode is %s, wanted %s" % (kind, expect))
pw, ph = [int(v) for v in re.findall(r"(\d+)x(\d+)", what)[-1]]
x0, y0 = (W - pw) // 2, (H - ph) // 2
# centred: the area outside the picture is black, and the picture's rectangle is where it says
for y in range(H):
    for x in range(W):
        if not (x0 <= x < x0 + pw and y0 <= y < y0 + ph) and win[y][x] != (0, 0, 0):
            fail("pixel (%d,%d) outside the picture rectangle %dx%d at (%d,%d) is not black" % (x, y, pw, ph, x0, y0)); sys.exit(1)
if kind == "integer":
    n = pw // gw
    if (pw, ph) != (n * gw, n * gh): fail("picture %dx%d is not %dx the game" % (pw, ph, n))
    bad = 0
    for y in range(ph):
        for x in range(pw):
            if win[y0 + y][x0 + x] != g[y // n][x // n]: bad += 1
    if bad: fail("%d pixels differ from an exact %dx%d block of the source" % (bad, n, n))
    else: print("ok: every source pixel is an exact %dx%d block, picture %dx%d centred at (%d,%d)" % (n, n, pw, ph, x0, y0))
else:
    # fit: the picture keeps the game's shape (square pixels) and the rectangle's mean difference to the source is small
    if abs(pw / ph - gw / gh) > 0.02 and "SFN_SHAPE" not in log: fail("picture %dx%d has the wrong shape (%.3f, game %.3f)" % (pw, ph, pw / ph, gw / gh))
    err = n = 0
    for y in range(0, ph, 3):
        for x in range(0, pw, 3):
            s = g[min(gh - 1, y * gh // ph)][min(gw - 1, x * gw // pw)]; p = win[y0 + y][x0 + x]
            err += sum(abs(a - b) for a, b in zip(s, p)); n += 3
    mean = err / n
    if mean > 12: fail("mean difference to the source is %.1f (a scaled picture should be close)" % mean)
    else: print("ok: fitted picture %dx%d centred at (%d,%d), mean difference to the source %.1f" % (pw, ph, x0, y0, mean))
print("%d FAILED" % len(fails) if fails else "scaling ok"); sys.exit(1 if fails else 0)
