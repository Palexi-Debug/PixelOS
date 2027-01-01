#!/usr/bin/env python3
"""Nachgemachte Kamera fuer die Flash-Seite der Desktop-App. Spricht wie der Helfer der App (src/leitung.rs), dahinter laeuft das echte
Flash-Programm des SDK (boot/flasher.c) mit dessen Modell von Flash und Chip. Fasst keine echte Kamera an.
Benutzen (Debug-Bau der App):  PIXELOS_FLASH_HELFER="python3 tests/kamera_nachbau.py SDK FLASH.bin" pixelos-desktop
FLASH.bin ist der Speicher der Kamera und wird veraendert, also immer eine Kopie nehmen.
Umgebung: NACHBAU_ART=lader (Kamera ist schon im Bootloader), NACHBAU_SCHNITT=n (beim n-ten Loeschen/Schreiben reisst das Kabel),
NACHBAU_BLEIBT=1 (und kommt erst beim naechsten Start wieder), NACHBAU_BREMSE=ms je Schreibvorgang."""
import ctypes, os, struct, subprocess, sys, tempfile, time
from pathlib import Path

SDK, FLASH = Path(sys.argv[1]), Path(sys.argv[2])
SIZE = 0x200000
nor = FLASH.read_bytes(); assert len(nor) == SIZE
with tempfile.TemporaryDirectory(prefix='kamera-nachbau-') as d:
    so = Path(d) / 'modell.so'
    subprocess.run(['cc', '-std=gnu11', '-O2', '-fPIC', '-shared', '-DFLASHER_HOST', str(SDK / 'boot/flasher.c'), str(SDK / 'tests/flasher_model.c'), '-o', str(so)], check=True)
    lib = ctypes.CDLL(str(so))
lib.model_nor.restype = ctypes.c_void_p
lib.model_wdt.restype = ctypes.c_uint32
lib.model_set_sram_window.argtypes = [ctypes.c_void_p, ctypes.c_uint64]
lib.model_call.argtypes = [ctypes.c_void_p]
lib.model_reset()
ctypes.memmove(lib.model_nor(), nor, SIZE)
sram = ctypes.create_string_buffer(0x2000); lib.model_set_sram_window(ctypes.addressof(sram), 0x2000)
programm = (SDK / 'build/flasher/flasher.bin').read_bytes()

start = nor[4:8] == b'BLDR' and nor[2:4] == b'\2\0' and nor[510:512] == b'\x55\xaa'
art = 2 if os.environ.get('NACHBAU_ART') == 'lader' or not start else 0 if nor[0xac000:0xac004] == b'PXO1' else 1
schnitt = int(os.environ.get('NACHBAU_SCHNITT', 0)); bleibt = 'NACHBAU_BLEIBT' in os.environ; bremse = float(os.environ.get('NACHBAU_BREMSE', 0)) / 1000
fort = vorgaenge = 0

def weg(runden):
    global fort
    fort = runden
    ctypes.memset(sram, 0, 0x2000)

def befehl(cdb, hin, lesen):
    global art, schnitt, vorgaenge
    if fort: return 1, b'Kabel ab'
    if cdb[0] == 0xda:
        if art != 1: return 1, b'kein Original'
        art = 2; weg(4); return 0, b''
    f, ort, ruf = struct.unpack_from('<III', cdb, 1)
    if cdb[0] != 0xcb or f != 0x102620 or art != 2 or ort < 0x2000 or ort + max(len(hin), lesen) > 0x4000: return 1, b'verboten'
    if hin: ctypes.memmove(ctypes.addressof(sram) + ort - 0x2000, hin, len(hin))
    if ruf != 0xffffffff:
        assert sram.raw[:len(programm)] == programm, 'falsches Flash-Programm geladen'
        if struct.unpack_from('<I', sram, ort - 0x2000 + 8)[0] in (2, 3):
            vorgaenge += 1
            if vorgaenge == schnitt: weg(1 << 30 if bleibt else 5); return 1, b'Kabel ab'
            time.sleep(bremse)
        lib.model_call(ctypes.addressof(sram) + ort - 0x2000)
        assert lib.model_wdt() == 0, 'Uhr des Bootloaders laeuft noch'
    return 0, sram.raw[ort - 0x2000:ort - 0x2000 + lesen]

ein, aus = sys.stdin.buffer, sys.stdout.buffer
aus.write(b'PXHELFER1'); aus.flush()
try:
    while (was := ein.read(1)) in (b'S', b'B'):
        if was == b'S':
            if fort: fort -= 1
            r = 0, bytes([0 if fort else art])
        else:
            k = ein.read(24); n, lesen = struct.unpack_from('<II', k, 16)
            r = befehl(k[:16], ein.read(n), lesen)
        aus.write(struct.pack('<BI', r[0], len(r[1])) + r[1]); aus.flush()
finally:
    neu = ctypes.string_at(lib.model_nor(), SIZE)
    if neu != nor: FLASH.write_bytes(neu)
    print('Nachbau: %d Vorgaenge, %s' % (vorgaenge, 'veraendert' if neu != nor else 'unveraendert'), file=sys.stderr)
