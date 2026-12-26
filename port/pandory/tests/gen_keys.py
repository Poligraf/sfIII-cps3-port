#!/usr/bin/env python3 -I
"""Writes the scripted key sequence and its expectations for buttons_test.sh (both come from the one table below)."""
import json, sys
START = 1900          # the title/attract screen is up and reads the switches
HOLD, GAP = 10, 14
P1 = [("up",82,0x1),("down",81,0x2),("left",80,0x4),("right",79,0x8),("A lp",4,0x10),("B mp",5,0x20),("C hp",6,0x40),
      ("D lk",7,0x80),("E mk",8,0x100),("F hk",9,0x200)]
P2 = [("up",75,0x1),("down",78,0x2),("left",74,0x4),("right",77,0x8),("K lp",14,0x10),("L mp",15,0x20),("M hp",16,0x40),
      ("N lk",17,0x80),("O mk",18,0x100),("P hk",19,0x200)]
ev, exp, f = [], [], START
for name, sc, bit in P1:
    ev += [(f, sc, 'd'), (f + HOLD, sc, 'u')]; exp.append(dict(who="p1", name=name, bit=bit, f0=f, f1=f + HOLD)); f += HOLD + GAP
for name, sc, bit in P2:
    ev += [(f, sc, 'd'), (f + HOLD, sc, 'u')]; exp.append(dict(who="p2", name=name, bit=bit, f0=f, f1=f + HOLD)); f += HOLD + GAP
# Select = coin (I, 9)
coins = []
for who, sc in (("p1", 12), ("p2", 38)):
    ev += [(f, sc, 'd'), (f + HOLD, sc, 'u')]; coins.append(dict(who=who, key=sc, f0=f, f1=f + HOLD)); f += HOLD + GAP + 20
# Start alone: a coin, then Start
ev += [(f, 30, 'd'), (f + 40, 30, 'u')]
start_alone = dict(f0=f, f1=f + 40)
f += 100
# test menu: Start + A toggles the test switch on (A is then not a punch; Start is dead), and again off
ev += [(f, 30, 'd'), (f + 4, 4, 'd'), (f + 14, 4, 'u'), (f + 16, 30, 'u')]
shortcut_test = dict(f0=f + 4, f1=f + 14, fstart=f, fend=f + 16)
f += 60
ev += [(f, 30, 'd'), (f + 4, 4, 'd'), (f + 14, 4, 'u'), (f + 16, 30, 'u')]
shortcut_off = dict(f0=f + 4, f1=f + 14, fstart=f, fend=f + 16)
f += 60
# service coin: Start + B
ev += [(f, 30, 'd'), (f + 4, 5, 'd'), (f + 14, 5, 'u'), (f + 16, 30, 'u')]
service = dict(f0=f + 4, f1=f + 14, fstart=f, fend=f + 16)
f += 60
# quit: Start + D
QP = sys.argv[1] if len(sys.argv) > 1 else "p2"
ev += [(f, 31, "d"), (f + 6, 17, "d")] if QP == "p2" else [(f, 30, "d"), (f + 6, 7, "d")]
quit_f = f + 6
f += 40
ev.sort()
json.dump(dict(script=";".join("%d:%d:%s" % e for e in ev), buttons=exp, coins=coins, shortcut=shortcut_test, shortcut_off=shortcut_off, service=service,
               start=start_alone, quit_frame=quit_f, frames=f), sys.stdout)
