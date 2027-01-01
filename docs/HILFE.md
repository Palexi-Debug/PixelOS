# Hilfe, wenn etwas nicht geht

[Zur Startseite](../README.md)

Fang oben an. Je weiter unten, desto größer der Eingriff.

## Ins Rettungsmenü kommen

Läuft PixelOS, geht es ab 1.0.1 über **OPTIONEN → Rettungsmenü**. Sonst so:

Beim Einschalten zählt Lifeboat 3 Sekunden herunter:

| Taste beim Herunterzählen | Wirkung |
|---|---|
| keine | PixelOS startet. Fehlt es, öffnet sich das Rettungsmenü |
| RUNTER oder POWER | Notfall-Menü aus dem festen Kern |
| eine andere Taste | normales Rettungsmenü |

Achtung: Wer den **AUSLÖSER schon beim Einschalten** hält, landet im Bootloader des Chips. Das Display bleibt dann dunkel. Der Weg ist für den PC gedacht.

## Probleme und Lösungen

| Problem | Lösung |
|---|---|
| Auf dem Display steht eine Meldung oder Nummer | [Fehlercodes](FEHLERCODES.md) |
| PixelOS fehlt oder startet nicht | `PIXELOS.APX` nach `APPS/` kopieren, Kabel anstecken, Rettungsmenü → **PixelOS-Update** |
| PixelOS stürzt ab | Rettungsmenü → **Sicher starten**: Werkseinstellungen, ohne Extras |
| „Keine Karte“ oder „Nicht lesbar“ | Karte neu einstecken. Sonst am PC prüfen, vorher Fotos sichern |
| Eine Taste spinnt | Rettungsmenü → **Diagnose**: jede gedrückte Taste leuchtet auf |
| DOOM startet nicht | `APPS/DOOM.APX` und `DOOM.WAD` müssen auf der Karte liegen. Die Meldung sagt, was fehlt |
| DOOM hat nur Level 1 | `DOOM.PAK` fehlt auf der Karte oder ist beschädigt. Neu kopieren, siehe [Bauen](BAUEN.md#doom) |
| Karte erscheint nicht am PC | Optionen → USB-Modus einschalten, Datenkabel statt reinem Ladekabel verwenden |
| Einstellungen oder interne Fotos sind weg | Rettungsmenü → **Backup zurück**, wenn vorher **Backup auf Karte** gemacht wurde |

Nach einem Absturz kann Lifeboat beim nächsten Start eine Zeile in `FEHLER.TXT` auf die Karte schreiben. Am PC ist das geprüft, im Ernstfall auf der Kamera noch nicht.

## Vorsorgen

Mach im Rettungsmenü ab und zu **Backup auf Karte** und kopiere den Ordner `BACKUP` an einen sicheren Ort. Das Backup enthält deine internen Fotos. Gib es nicht weiter.

## Die Kamera startet gar nicht mehr

Dafür brauchst du einen Linux-PC, das Werkzeug `apxtool` und ein **eigenes** Flash-Abbild dieser Kamera. Siehe [Zurück und Rettung](INSTALLATION.md#zurück-und-rettung).
