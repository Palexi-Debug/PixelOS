#!/usr/bin/env python3
"""Baut das Paket, mit dem die Desktop-App eine Kamera flasht: Flash-Programm, Kern, PixelOS und Recovery in einer Datei.
Herstellersoftware ist nicht darin, die nimmt die App aus dem Backup der Kamera.
Aufruf (im SDK-Ordner oder mit PYTHONPATH=apxtool/src):
  flash_paket.py --flasher build/flasher/flasher.bin --kern build/lifeboat/lifeboat.manifest.json --pixelos PIXELOS.APX --recovery RECOVERY.APX --version 1.0 -o PixelOS-1.0.PXF
Format (alles little endian): "PXFLASH1", Version (16 Byte), Startadresse, Anzahl, dann je Teil Name (8), Laenge, CRC32, zum Schluss die Teile
hintereinander und SHA-256 ueber alles davor."""
import argparse, hashlib, re, struct, sys, zlib
from pathlib import Path
from apxtool.sdk import load_manifest
from apxtool.spi_boot import LOAD_BASE, MAX_LOAD_END, PREFIX_SIZE

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
for n in ('flasher', 'kern', 'pixelos', 'recovery'): p.add_argument('--' + n, type=Path, required=True)
p.add_argument('--version', required=True); p.add_argument('-o', '--output', type=Path, required=True)
a = p.parse_args()

manifest, segments = load_manifest(a.kern)
entry = manifest['spi_entry']
# wie build_image im apxtool, nur ohne Zusatzteile: unser Kern hat keine
assert min(s for s, _ in segments) == LOAD_BASE and all(s + len(d) <= MAX_LOAD_END for s, d in segments), 'Kern passt nicht in das Startfenster'
assert entry % 4 == 0 and any(s <= entry < s + len(d) for s, d in segments), 'Startadresse liegt ausserhalb'
size = (max(s + len(d) for s, d in segments) - LOAD_BASE + 511) & ~511
kern = bytearray(size)
for s, d in segments: kern[s - LOAD_BASE:s - LOAD_BASE + len(d)] = d
assert PREFIX_SIZE + size <= 0x0ac000, 'Kern ragt in den Platz von PixelOS'
flasher, pixelos, recovery = (f.read_bytes() for f in (a.flasher, a.pixelos, a.recovery))
assert 0 < len(flasher) <= 0xf00 and b'PIXI BIOS  LIFEBOAT' in kern and b'PIXI BIOS  LIFEBOAT' in recovery and re.search(rb'@PixelOS-Version:[!-~]{1,11}\0', pixelos)
version = a.version.encode('ascii'); assert 0 < len(version) < 16

teile = [(b'FLASHER', flasher), (b'KERN', bytes(kern)), (b'PIXELOS', pixelos), (b'RECOVERY', recovery)]
aus = b'PXFLASH1' + struct.pack('<16sII', version, entry, len(teile)) + b''.join(struct.pack('<8sII', n, len(d), zlib.crc32(d)) for n, d in teile) + b''.join(d for _, d in teile)
aus += hashlib.sha256(aus).digest()
with a.output.open('xb') as f: f.write(aus)
print(a.output, len(aus), 'Byte, Kern', manifest['build_id'], hashlib.sha256(aus).hexdigest())
