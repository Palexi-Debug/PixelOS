#!/usr/bin/env python3
"""Messung der Kamera neben den Nachbau stellen: eichen.py KAMERA.txt NACHBAU.txt"""
import re, sys
def read(f):
    chip, view = {}, {}
    for l in open(f, errors='replace'):
        x = l.strip().split('; ')
        if len(x) == 3 and x[1].endswith(' T'): chip[x[0]] = int(x[1][:-2]) * 144e6 / 32768 / int(x[2])
        m = re.match(r'(ort .*|gespielt); (\d+) Bilder; (\d+) T; (.*?) laengstes', l)
        if m:
            v = m[4].split(); view[m[1]] = {'alles': int(m[3]) / int(m[2]) / 32.768, **{v[i]: int(v[i + 1]) / int(m[2]) / 32.768 for i in range(0, len(v) - 1, 2)}}
    return chip, view
(a, va), (b, vb) = read(sys.argv[1]), read(sys.argv[2])
for k in a:
    if k in b: print('%-54s %9.2f %9.2f  %+5.0f %%' % (k, a[k], b[k], 100 * b[k] / a[k] - 100))
print('\nms je Bild (Kamera / Nachbau)')
for k in va:
    if k in vb: print('%-20s' % k, '  '.join('%s %.1f/%.1f' % (n, va[k][n], vb[k][n]) for n in va[k] if va[k][n] > .3))
