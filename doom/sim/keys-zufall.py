#!/usr/bin/env python3
"""Tasten fuer ein Level: im Menue waehlen, dann zufaellig laufen, schiessen, Tueren oeffnen, Waffen wechseln. keys-zufall.py LEVEL SAAT BILDER"""
import random, sys
level, seed, end = map(int, sys.argv[1:4]); r = random.Random(seed * 100 + level)
t = 60; out = []
def tap(k, gap=8):
    global t
    out.append((t, k)); out.append((t + 4, '-')); t += gap
tap('S', 30); tap('S', 20)
for _ in range(level - 1): tap('R')
t += 10; tap('S'); t += 130
while t < end:
    k = r.choices(['U', 'L', 'R', 'S', 'P', 'D', 'PU', 'PL', 'PR'], [40, 12, 12, 14, 12, 3, 3, 2, 2])[0]
    if k == 'P': tap('P', 10)
    else:
        out.append((t, k)); t += r.randint(6, 60 if k == 'U' else 22); out.append((t, '-')); t += 4
print('\n'.join('%d %s' % e for e in out))
