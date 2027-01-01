# Lifeboat, das Rettungssystem

[Zur Startseite](../README.md) · Hilfe im Alltag: [docs/HILFE.md](../docs/HILFE.md)

Stand: Kern "1.0", Recovery "Update 6" und PixelOS 0.9.2 liegen im Flash und sind an der Kamera bestanden, siehe [unten](#pixelos-im-flash-kern-10-recovery-update-6-pixelos-ab-092).
Ab hier folgen die Arbeitsnotizen in der Reihenfolge, in der alles entstanden ist.

## Ziel
Einmal ein kleines, stabiles Lifeboat in den Flash, PixelOS als Datei auf der microSD.
Updates waeren dann: Datei auf die Karte kopieren, ohne den Flash neu zu schreiben.

    Einschalten -> Lifeboat -> prueft 0:/APPS/PIXELOS.APX -> startet PixelOS
                           \-> Taste gehalten / Datei fehlt oder defekt: Recovery-Menue

Grundlage im SDK: `apx_app_check` / `apx_app_launch` (Board- und CRC-Pruefung), `tools/pack_app.py`,
Beispiel `examples/sd-boot`.

## Fakten
- Flash 2 MiB; Originalfirmware und Daten reichen im Backup bis 0x1ef000. Kein Dual-Boot mit dem Original: Installieren ersetzt es.
- Flash-Schreiben ist nicht atomar: Stromausfall dabei kann die Kamera unbootbar machen.
- Rettung dann: erzwungener BootROM (SPI-Flash beim Anstecken kurzschliessen) + `apxtool rom-rescue restore`.
  Laut SDK an einer baugleichen Referenzkamera erprobt, an unserer noch nicht.
- Ein Ausloeser-Weg in den BootROM existiert erst, wenn ein SDK-Image im Flash ueberhaupt startet.
- TinyUSB wurde laut SDK auf dieser Kameraart noch nie kalt aus dem Flash gestartet.
- Jede Kamera braucht ihr eigenes Backup; fremde Dumps nicht weitergeben.

Stand: L1-L6 erledigt. Lifeboat Alpha 3 installiert, Alpha 4 (Terminal-Stil) geflasht, danach Alpha 5 (PIXI, weniger Ruckeln). Rettung per Ausloeser beim Einschalten erprobt.

## Schritte
| Schritt | Inhalt | Schreibt in den Flash? |
|---|---|---|
| L1 | Recovery-Menue (Neustart, Safe Mode, Diagnose, Systeminfo), laeuft aus dem RAM | nein |
| L2 | PIXELOS.APX von der Karte pruefen und starten, kaputte Dateien ablehnen | nein |
| L3 | Rettungsweg ueben: Backup-Kopie auf USB-Stick, Gehaeuse auf, `rom-rescue jedec` und `verify` | nein (nur lesen) |
| L4 | Flash-Image offline packen (`tools/spi_image.py`), Bootstrap und Groesse pruefen | nein |
| L5 | Originalfirmware mit `rom-rescue restore` zurueckschreiben, um den Rueckweg zu beweisen | **ja, nur mit ausdruecklichem Ja** |
| L6 | Lifeboat installieren | **ja, nur mit ausdruecklichem Ja** |

Tasten: Taste beim Countdown = Recovery-Menue; Ausloeser beim Einschalten = BootROM (Rettung ohne Bruecke, bei uns erprobt).

## Rettung, an unserer Kamera erprobt
1. Kamera aus, USB ab. Flash-Bein 2 und 3 ueberbruecken, USB anstecken. Sobald `1908:3319 BLDR` erscheint, Bruecke sofort entfernen.
2. Erst lesen (`rom-rescue jedec`, `dump`), dann bei Bedarf `rom-rescue --yes restore <eigenes Backup> --backup <neue Datei>`.

Achtung: Bei unseren Versuchen waren danach die ersten 8 KiB des Flash veraendert (Ursache ungeklaert, die benutzten
Befehle lesen nur). `restore` hat das repariert. Ohne geprueftes Backup der eigenen Kamera nicht ueberbruecken.

## Recovery-Update (ab Kern "Alpha 6")
- Kern: am Anfang des Flash, wird von der Kamera nie beschrieben (nur per `rom-rescue` vom PC).
- Update-Platz: 0x1a0000..0x1f0000. Sektor 0 = Kopf (zuerst geloescht, zuletzt geschrieben), dahinter die .apx.
- Menue "Recovery-Update": nur mit PC am USB, liest `APPS/RECOVERY.APX`, prueft Board und CRC, Abfrage
  (Vorauswahl Nein), Fortschritt. Jeder Sektor wird zurueckgelesen.
- Start: gueltiger Platz + Taste beim Countdown = neue Recovery; Runter oder Power = immer der Kern.
  Ohne Taste startet PixelOS. Abgebrochenes Update = Platz leer, der Kern macht alles selbst.
- Bauen: `make EXAMPLE=lifeboat` (Kern), `make EXAMPLE=lifeboat RECOVERY=1` + `pack_app.py` (RECOVERY.APX).
- Ab Update 3 nimmt das Menue nur Dateien an, in denen die Recovery-Kennung steht (PIXELOS.APX wird abgelehnt).
- Grenze: es gibt keine Signatur.

## Kern "Beta" und Recovery ab "Update 4" (Update 4 an der Kamera bestanden, Kern am 31.12.2026 geflasht und bestanden)
- Ein sichtbares Menue: Taste beim Countdown = Recovery. Der Kern meldet sich nur noch als "NOTFALL"
  (RUNTER beim Countdown, leerer Update-Platz oder PixelOS zweimal hintereinander abgestuerzt).
- "Sicher starten": PixelOS mit Werkseinstellungen, ohne Timer-Licht und ohne Figur; merkt sich dabei nichts.
- "Backup zurueck": neuestes `BACKUP/PIXInnnn.BIN`, nur 0x0ff000..0x1a0000 (Einstellungen, interne Fotos), nur am Kabel,
  Abfrage mit Vorauswahl Nein, jeder Sektor zurueckgelesen. Kern und Update-Platz bleiben unberuehrt.
- Absturz: Merkzettel im SRAM (`src/session.h`); der Kern schreibt beim naechsten Start eine Zeile nach `FEHLER.TXT`.
- Flash-Abbild: `spi_image.py` (SDK) packt den Kern, `tools/flash_image.py` legt RECOVERY.APX in den Update-Platz.
  Einstellungen und Fotos sind darin leer: vorher "Backup auf Karte", nachher "Backup zurueck".
- Ab Update 5 neue Diagnose: gemalte Kamera, deren Tasten beim Druecken aufleuchten; prueft nur lesend Karte, PIXELOS.APX (ganz, mit CRC) und Flash;
  zeigt Akkuspannung, Strom, USB und einen Farbstreifen fuers Display. Heap dafuer 2 statt 4 KB (FatFs braucht hoechstens gut 1 KB auf einmal).

## PixelOS im Flash (Kern "1.0", Recovery "Update 6", PixelOS ab 0.9.2)
Gebaut am 31.12.2026. Update 6 und PixelOS 0.9.2 sind an der Kamera bestanden (mit dem Kern "Beta"). Der Kern "1.0" ist seit dem 31.12.2026 geflasht, Rücklesen gleich dem Abbild. Von Palexi-Debug an der Kamera getestet.

| Punkt | Umsetzung |
|---|---|
| Platz | `0x0ac000..0x0ff000`: ein Sektor Kopf, dahinter höchstens 328 KB (335.872 Byte). Der Kern endet bei `0x0a9000`, dazwischen 12 KB Reserve |
| Kopf | 24 Byte, little-endian: `PXO1` (PixelOS) oder `PXR1` (Recovery), Länge, CRC-32, Version (12 Byte) |
| Schreiben | Kopf zuerst löschen und zuletzt schreiben, gleiche Sektoren überspringen, jeden Sektor zurücklesen |
| Nur ein PixelOS | Die Datei auf der Karte ist nur die Quelle fürs Update |
| Erkennung | Das Menü verlangt die Kennung `@PixelOS-Version:` in der Datei. PixelOS vor 0.9.2 hat sie nicht und wird abgelehnt |
| Abbruch | PixelOS fehlt, bis das Update wiederholt ist. Das Rettungsmenü startet dann von selbst |
| Grenzen | Das Schreiben ist nur im gerade offenen Platz erlaubt. Den Kern-Bereich beschreibt die Kamera nie |
| DOOM | bleibt auf der Karte. Der Rückweg lädt PixelOS aus dem Flash, sonst von der Karte |

Platz und Kopf sind ab jetzt fest: Kern, Recovery und DOOM verlassen sich darauf.

Umstieg vom Kern "Beta": Recovery "Update 6" läuft auch mit ihm. Damit lassen sich Installieren und "PixelOS starten" ausprobieren, bevor der Kern vom PC aus erneuert wird. Von allein startet "Beta" weiter die Datei auf der Karte.

## Recovery ab "Update 11" (gebaut am 01.01.2027, an der Kamera fluessig (Palexi-Debug))
- Das Menue bewegt sich in 20 Schritten je Sekunde, auch wenn der PC die Karte hat. Nur solange er wirklich Daten uebertraegt (mehr als 64 Bloecke je Viertelsekunde), wird seltener gezeichnet. Update 9 und 10 zeichneten am PC immer nur dreimal je Sekunde.

## Recovery ab "Update 10" (gebaut am 01.01.2027, an der Kamera bestanden)
- Update per Knopf: PixelOS hinterlegt den Auftrag samt Nummer im SRAM (`src/session.h`) und startet die Recovery. Sie prüft und schreibt ohne Nachfrage, mit denselben Prüfungen wie von Hand, antwortet in `PIXELOS/ANTWORT.TXT` und startet PixelOS.
- Der Auftrag gilt genau einmal. Nach Stromausfall oder gezogener Karte kommt das normale Menü, von selbst schreibt sie dann nicht.
- Passt die Datei nicht, bleibt alles, wie es war. Die Recovery meldet den Fehler und startet PixelOS wieder.
- "Update 9" kennt den Auftrag nicht und zeigt ihr Menü; dort geht es von Hand weiter.

## Recovery ab "Update 9" (gebaut am 01.01.2027, Datum der Backups an der Kamera bestanden)
- Karte am PC: Ist das Menü offen, die Kamera am PC angemeldet und zwei Sekunden keine Taste gedrückt, geht sie in den USB-Speichermodus (lesen und schreiben). Am Ladegerät passiert nichts. Der Kern kann das nicht und bleibt, wie er ist.
- Jede Arbeit (Update, Backup, Diagnose, Start) holt die Karte vorher zurück. Hat der PC mehr als zwei Blöcke geschrieben und nicht ausgeworfen, fragt sie erst nach, Vorauswahl ZURÜCK.
- Nach dem Auswerfen bleibt die Karte in der Kamera, bis die nächste Arbeit fertig ist oder das Kabel neu steckt.
- Am PC heißt das Gerät weiter "PIXI Rettungsmenue", daran erkennt es die App.
- Backups bekommen Datum und Uhrzeit aus der Uhr im Chip (`src/rtc.h`, nur gelesen). Nie gestellt: 01.01.2026.
- Gleiche Speicheraufteilung wie PixelOS (`src/pixelos.ld`), weil der 128-KB-Bereich sonst nicht reicht.
