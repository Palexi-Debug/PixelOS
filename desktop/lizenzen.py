#!/usr/bin/env python3
"""Baut assets/LIZENZEN.txt: alle Bausteine der App mit ihren Lizenztexten. Nach jeder Aenderung an Cargo.lock neu laufen lassen."""
import hashlib, json, re, subprocess
from pathlib import Path
HIER = Path(__file__).resolve().parent
ZIELE = 'x86_64-unknown-linux-gnu x86_64-pc-windows-msvc aarch64-apple-darwin x86_64-apple-darwin'.split()
NAME = re.compile(r'(?i)^(licen[sc]e|copying|notice|unlicense|copyright)')
MIT = '''Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.'''
def cargo(*a): return subprocess.run(['cargo', *a, '--locked', '--offline'], cwd=HIER, check=True, capture_output=True, text=True).stdout
drin = set()
for z in ZIELE:
    for l in cargo('tree', '-e', 'normal', '--target', z, '--prefix', 'none', '-f', '{p}').splitlines(): drin.add(tuple(l.split()[:2]))
pakete = sorted((p for p in json.loads(cargo('metadata', '--format-version', '1'))['packages'] if p['source'] and (p['name'], 'v' + p['version']) in drin), key=lambda p: (p['name'], p['version']))
texte = {}
def dazu(name, text):
    text = '\n'.join(z.rstrip() for z in text.replace('\r\n', '\n').strip('\n').split('\n'))
    wer = texte.setdefault(' '.join(text.split()), (text, []))[1]
    if name not in wer: wer.append(name)
for p in pakete:
    name, ordner = f"{p['name']} {p['version']}", Path(p['manifest_path']).parent
    f = sorted(x for x in ordner.iterdir() if NAME.match(x.name))
    f = [x for x in f if x.is_file()] + [y for x in f if x.is_dir() for y in sorted(x.iterdir()) if y.is_file()]
    for x in f: dazu(name, x.read_text('utf8'))
    if not f:
        assert re.search(r'\bMIT\b', p['license']), name
        wer = ', '.join(re.sub(r' *<.*?>', '', a) for a in p['authors']) or f"the {p['name']} authors"
        dazu(name, f'MIT License\n\nCopyright (c) {wer}\n\n{MIT}')
for name, datei in (('PixelOS Companion', '../LICENSE'), ('apxtool', 'assets/apxtool-LICENSE'), ('Noto Sans', 'assets/NotoSans-LICENSE')): dazu(name, (HIER / datei).read_text('utf8'))
# Daran merkt der Test in src/lizenzen.rs, dass die Liste alt ist
stand = hashlib.sha256(''.join(f'{n} {v}\n' for n, v in re.findall(r'name = "(.*)"\nversion = "(.*)"\nsource', (HIER / 'Cargo.lock').read_text())).encode()).hexdigest()[:16]
aus = ['PixelOS Companion: Lizenzen', f'Stand der Bausteine: {stand}', '', 'Die App benutzt diese freien Bausteine. Dazu kommt die Standardbibliothek von Rust (MIT OR Apache-2.0).', 'Darunter stehen die Lizenztexte, jeder nur einmal.', '']
aus += [f"{p['name']} {p['version']} | {p['license']} | {p['repository'] or 'https://crates.io/crates/' + p['name']}" for p in pakete]
for t, wer in texte.values(): aus += ['', '=' * 78, 'Gilt für: ' + ', '.join(wer), '=' * 78, '', t]
z = HIER / 'assets/LIZENZEN.txt'; z.write_text('\n'.join(aus) + '\n', 'utf8')
print(len(pakete), 'Bausteine,', len(texte), 'Texte,', z.stat().st_size, 'Bytes')
