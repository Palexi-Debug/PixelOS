# DOOM für die Kinderkamera

[Zur Startseite](../README.md) · [Tasten](../docs/BEDIENUNG.md#spiele) · [Bauen](../docs/BAUEN.md#doom)

![DOOM im Spiel, Optionen und Rückweg zu PixelOS](../docs/bilder/doom.png)

Grundlage ist [Action_Digital_Kids_Camera_DOOM](https://github.com/matu6968/Action_Digital_Kids_Camera_DOOM) von matu6968, der wiederum auf
[GBADoom](https://github.com/doomhack/GBADoom) und PrBoom aufbaut. Dort stehen auch die Einzelheiten zum Chip und zur zweiten Kamera (Silvergear), die wir hier nicht testen.

## Was bei uns anders ist

- **Volle Auflösung:** 220×176 mit 220 echten Spalten statt 120 doppelt breiten.
- **Direktes Zeichnen:** Das Level wird gleich im Farbformat des Displays gezeichnet. Ein zweites Bild und das Umrechnen entfallen.
- **Zwischenbilder:** Das Spiel rechnet weiter 35 Schritte pro Sekunde. Blick, Gegner, Waffe, Türen und Lifte werden dazwischen weich weitergeschoben (`firmware/GBADoom/source/r_smooth.c`).
- **Eigene Oberfläche:** große Schrift, deutsche Menüs, Metall-Statusleiste mit roten DOOM-Zahlen, Schlüsseln, Waffenplätzen, Akku und Blut, das mit sinkendem Leben herunterläuft, FPS-Anzeige, FPS-Begrenzer, fünf Helligkeitsstufen.
- **Platztausch mit PixelOS** in beide Richtungen, ohne Neustart.
- **Kein Ton.** Der Lautsprecher dieser Kamera ist abgetrennt.

## Tempo

Geschätzt am PC mit dem Prüfstand: 7,0 bis 10,5 ms Rechenzeit pro Bild. Braucht das Display 13 ms pro Bild, ergibt das rund 77 Bilder pro Sekunde.
Den echten Wert zeigt **OPTIONEN → FPS** auf der Kamera.

## Grenzen

- Alle neun Level der Gratisversion brauchen `DOOM.PAK` auf der Karte (`tools/level_pack.py`, im Speicher liegt immer nur ein Level). Ohne die Datei gibt es nur Level 1, danach geht es zurück zu PixelOS.
- Spielstände und Einstellungen liegen in `DOOMSAVE` auf der Karte (`p_saveg.c`, `plat_files.c`), mit Prüfsumme und sicher gegen Stromausfall.
  Ändern sich in einer neuen Fassung die gespeicherten Strukturen, startet ein alter Stand sein Level von vorn, mit Waffen, Munition und Leben.
- `DOOM.APX` darf höchstens 516.096 Byte groß sein, sonst passt sie nicht durch den Platztausch.

## Prüfstand

`sim/orsim.c` führt das echte Kameraprogramm am PC aus, zählt Rechenschritte und speichert Bilder. Die Zeiten sind Schätzungen, weil die Wartezeiten des Speichers angenommen sind.
`sim.sh` erwartet den Compiler unter `doom/toolchain/install`, ein Link auf `appotech-sdk/toolchain/install` genügt. `KARTE` ist ein Ordner mit dem Inhalt der Speicherkarte, also mindestens `DOOM.WAD`, für alle Level auch `DOOM.PAK`.

```bash
sim/sim.sh
sim/orsim -lock -frames 600 -keys sim/keys-tour.txt -dump BILDER 200 600 50 sim/build/doom-sim.elf KARTE
```

| Werkzeug | Zweck |
|---|---|
| `sim/vergleich.sh` | neue gegen alte Fassung: gleiche Bilder, wie schnell? |
| `sim/fuzz.py` | erzeugt Zufallstasten für lange Läufe |
| `sim/hot.py` | zeigt, welche Programmzeilen die meiste Zeit kosten |
| `tools/swap_test.py` | prüft, ob der Platztausch in den Speicher passt |
| `tools/tests/buttons_test.c` | prüft die Tastenerkennung |

## Lizenz

GPL v2, siehe [LICENSE](LICENSE). Das SDK unter `firmware/sdk` steht unter MIT. Wer `DOOM.APX` weitergibt, muss auch diesen Quelltext anbieten.
Die Spieldaten gehören id Software und sind nicht Teil dieses Repositorys.

## Messungen
Kurzfassung, wie DOOM auf 70 FPS kam: [70-FPS.md](70-FPS.md).

Werte von der echten Kamera, Vergleich mit dem Nachbau und die gefundenen Bremsen: [messungen/README.md](messungen/README.md).
