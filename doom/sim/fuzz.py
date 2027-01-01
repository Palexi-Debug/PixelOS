#!/usr/bin/env python3
"""Zufaellige Tasten fuer orsim: fuzz.py SAMEN BILDER > tasten.txt (startet erst ein Spiel)"""
import random, sys
r = random.Random(int(sys.argv[1])); n = int(sys.argv[2]); level = r.choice([0, 1, 2])
f = 60
def tap(k, gap=16):
    global f
    print(f, k); print(f + 4, '-'); f += gap
tap('S'); tap('S')
for _ in range(level): tap('U')
tap('S'); f += 60
while f < n:
    k = r.choices(['U', 'L', 'R', 'S', 'D', 'P', 'PL', 'PR', 'PU', 'MENU'], [40, 14, 14, 16, 5, 12, 4, 4, 2, 1])[0]
    if k == 'P': tap('P', 8)
    elif k == 'MENU':
        print(f, 'P'); print(f + 26, '-'); f += 34; tap(r.choice('UD'), 10); tap(r.choice('SSP'), 10); tap(r.choice('UDP'), 10); tap('P', 10); tap('P', 10)
    else: print(f, k); f += r.randint(4, 50); print(f, '-'); f += 1
