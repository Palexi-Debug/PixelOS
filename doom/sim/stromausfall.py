#!/usr/bin/env python3
"""Strom weg beim Speichern: stromausfall.py ELF KARTE ARBEITSORDNER. Ueberspeichert einen vorhandenen Stand, schneidet nach jedem Schreibschritt ab und
prueft: danach ist immer ein ganzer Stand lesbar, der alte oder der neue."""
import shutil, struct, subprocess, sys, zlib
from pathlib import Path
H = Path(__file__).resolve().parent; elf, card, work = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
def whole(f):
    if not f.exists(): return None
    b = f.read_bytes()
    if len(b) < 16: return None
    m, v, n, c = struct.unpack('<4I', b[:16]); return b[16:] if m == 0x53445850 and len(b) == 16 + n and zlib.crc32(b[16:]) == c else None
def go(name, n, old=None, left=None):
    d = work / ('schnitt-%s' % name); shutil.rmtree(d, ignore_errors=True); (d / 'DOOMSAVE').mkdir(parents=True)
    for f in ('DOOM.WAD', 'DOOM.PAK'): (d / f).symlink_to((card / f).resolve())
    if old: (d / 'DOOMSAVE/SPIEL1.SAV').write_bytes(old)
    if left: (d / 'DOOMSAVE/SPIEL1.NEW').write_bytes(left)
    (d / 'tasten').write_text('60 S\n64 -\n90 S\n94 -\n150 S\n154 -\n')
    r = subprocess.run([str(H / 'orsim'), '-lock', '-keys', str(d / 'tasten'), '-frames', '330', '-schnitt', str(n), '-poke', '300', '_g', '240', '4', elf, str(d)], capture_output=True, timeout=100)
    return r.returncode, d / 'DOOMSAVE'
_, d = go('alt', -1); old = (d / 'SPIEL1.SAV').read_bytes()
b = bytearray(old[16:]); b[16] = 77; old = struct.pack('<4I', 0x53445850, 1, len(b), zlib.crc32(bytes(b))) + bytes(b)     # am Lebenswert 77 zu erkennen
def one(n):
    rc, d = go(str(n), n, old); sav, new = whole(d / 'SPIEL1.SAV'), whole(d / 'SPIEL1.NEW'); got = sav or new
    text = 'nach Schritt %d: %s%s' % (n, 'nichts lesbar' if not got else 'alter Stand' if got[16] == 77 else 'neuer Stand', '' if rc == 9 else ' (lief durch)')
    if rc != 9: return n, not got, text
    rest = (d / 'SPIEL1.NEW').read_bytes() if (d / 'SPIEL1.NEW').exists() else None; o = (d / 'SPIEL1.SAV').read_bytes() if (d / 'SPIEL1.SAV').exists() else None
    rc, d = go('%d-danach' % n, -1, o, rest); again = whole(d / 'SPIEL1.SAV'); ok = not rc and again and again[16] != 77
    return n, not got or not ok, text + (', danach speichern geht' if ok else ', DANACH SPEICHERN GEHT NICHT')
from concurrent.futures import ThreadPoolExecutor
with ThreadPoolExecutor(6) as pool: res = list(pool.map(one, range(9)))
for _, _, t in res: print(t)
sys.exit(sum(bool(b) for _, b, _ in res))
