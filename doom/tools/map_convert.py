#!/usr/bin/env python3
"""Karten aus dem Original-Format (id, 1993) in das vorberechnete Format von GBADoom umrechnen, und zurueck.
Nur Karten; Grafiken bleiben, wie sie sind. Selbsttest: map_convert.py --test VERARBEITET.wad (hin und zurueck, Byte fuer Byte)."""
import struct, sys

LUMPS = ['THINGS','LINEDEFS','SIDEDEFS','VERTEXES','SEGS','SSECTORS','NODES','SECTORS','REJECT','BLOCKMAP']

def read_wad(path):
    d = open(path, 'rb').read()
    magic, n, o = struct.unpack_from('<4sii', d, 0)
    assert magic in (b'IWAD', b'PWAD') and o + 16 * n <= len(d), 'kein WAD'
    out = []
    for i in range(n):
        p, s, nm = struct.unpack_from('<ii8s', d, o + 16 * i)
        assert s == 0 or (p >= 0 and s > 0 and p + s <= len(d)), 'Eintrag ausserhalb der Datei'
        out.append((nm.split(b'\0')[0].decode('ascii').upper(), d[p:p + s]))
    return out

def write_wad(path, lumps):
    body, table, pos = [], [], 12
    for name, data in lumps:
        pad = -pos % 4
        body.append(b'\0' * pad); pos += pad
        table.append(struct.pack('<ii8s', pos, len(data), name.encode())); body.append(data); pos += len(data)
    pad = -pos % 4
    open(path, 'wb').write(struct.pack('<4sii', b'IWAD', len(lumps), pos + pad) + b''.join(body) + b'\0' * pad + b''.join(table))

def level(lumps, name):
    k = [n for n, _ in lumps].index(name)
    got = lumps[k + 1:k + 11]
    assert [n for n, _ in got] == LUMPS, [n for n, _ in got]
    return dict(got)

def recs(fmt, data):
    assert len(data) % struct.calcsize(fmt) == 0, (fmt, len(data))
    return list(struct.iter_unpack(fmt, data))

def texture_names(lumps):
    t = dict(lumps)['TEXTURE1']; n, = struct.unpack_from('<i', t, 0)
    return [t[o:o + 8].split(b'\0')[0].upper() for o in struct.unpack_from('<%di' % n, t, 4)]

LINE, SEG = '<4iI2i2H4iHhhh', '<4iiIHHHH'
F = 65536
def u32(v): return v & 0xffffffff

def to_fast(m, texnames):
    v = recs('<hh', m['VERTEXES']); lines = recs('<HHHhhHH', m['LINEDEFS']); sides = recs('<hh8s8s8sh', m['SIDEDEFS'])
    def tex(raw):
        n = raw.split(b'\0')[0].upper()
        if n[:1] == b'-' or not n: return 0
        if n not in texnames: raise SystemExit('Textur fehlt: %r' % n)
        return texnames.index(n)
    o = dict(m)
    o['VERTEXES'] = b''.join(struct.pack('<ii', x * F, y * F) for x, y in v)
    o['SIDEDEFS'] = b''.join(struct.pack('<6h', a, b, tex(t), tex(bo), tex(mi), s) for a, b, t, bo, mi, s in sides)
    out = []
    for i, (a, b, flags, special, tag, s0, s1) in enumerate(lines):
        (x1, y1), (x2, y2) = v[a], v[b]
        dx, dy = x2 - x1, y2 - y1
        slope = 1 if not dx else 0 if not dy else 2 if (dy > 0) == (dx > 0) else 3
        out.append(struct.pack(LINE, x1*F, y1*F, x2*F, y2*F, i, dx*F, dy*F, s0, s1,
                               max(y1, y2)*F, min(y1, y2)*F, min(x1, x2)*F, max(x1, x2)*F, flags, special, tag, slope))
    o['LINEDEFS'] = b''.join(out)
    out = []
    for a, b, ang, ln, side, off in recs('<HHhHhh', m['SEGS']):
        l = lines[ln]; sn = l[5 + side]; other = l[5 + (side ^ 1)]
        front = sides[sn][5]
        back = sides[other][5] if (l[2] & 4) and other != 0xffff else 0xffff
        out.append(struct.pack(SEG, v[a][0]*F, v[a][1]*F, v[b][0]*F, v[b][1]*F, off*F, u32(ang*F), sn, ln, front, back))
    o['SEGS'] = b''.join(out)
    return o

def to_original(m, texnames):
    v = [(x // F, y // F) for x, y in recs('<ii', m['VERTEXES'])]
    where = {}
    for i, p in enumerate(v): where.setdefault(p, i)
    o = dict(m)
    o['VERTEXES'] = b''.join(struct.pack('<hh', *p) for p in v)
    name = lambda i: (texnames[i] if i else b'-').ljust(8, b'\0')
    o['SIDEDEFS'] = b''.join(struct.pack('<hh8s8s8sh', a, b, name(t), name(bo), name(mi), s) for a, b, t, bo, mi, s in recs('<6h', m['SIDEDEFS']))
    L = recs(LINE, m['LINEDEFS'])
    o['LINEDEFS'] = b''.join(struct.pack('<HHHhhHH', where[l[0]//F, l[1]//F], where[l[2]//F, l[3]//F], l[13], l[14], l[15], l[7], l[8]) for l in L)
    out = []
    for x1, y1, x2, y2, off, ang, sn, ln, fr, ba in recs(SEG, m['SEGS']):
        side = 0 if L[ln][7] == sn else 1
        out.append(struct.pack('<HHHHhh', where[x1//F, y1//F], where[x2//F, y2//F], ang >> 16, ln, side, off // F))
    o['SEGS'] = b''.join(out)
    return o

if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--test':
        lumps = read_wad(sys.argv[2]); tn = texture_names(lumps); bad = 0
        for name in [n for n, _ in lumps if len(n) == 4 and n[0] == 'E' and n[2] == 'M']:
            m = level(lumps, name); r = to_fast(to_original(m, tn), tn)
            for k in LUMPS:
                same = r[k] == m[k]; bad += not same
                print(name, k, len(m[k]), 'gleich' if same else 'ANDERS an Byte %d' % next((i for i, (a, b) in enumerate(zip(r[k], m[k])) if a != b), -1))
        sys.exit(bad != 0)
    raise SystemExit(__doc__)
