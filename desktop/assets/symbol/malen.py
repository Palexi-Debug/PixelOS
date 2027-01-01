#!/usr/bin/env python3
"""Malt das Logo von PixelOS als PNG und ICO, aus denselben Pixeln wie src/teile.rs und src/ui.rs."""
import pathlib, re, struct, zlib
hier = pathlib.Path(__file__).parent
logo = [int(x, 16) for x in re.search(r'LOGO: \[u16; 11\] = \[(.*?)\]', (hier / '../../src/teile.rs').read_text()).group(1).split(',')]
K, LEER, GRUEN, TAFEL = 20, (0, 0, 0, 0), (40, 230, 110, 255), (28, 36, 44, 255)

def farbe(x, y):
    if min(x, K - 1 - x) + min(y, K - 1 - y) < 2: return LEER
    return GRUEN if 2 <= x < 18 and 4 <= y < 15 and logo[y - 4] & 0x8000 >> (x - 2) else TAFEL

def bild(n, rand=0):
    """n mal n Pixel; passt das Raster nicht genau, wird gemittelt"""
    k, aus, fein = n - 2 * rand, bytearray(), 1 if (n - 2 * rand) % K == 0 else 8
    for y in range(n):
        aus.append(0)
        for x in range(n):
            s = [0, 0, 0, 0]
            for i in range(fein * fein):
                u, v = ((x - rand) * fein + i % fein) * K // (k * fein), ((y - rand) * fein + i // fein) * K // (k * fein)
                r, g, b, a = farbe(u, v) if 0 <= u < K and 0 <= v < K else LEER
                s = [s[0] + r * a, s[1] + g * a, s[2] + b * a, s[3] + a]
            aus += bytes([*(c // max(s[3], 1) for c in s[:3]), s[3] // (fein * fein)])
    teil = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    return b'\x89PNG\r\n\x1a\n' + teil(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + teil(b'IDAT', zlib.compress(bytes(aus), 9)) + teil(b'IEND', b'')

(hier / 'symbol.png').write_bytes(bild(1024, 92))  # Mac laesst rundherum Luft
alle = [(n, bild(n)) for n in (16, 20, 24, 32, 40, 48, 64, 256)]
kopf, daten = struct.pack('<HHH', 0, 1, len(alle)), b''
for n, d in alle:
    kopf += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(d), 6 + 16 * len(alle) + len(daten))
    daten += d
(hier / 'symbol.ico').write_bytes(kopf + daten)
