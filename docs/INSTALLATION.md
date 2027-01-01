# Installation auf einer Kamera

[Zur Startseite](../README.md)

> [!WARNING]
> Dabei wird die Originalsoftware überschrieben. Der Ablauf ist bisher an **einer** Kamera erprobt. Ohne geprüftes Backup dieser Kamera nicht weitermachen.
> Bei einem Stromausfall während des Schreibens startet die Kamera möglicherweise nicht mehr von allein.

Für reine Updates brauchst du diese Seite nicht, dafür reicht [Aktualisieren](BEDIENUNG.md#aktualisieren).

> [!TIP]
> **Der einfache Weg:** [PixelOS Companion](https://github.com/Palexi-Debug/PixelOS/releases/latest) für Windows oder Linux herunterladen, auf der Seite **Backups** auf **Kamera flashen** gehen und der App folgen. Sie macht das Backup, prüft die Kamera und fragt vor dem Schreiben noch einmal. Auch das ist eine [Beta](../desktop/README.md#kamera-flashen-beta) und erst an einer Kamera erprobt. Der Rest dieser Seite beschreibt den Weg von Hand unter Linux.

## Was du brauchst

- Eine Kamera mit der Platine `XYX-001-5295G_V03` und Display ILI9225G. Andere Platinen brauchen Anpassungen, auch wenn das Gehäuse gleich aussieht.
- Einen Linux-PC, ein USB-**Daten**kabel und eine microSD-Karte mit FAT32
- `appotech-sdk` und `apxtool`, fertig gebaut nach [Bauen](BAUEN.md)

Alle Befehle laufen im gemeinsamen Arbeitsordner, der in [Bauen](BAUEN.md#ordner-anlegen) beschrieben ist.

## 1. Originalsoftware sichern

Kamera einschalten und anstecken. Der passende Gerätename (hier `/dev/sg0`) steht rechts in der Ausgabe von:

```bash
lsscsi -g
```

Fehlt er, hilft `sudo modprobe sg`. Dann auslesen:

```bash
sudo v/bin/apxtool --device /dev/sg0 flash read backup1.bin --length 0x200000 --start-loader --payload appotech-sdk/build/flasher/flasher.bin
```

Kamera aus- und wieder einschalten, den Gerätenamen erneut prüfen und ein zweites Mal lesen, diesmal nach `backup2.bin`. Beide müssen gleich sein:

```bash
cmp backup1.bin backup2.bin && stat -c %s backup1.bin
```

Erwartet wird nur die Zahl `2097152`. Meldet `cmp` einen Unterschied, **nicht weitermachen**. Leg eine Kopie auf einem zweiten Datenträger ab.

## 2. Karte vorbereiten

```
APPS/PIXELOS.APX     (für spätere Updates)
APPS/RECOVERY.APX    (für spätere Updates)
APPS/DOOM.APX        (für DOOM)
DOOM.WAD             (für DOOM)
DOOM.PAK             (für DOOM, alle neun Level)
```

Woher die Dateien kommen, steht in [Bauen](BAUEN.md).

## 3. Flash-Abbild bauen

Das Abbild entsteht aus dem Backup **genau dieser** Kamera und passt nur zu ihr:

```bash
v/bin/python appotech-sdk/tools/spi_image.py --original backup1.bin --manifest appotech-sdk/build/lifeboat/lifeboat.manifest.json --output kern.spi.bin
```

```bash
python3 PixelOS-repo/genesis/tools/flash_image.py kern.spi.bin PIXELOS.APX RECOVERY.APX lifeboat.spi.bin
```

Das Abbild enthält Teile der Herstellersoftware. Gib es nicht weiter.

## 4. Schreiben

Die Kamera läuft noch mit der Originalsoftware und ist angesteckt. Zuerst in den Bootloader wechseln:

```bash
sudo v/bin/apxtool --device /dev/sg0 loader start
```

Dann schreiben. Das Werkzeug liest den alten Inhalt vorher nach `vor-install.bin` und prüft hinterher jeden geschriebenen Bereich:

```bash
sudo v/bin/apxtool rom-rescue --timeout 600 --payload appotech-sdk/build/flasher/flasher.bin --yes restore lifeboat.spi.bin --backup vor-install.bin
```

Kabel und Strom bis zur Fertigmeldung nicht anfassen. Danach einschalten: Lifeboat zählt herunter und startet PixelOS aus dem Flash.

## Den Lifeboat-Kern später erneuern

Das ist selten nötig. Vorher im Rettungsmenü **Backup auf Karte** wählen, denn das Abbild löscht Einstellungen und interne Fotos. Dann:

1. Kamera ausschalten, AUSLÖSER gedrückt halten, einschalten und anstecken. `lsusb` zeigt `1908:3319`.
2. Den Schreibbefehl aus Schritt 4 mit einem **neuen** Dateinamen für `--backup` ausführen, ohne `loader start`.
3. Im Rettungsmenü **Backup zurück** wählen.

## Zurück und Rettung

Zurück zur Originalsoftware geht mit demselben Schreibbefehl und dem eigenen Backup als Abbild:

```bash
sudo v/bin/apxtool rom-rescue --timeout 600 --payload appotech-sdk/build/flasher/flasher.bin --yes restore backup1.bin --backup vor-rueckweg.bin
```

In den Bootloader kommst du mit AUSLÖSER beim Einschalten, solange der Lifeboat-Kern noch startet.

> [!CAUTION]
> **Letzter Ausweg, wenn gar nichts mehr startet:** Gehäuse öffnen, USB ab, am Flash-Baustein Bein 2 und 3 kurz verbinden, USB anstecken und die Verbindung sofort wieder lösen, sobald
> `lsusb` `1908:3319` zeigt. An unserer Kamera waren danach die ersten 8 KB des Flash verändert, die Ursache ist ungeklärt. Das Zurückschreiben des Backups hat es behoben.
> Ohne geprüftes eigenes Backup nicht versuchen. Der Akku ist fest verlötet: nichts anderes kurzschließen.
