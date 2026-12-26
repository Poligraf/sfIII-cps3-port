#!/usr/bin/env python3 -I
"""check_buttons.py <plan.json> <log>: checks the game's own input words against what each cabinet button should do.
Prints FAIL lines; exits 1 on any. A run with no 'test: frame' lines is a failure, not a pass."""
import json, re, sys
plan = json.load(open(sys.argv[1])); log = open(sys.argv[2]).read()
EDGE = 3     # the game reads the board's switches a frame or two late
rows = {}
for m in re.finditer(r"^test: frame (\d+) p1sw=([0-9a-f]+) p2sw=([0-9a-f]+) sys=([0-9a-f]+) credit1=(-?\d+) credit2=(-?\d+) g_no=(-?\d+)", log, re.M):
    rows[int(m.group(1))] = dict(p1=int(m.group(2), 16), p2=int(m.group(3), 16), sys=int(m.group(4), 16), c1=int(m.group(5)), c2=int(m.group(6)))
fails = []
def fail(msg): fails.append(msg); print("FAIL:", msg)
if len(rows) < plan["frames"] - 50:
    fail("only %d frames in the log (wanted about %d): the run did not finish" % (len(rows), plan["frames"])); sys.exit(1)
checked = 0
def word(r, who): return r["p1" if who == "p1" else "p2"]
for b in plan["buttons"]:
    for fr in range(b["f0"] + EDGE, b["f1"]):
        if word(rows[fr], b["who"]) != b["bit"]:
            fail("%s %s: frame %d the game's word is %04x, wanted %04x" % (b["who"], b["name"], fr, word(rows[fr], b["who"]), b["bit"])); break
    else:
        checked += 1
    other = "p2" if b["who"] == "p1" else "p1"
    if any(word(rows[fr], other) for fr in range(b["f0"], b["f1"] + EDGE)):
        fail("%s %s: the other player's word is not 0" % (b["who"], b["name"]))
    for fr in range(b["f1"] + EDGE, b["f1"] + 10):
        if word(rows[fr], b["who"]) != 0:
            fail("%s %s: still down at frame %d (%04x)" % (b["who"], b["name"], fr, word(rows[fr], b["who"]))); break
# Select = coin
for c in plan["coins"]:
    w = [word(rows[fr], c["who"]) for fr in range(c["f0"] + EDGE, c["f1"])]
    if not all(x == 0x800 for x in w): fail("%s Select: word %s, wanted 0800" % (c["who"], sorted(set(w))))
    elif rows[c["f1"] + 12]["c1"] + rows[c["f1"] + 12]["c2"] <= rows[c["f0"] - 1]["c1"] + rows[c["f0"] - 1]["c2"]: fail("%s Select: no credit" % c["who"])
    else: checked += 1
# Start alone: a coin then Start, never together
st = plan["start"]; seq = []
for fr in range(st["f0"], st["f1"] + 12):
    v = rows[fr]["p1"]
    if v & 0x800 and v & 0x1000: fail("Start: coin and Start in the same frame %d" % fr)
    for bit in (0x800, 0x1000):
        if v & bit and bit not in seq: seq.append(bit)
if seq != [0x800, 0x1000]: fail("Start alone: order of coin/Start is %s (wanted coin, Start)" % [hex(x) for x in seq])
else: checked += 1
# the shortcuts never reach the game as buttons, and kill the Start key
def no_leak(name, sc, mask):
    seen = 0
    for fr in range(sc["fstart"], sc["fend"] + 8):
        seen |= rows[fr]["p1"] & mask
    if seen: fail("%s: the game saw %04x (coin, Start or the button)" % (name, seen))
    else: return True
if no_leak("Start+A (test menu)", plan["shortcut"], 0x1810):
    if not all(rows[fr]["sys"] & 2 for fr in range(plan["shortcut"]["f1"] + 6, plan["shortcut"]["f1"] + 40)): fail("Start+A: the test switch did not go on")
    else: checked += 1
if no_leak("Start+A again (test menu off)", plan["shortcut_off"], 0x1810):
    if any(rows[fr]["sys"] & 2 for fr in range(plan["shortcut_off"]["f1"] + 6, plan["shortcut_off"]["f1"] + 40)): fail("Start+A again: the test switch did not go off")
    else: checked += 1
sv = plan["service"]
if no_leak("Start+B (service coin)", sv, 0x1820):
    if not any(rows[fr]["sys"] & 1 for fr in range(sv["fstart"], sv["fend"] + 10)): fail("Start+B: no service coin seen")
    else: checked += 1
# quit
m = re.search(r"^test: quit at frame (\d+)", log, re.M); code = re.search(r"^exit code: (\d+)", log, re.M)
if not m: fail("the quit shortcut did not end the game")
elif not plan["quit_frame"] <= int(m.group(1)) <= plan["quit_frame"] + EDGE + 1: fail("quit at frame %s, wanted about %d" % (m.group(1), plan["quit_frame"]))
elif not code or code.group(1) != "0": fail("exit code %s, wanted 0" % (code.group(1) if code else "none"))
else: checked += 1
if fails: print("%d FAILED (%d checks passed)" % (len(fails), checked)); sys.exit(1)
print("buttons ok: %d checks (20 buttons, 2 coins, Start, 3 shortcuts, quit)" % checked)
