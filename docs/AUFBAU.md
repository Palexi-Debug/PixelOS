# Aufbau

[Zur Startseite](../README.md)

## Vom Einschalten bis zum Menü

```mermaid
flowchart TD
    A[Einschalten] --> B[BootROM im Chip]
    B -->|Auslöser gehalten| P[Bootloader für den PC]
    B --> C[Lifeboat-Kern im Flash]
    C -->|3 Sekunden ohne Taste| D{PixelOS im Flash in Ordnung?}
    C -->|Runter oder Power| N[Notfall-Menü des Kerns]
    C -->|andere Taste| R[Rettungsmenü aus dem Update-Platz]
    D -->|ja| E[PixelOS]
    D -->|fehlt| R
    D -->|beschädigt| N
    E <-->|Platztausch| F[DOOM von der Karte]
```

So arbeitet der Kern „1.0“. Der ältere Kern „Beta“ startet PixelOS noch von der Karte.

`.APX` ist das Programmformat des SDK. Vor dem Start werden Kameratyp und Prüfsumme kontrolliert. Eine Unterschrift gibt es nicht: Die Prüfung schützt vor
kaputten Dateien, nicht vor absichtlich veränderten.

## Flash (2 MB)

| Bereich | Inhalt | Wer schreibt? |
|---|---|---|
| `0x000000` – `0x0a9000` | Startbereich und Lifeboat-Kern | nur der PC |
| `0x0a9000` – `0x0ac000` | 12 KB Reserve für den Kern | nur der PC |
| `0x0ac000` – `0x0ff000` | PixelOS: 4 KB Kopf und bis zu 328 KB Programm | „PixelOS-Update“ |
| `0x0ff000` – `0x100000` | Einstellungen | PixelOS, „Backup zurück“ |
| `0x100000` – `0x1a0000` | bis zu 10 interne Fotos | PixelOS, „Backup zurück“ |
| `0x1a0000` – `0x1f0000` | Update-Platz für das Rettungsmenü | „Recovery-Update“ |

Ein Update löscht zuerst den Kopf und schreibt ihn zuletzt. Bricht es ab, gilt der Platz als leer. Dann übernimmt das Rettungsmenü, und geht ein Recovery-Update schief, der Kern. Deshalb wird er nie von der Kamera selbst überschrieben.

## Arbeitsspeicher (4 MB ab `0x02000000`)

Die Programme laufen komplett aus dem Arbeitsspeicher.

| Bereich | Größe | PixelOS | DOOM |
|---|---|---|---|
| `0x02000000` | 1536 KB | Rohbilder, Fotopuffer | Spieldaten |
| `0x02180000` | 128 KB | SDK und Grundprogramm | SDK und Grundprogramm |
| `0x02200000` | 16 KB | Stapel | Stapel |
| `0x02210000` | 64 KB | Display-Übertragung | Display-Übertragung |
| `0x02220000` | 768 KB | Programm | Bildspeicher und Daten |
| `0x022e0000` | 1152 KB | Foto- und Videopuffer | Programm |

**Platztausch:** PixelOS und DOOM passen nicht gleichzeitig hinein. Das laufende Programm lädt das andere (DOOM von der Karte, PixelOS aus dem Flash) in ein Zwischenlager im unteren Bereich, prüft es,
und ein winziges Hilfsprogramm kopiert es an seinen Platz. Das Zwischenlager fasst 516.096 Byte, größer darf eine `.APX` für den Tausch nicht werden.

## Quelltext von PixelOS (`genesis/src`)

| Datei | Aufgabe |
|---|---|
| `app.h` | alle Seiten und Tastenregeln, ohne Hardware. Hier anfangen zu lesen |
| `main.c` | Einschalten und Hauptschleife; ruft die Teile darunter der Reihe nach auf |
| `state.h` | was sich die Teile gemeinsam merken |
| `run_display.h`, `run_motion.h`, `run_keys.h`, `run_settings.h`, `run_second.h` | Bild, Bewegung, Tasten, Einstellungen, Sekundentakt |
| `run_camera.h`, `run_gallery.h`, `run_usb.h`, `run_battery.h`, `run_launch.h` | Kamera, Galerie, PC, Akku, DOOM und Rettungsmenü starten |
| `gfx.h`, `figure.h`, `claude.h` | Zeichnen, Figuren, Verhalten von Claude und Silicon |
| `camview.h`, `viewfit.h`, `overlay.h`, `enhance.h` | Livebild, Bild einpassen, Einblendungen, Fotoverbesserung |
| `video.h`, `avi_file.h`, `avi.h`, `gallery.h` | Videos aufnehmen, lesen, Galerie |
| `intern.h`, `settings.h`, `sdcard.h` | interne Fotos, Einstellungen, Karte |
| `measure.h`, `measure_dev.h` | Akku-Messung nach `AKKU.TXT` |
| `battery_time.h` | Restlaufzeit aus der Spannung, mit der Kurve aus der echten Messung |
| `order.h`, `order_dev.h` | Aufträge der App über Dateien auf der Karte |
| `backup.h`, `backup_dev.h` | Backup des ganzen Flash auf die Karte |
| `session.h` | Merkzettel im SRAM: Absturz, Übergabe eines Updates an die Recovery |
| `lcd.h`, `light.h`, `screen.h` | Display und Helligkeit |
| `date.h`, `rtc.h` | Datum rechnen, Uhr im Chip lesen und stellen |
| `snake.h`, `doom.h` | Snake, Start von DOOM |
| `pixelos.ld` | Aufteilung des Arbeitsspeichers |

## Hardware

| Teil | Angabe |
|---|---|
| Platine | `XYX-001-5295G_V03` |
| Chip | AppoTech JT5295, OpenRISC, 144 MHz (laut SDK) |
| Speicher | 4 MB RAM (laut SDK), 2 MB Flash (JEDEC `5E4015`, ausgelesen) |
| Display | ILI9225G, 220×176 |
| Bildsensor | 640×480, feste Linse |
| Tasten | 5 an einer gemeinsamen Messleitung, POWER einzeln |
| USB-Kennungen | `1908:3319` Bootloader oder eigene Software, `1908:3318` USB-Speicher |

Welche Angaben geprüft sind, steht in [genesis/HARDWARE.md](../genesis/HARDWARE.md).
