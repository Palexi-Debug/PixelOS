#!/usr/bin/env python3
"""Prueft am PC den Platztausch: swap_test.py LAUFEND.elf NEU.apx  (rechnet apx_app_launch nach: Fussabdruck, Zwischenlager, Endbild)"""
import struct, subprocess, sys, zlib, os
nm = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../toolchain/install/bin/or1k-appotech-elf-nm')
elf, apx = sys.argv[1:3]
sym = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.check_output([nm, elf], text=True).splitlines() if len(l.split()) == 3}
g = lambda n: sym.get(n, 0)
foot = [(0x02180000, 0x021a0000), (g('__stack_bottom'), g('__stack_top'))]
for n in ('__display_dma', '__extra_ram', '__large_buffer'):
    if g(n + '_end') > g(n + '_start'): foot.append((g(n + '_start'), g(n + '_end')))
if g('__codec_ram_used_end') > 0x022e0000: foot.append((0x022e0000, g('__codec_ram_used_end')))
foot.sort()
# alles, was das laufende Programm an Code und Daten belegt, muss im Fussabdruck liegen (ausser dem Datei-Zwischenspeicher)
sizes = subprocess.check_output([nm, '-S', elf], text=True).splitlines()
out = [l for l in sizes if len(l.split()) == 4 and 0x02000000 <= int(l.split()[0], 16) < 0x02400000
       and not any(a <= int(l.split()[0], 16) and int(l.split()[0], 16) + int(l.split()[1], 16) <= b for a, b in foot)]
d = open(apx, 'rb').read(); h = struct.unpack_from('<6I', d, 0); nw, ns = h[4], h[5]
win = [struct.unpack_from('<2I', d, 96 + 8 * i) for i in range(nw)]; seg = [struct.unpack_from('<5I', d, 96 + 8 * nw + 20 * i) for i in range(ns)]
mem = bytearray(b'\xa5' * 0x400000); B = 0x02000000; stage = B; jobs = []; zero = []
for base, length in win:
    x, end = base, base + length
    while x < end:
        inside, piece = 0, end
        for a, b in foot:
            if a <= x < b: inside, piece = 1, min(b, end); break
            if x < a < piece: piece = a
        if inside: zero.append((x, piece - x))
        else: mem[x - B:piece - B] = bytes(piece - x)
        for a, n, m, crc, off in seg:
            f, t = max(a, x), min(a + n, piece)
            if f >= t: continue
            data = d[off + f - a:off + t - a]
            if inside:
                mem[stage - B:stage - B + len(data)] = data; jobs.append((f, stage, len(data))); stage += (len(data) + 3) & ~3
            else: mem[f - B:t - B] = data
        x = piece
assert stage <= 0x0207e000, 'Zwischenlager voll: %d' % (stage - B)
for a, n in zero: mem[a - B:a - B + n] = bytes(n)
for t, f, n in jobs: mem[t - B:t - B + n] = mem[f - B:f - B + n]
for a, n, m, crc, off in seg:
    assert zlib.crc32(mem[a - B:a - B + n]) == crc
    assert not any(mem[a - B + n:a - B + m])
print('ok: %d von %d Byte im Zwischenlager, %d+%d Auftraege' % (stage - B, 0x7e000, len(zero), len(jobs)))
print('ausserhalb des Fussabdrucks:', [l.split()[3] for l in out] or 'nichts')
