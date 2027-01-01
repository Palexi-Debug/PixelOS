# Selbst bauen

[Zur Startseite](../README.md)

Getestet unter Linux (CachyOS). Der Chip hat einen OpenRISC-Kern und braucht einen eigenen Compiler. Das ist der aufwendigste Teil, du musst ihn aber nur einmal bauen.

## Ordner anlegen

Alles liegt nebeneinander in einem Arbeitsordner, hier `kamera/`:

```
kamera/
  PixelOS-repo/     dieses Repository
  appotech-sdk/     SDK, Stand 9d2445c
  apxtool/          USB-Werkzeug
  compilers/        Quellen des Compilers
  v/                Python-Umgebung
```

```bash
mkdir kamera && cd kamera
git clone https://github.com/Palexi-Debug/PixelOS PixelOS-repo
git clone https://github.com/matu6968/appotech-sdk && git -C appotech-sdk checkout 9d2445c
git -C appotech-sdk submodule update --init third_party/tinyusb third_party/picolibc
git clone https://github.com/matu6968/apxtool
python3 -m venv v && v/bin/pip install './apxtool[usb]' meson ninja pyelftools
```

## Compiler und Flash-Werkzeug

Folge dem Abschnitt „Build“ in `appotech-sdk/README.md`: Er nennt die genauen Quellstände für GCC und Binutils und die vier Bauschritte. Heraus kommt
`appotech-sdk/toolchain/install`. Danach noch das Schreibprogramm für den Flash bauen:

```bash
PATH=$PWD/v/bin:$PATH make -C appotech-sdk/boot
```

## SDK vorbereiten

Sieben kleine Änderungen am SDK, dann PixelOS und Lifeboat einhängen:

```bash
for p in PixelOS-repo/genesis/sdk-patches/*.patch; do patch -d appotech-sdk -p1 < "$p"; done
ln -s ../../PixelOS-repo/genesis/src appotech-sdk/examples/genesis
ln -s ../../PixelOS-repo/genesis/lifeboat appotech-sdk/examples/lifeboat
```

| Änderung | Wozu |
|---|---|
| `fatfs-uhr` | Dateien können Datum und Uhrzeit bekommen |
| `camera-rows` | Das Livebild bekommt 164 statt 176 Zeilen und bleibt unverzerrt |
| `usb-name` | Die Kamera meldet sich am PC mit eigenem Namen statt mit dem des SDK |
| `usb-auswerfen` | PixelOS erfährt, dass der PC die Karte ausgeworfen hat |
| `adc-settle` | Tasten und Akku werden erst gelesen, wenn die Messung fertig ist |
| `buttons-nearest` | es zählt die nächstgelegene Taste, dadurch werden Tasten zuverlässiger erkannt |
| `display-fast` | schnellere Umrechnung der Oberfläche fürs Display |

## PixelOS

```bash
cd appotech-sdk
PATH=$PWD/../v/bin:$PATH make EXAMPLE=genesis BUILD=build/genesis
../v/bin/python tools/pack_app.py build/genesis/genesis.manifest.json -o ../PIXELOS.APX
```

Ergebnis: `PIXELOS.APX`, gehört auf der Karte nach `APPS/` und wird im Rettungsmenü installiert. Sie darf höchstens 335.872 Byte groß sein.

Bei jeder neuen Version gehört in `desktop/NEUES.txt` ein kurzer Eintrag, den zeigt die App auf der Seite Update. `cargo test` meldet, wenn er fehlt.

## Lifeboat

Es gibt zwei Fassungen aus demselben Code, beide ebenfalls im Ordner `appotech-sdk` bauen:

```bash
PATH=$PWD/../v/bin:$PATH make EXAMPLE=lifeboat BUILD=build/lifeboat
PATH=$PWD/../v/bin:$PATH make EXAMPLE=lifeboat BUILD=build/recovery RECOVERY=1
../v/bin/python tools/pack_app.py build/recovery/lifeboat.manifest.json -o ../RECOVERY.APX
```

- `build/lifeboat` ist der feste **Kern**. Er kommt nur über den PC in den Flash, siehe [Installation](INSTALLATION.md).
- `RECOVERY.APX` ist das normale Rettungsmenü und wird von der Karte aus aktualisiert.

## DOOM

Zurück im Ordner `kamera/`:

