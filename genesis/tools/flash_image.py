#!/usr/bin/env python3
"""Fertiges Flash-Abbild: gepackter Kern (tools/spi_image.py aus dem SDK) + PIXELOS.APX + RECOVERY.APX in ihren Plaetzen.
Einstellungen und interne Fotos werden leer gelassen: vorher "Backup auf Karte", nachher "Backup zurueck".
Schreibt nur eine neue Datei, nie die Kamera.
Aufruf: flash_image.py KERN.spi.bin PIXELOS.APX RECOVERY.APX AUSGABE.bin"""
import argparse, hashlib, json, re, struct, zlib
from pathlib import Path

OS, SETTINGS, REC, REC_END = 0x0ac000, 0x0ff000, 0x1a0000, 0x1f0000  # wie lifeboat/slot.h und src/settings.h
p = argparse.ArgumentParser(description=__doc__)
for n in ('kern', 'pixelos', 'recovery', 'ausgabe'): p.add_argument(n, type=Path)
a = p.parse_args()
core, pixelos, recovery = (f.read_bytes() for f in (a.kern, a.pixelos, a.recovery))
load = json.loads(Path(str(a.kern) + '.json').read_text())
assert len(core) == 0x200000 and hashlib.sha256(core).hexdigest() == load['image_sha256'], 'Kern-Abbild passt nicht zur .json'
end = 0x2200 + load['load_sectors'] * 512  # davor liegen 0x2200 Byte Startcode
assert end <= OS, 'Kern zu gross: endet bei %#x' % end
version = re.search(rb'@PixelOS-Version:([!-~]{1,11})\0', pixelos)
assert version, 'kein PixelOS oder vor 0.9.2'
assert b'PIXI BIOS  LIFEBOAT' in recovery, 'keine Recovery'
image = bytearray(core)
image[OS:REC_END] = b'\xff' * (REC_END - OS)

def put(start, stop, magic, apx, text):
    assert 0 < len(apx) <= stop - start - 4096, 'Datei zu gross'
    image[start:start + 24] = struct.pack('<4sII12s', magic, len(apx), zlib.crc32(apx), text)
    image[start + 4096:start + 4096 + len(apx)] = apx

put(OS, SETTINGS, b'PXO1', pixelos, version[1])
put(REC, REC_END, b'PXR1', recovery, b'')
with a.ausgabe.open('xb') as f: f.write(image)
print('Kern bis %#x, PixelOS %s: %d von %d Byte, Recovery: %d Byte' % (end, version[1].decode(), len(pixelos), SETTINGS - OS - 4096, len(recovery)))
print(a.ausgabe, hashlib.sha256(image).hexdigest())
