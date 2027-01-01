#!/usr/bin/env python3
"""Blicktabellen fuer eine Bildbreite/-hoehe erzeugen (wie R_InitTextureMapping im Original-DOOM).
gen_view_tables.py ALTE_tables.c BREITE HOEHE STATUSLEISTE PROJEKTION_Y > tables.c   (ersetzt nur die vier Blicktabellen)"""
import math, re, sys
src, W, H, BAR, PY = open(sys.argv[1]).read(), *map(int, sys.argv[2:6])
F, VIEW = 65536, H - BAR
tangent = [int(x) for x in re.findall(r'-?\d+', re.search(r'finetangent\[4096\]\s*=\s*\{(.*?)\}', src, re.S).group(1))]
centre = (W // 2) << 16
focal = (centre << 16) // tangent[2048 + 1024]
to_x = []
for t in tangent:
    if t > 2 * F: x = -1
    elif t < -2 * F: x = W + 1
    else: x = max(-1, min(W + 1, (centre - ((t * focal) >> 16) + F - 1) >> 16))
    to_x.append(x)
angles = []
for c in range(W + 1):
    i = 0
    while to_x[i] > c: i += 1
    angles.append(((i << 19) - 0x40000000) & 0xffffffff)
clip = angles[0]
exact = [int(math.atan2(W / 2 - c, W / 2) / math.pi * 2**31) for c in range(W + 1)]
exact[0], exact[W] = clip, -clip                 # Raender wie beim Zuschneiden der Waende
tables = {
    'viewangletox': ('const unsigned char' if W < 256 else 'const short', 4096, [max(0, min(W, x)) for x in to_x]),
    'xtoviewangle': ('const angle_t', W + 1, [a & 0xffffffff for a in exact]),
    'yslope': ('const fixed_t', H, [int(PY * F / abs(i - VIEW // 2 + 0.5)) for i in range(H)]),
    'distscale': ('const fixed_t', W, [round(F / abs(math.cos(a / 2**31 * math.pi))) for a in exact[:W]]),
}
for name, (ctype, n, v) in tables.items():
    assert len(v) == n
    body = '\n'.join('    ' + ','.join(str(x) + ('u' if name == 'xtoviewangle' else '') for x in v[i:i + 12]) + ',' for i in range(0, n, 12))
    src, k = re.subn(r'const \w+ ' + name + r'\[\d+\]\s*=\s*\{.*?\};', lambda m: f'{ctype} {name}[{n}] =\n{{\n{body}\n}};', src, flags=re.S)
    assert k == 1, name
src = re.sub(r'/\*VIEW .*?\*/\n', '', src)
sys.stdout.write(src)
print('clipangle', clip, file=sys.stderr)