```bash
PATH=$PWD/v/bin:$PATH make -C PixelOS-repo/doom/firmware PREFIX=$PWD/appotech-sdk/toolchain/install
v/bin/python appotech-sdk/tools/pack_app.py PixelOS-repo/doom/firmware/build/doom.manifest.json -o DOOM.APX
```

Die Spieldaten liegen nicht in diesem Repository. Passend ist `wad/doom1_e1m1.wad` (Level 1 der Shareware-Version) aus dem
[ursprünglichen DOOM-Port](https://github.com/matu6968/Action_Digital_Kids_Camera_DOOM). Auf der Karte heißt die Datei `DOOM.WAD`.

**Alle neun Level** stecken in `DOOM.PAK`. Dafür braucht es die originale Gratisversion `doom1.wad` 1.9 (MD5 `f0cefca49926d00903cf57551d901abe`, zum Beispiel aus dem Debian-Paket
`doom-wad-shareware`) und `wad/seed_doom1_e1m1_sfx.wad` aus dem ursprünglichen DOOM-Port:

```bash
python3 PixelOS-repo/doom/tools/level_pack.py --orig doom1.wad --seed seed_doom1_e1m1_sfx.wad --engine PixelOS-repo/doom/firmware/GBADoom --out DOOM.PAK
```

`DOOM.PAK` kommt direkt auf die Karte, neben `DOOM.WAD`. PixelOS prüft vor dem Start weiter auf `DOOM.WAD`, deshalb bleiben beide.

**Etwas schneller** wird DOOM mit einem Compiler, der die Mal- und Teilbefehle des Chips nutzt. Dafür `doom/toolchain-schnell/hard-mul.patch` auf GCC anwenden, nach
`doom/toolchain-schnell/install` installieren und `PREFIX` weglassen. Es geht auch ohne.

## Tests am PC

PixelOS und Lifeboat trennen Logik und Hardware, deshalb laufen Oberfläche und Regeln auch am PC. Im Ordner `PixelOS-repo/genesis`:

```bash
mkdir -p /tmp/bilder
gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined tests/host_test.c -o /tmp/host_test && /tmp/host_test /tmp/bilder
```

Der Test zeichnet dabei jede Seite als Bild nach `/tmp/bilder`. Der Lifeboat-Test prüft zusätzlich eine echte `.APX`-Datei:

```bash
gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined tests/lifeboat_test.c -o /tmp/lb_test && /tmp/lb_test ../../PIXELOS.APX /tmp/bilder
```

Der Video-Test schreibt Aufnahmen mit dem echten FatFs auf eine nachgebildete Karte, auch wenn sie voll ist oder der Strom ausfällt. Er braucht ein paar kleine JPEG-Bilder (unter 40 KB):

```bash
FF=../../appotech-sdk/third_party/fatfs
gcc -std=c11 -O2 -Wall -Wextra -fsanitize=address,undefined -DFF_CODE_PAGE=437 -isystem $FF tests/video_test.c $FF/ff.c $FF/ffunicode.c -o /tmp/video_test
truncate -s 35840000 /tmp/karte.img && mkfs.fat -F 32 -s 1 /tmp/karte.img && /tmp/video_test /tmp/karte.img /tmp/bilder BILD1.jpg BILD2.jpg
```

GitHub startet den ersten Test (`host_test.c`) bei jedem Push von selbst.

Der Kern-Simulator führt das fertige Flash-Abbild mit dem echten Maschinencode aus: Start, Updates, Stromausfälle, kaputte Dateien, Abstürze, Backup und der Wechsel zu DOOM.
Er braucht `mkfs.fat`, `mtools`, die Bibliothek `libjpeg` und für die Testfotos Python mit Pillow. Welche Dateien in `pfade.json` stehen müssen, zeigt der Anfang von `tests/kern_test.py`:

```bash
gcc -O2 -Wall -Wextra tests/kern_sim.c -o /tmp/kern_sim -ljpeg && python3 tests/kern_test.py ARBEITSORDNER
```

Für DOOM gibt es einen eigenen Prüfstand, siehe [doom/README.md](../doom/README.md#prüfstand).

Ein bestandener PC-Test ersetzt keinen Test an der Kamera. Was wo geprüft ist, steht in den [Testergebnissen](../genesis/TEST_RESULTS.md).

## Regeln fürs Repository

- Keine Flash-Abbilder, Backups, Fotos oder privaten Protokolle hinzufügen.
- Der Kern im Flash bleibt tabu: Die Kamera beschreibt ihn nie selbst.
