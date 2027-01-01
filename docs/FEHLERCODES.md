# Fehlermeldungen und Fehlercodes

[Zur Startseite](../README.md) · Allgemeine Hilfe: [HILFE.md](HILFE.md)

Stand: PixelOS 1.0, Recovery „Update 8“, Kern „1.0“. Such die Meldung vom Display in der passenden Tabelle.

- [Beim Einschalten](#beim-einschalten)
- [Rettungsmenü](#rettungsmenü)
- [PixelOS](#pixelos)
- [Kamera: FEHLER 1 bis 7](#kamera-fehler-1-bis-7)
- [DOOM](#doom)
- [FEHLER.TXT auf der Karte](#fehlertxt-auf-der-karte)
- [Codes im USB-Log](#codes-im-usb-log)

## Beim Einschalten

| Meldung | Bedeutung | Was tun |
|---|---|---|
| `PIXELOS FEHLT` | Im Flash liegt kein gültiges PixelOS, zum Beispiel nach einem abgebrochenen Update | Nichts drücken, das Rettungsmenü öffnet sich. Dort **PixelOS-Update** |
| `LETZTES MAL ABGESTÜRZT` | PixelOS ist beim letzten Mal abgestürzt oder hängen geblieben | Nichts, es startet normal weiter |
| **Abgestürzt** – Probier „Sicher starten“ | PixelOS ist zweimal hintereinander abgestürzt und startet deshalb nicht mehr von allein | LINKS, dann **Sicher starten**. Hilft das nicht: **PixelOS-Update** |
| `NOTFALL` oben rechts | Kein Fehler: Das ist das Menü aus dem festen Kern | – |
| Display bleibt dunkel, AUSLÖSER war gedrückt | Der Bootloader des Chips läuft | Aus- und ohne AUSLÖSER wieder einschalten |

## Rettungsmenü

### Starten

| Meldung | Bedeutung | Was tun |
|---|---|---|
| **PixelOS fehlt** – Wähl „PixelOS-Update“ | Im Flash liegt kein PixelOS | **PixelOS-Update** |
| **Start fehlt** – Bitte PixelOS neu installieren | PixelOS im Flash ist beschädigt | **PixelOS-Update** |
| **Start fehlt** – Flash nicht lesbar | Der interne Speicher antwortet nicht | Aus- und einschalten. Bleibt es dabei, ist es wahrscheinlich ein Hardwarefehler |
| **Start fehlt** – Kern-Recovery läuft weiter | Das aktualisierbare Rettungsmenü ist beschädigt, der Kern übernimmt | **Recovery-Update** |
| **Fehler** – Neustart nicht möglich | Der Neustart wurde abgelehnt | Ausschalten und einschalten |

### PixelOS-Update und Recovery-Update

| Meldung | Bedeutung | Was tun |
|---|---|---|
| **Akku zu leer** | Ohne Kabel gehen Updates nur mit mehr als zwei Balken | Kabel anstecken, nochmal |
| **Kein Strom** | „Backup zurück“ geht nur am Kabel, bis Recovery „Update 7“ auch die Updates | Kabel anstecken, nochmal |
| **Keine Karte** – oder Format nicht lesbar | Karte fehlt oder ist nicht FAT32 | Karte neu einstecken, sonst am PC prüfen |
| **Datei fehlt** | Die Datei liegt nicht in `APPS` | Den angezeigten Namen genau so auf die Karte kopieren |
| **Abgelehnt** – Datei ist zu groß | Passt nicht in den Platz | Wahrscheinlich die falsche Datei, zum Beispiel DOOM |
| **Abgelehnt** – Datei ist beschädigt | Eine Prüfsumme stimmt nicht | Datei neu kopieren und am PC richtig auswerfen |
| **Abgelehnt** – Datei ist nicht lesbar | Lesefehler der Karte | Karte neu einstecken, sonst andere Karte |
| **Abgelehnt** – Kein PixelOS oder vor 0.9.2 | Falsche Datei, oder eine PixelOS-Version, die noch nicht für den Flash gedacht ist | PixelOS ab 0.9.2 nehmen |
| **Abgelehnt** – Das ist keine Recovery | Falsche Datei | Die richtige `RECOVERY.APX` nehmen |
| **Abgelehnt** – Für ein anderes Board gebaut | Das Programm gehört zu einer anderen Kamera | Für diese Platine bauen |
| **Fehler** – Es bleibt beim alten Stand | Beim Schreiben ging etwas schief, das Alte funktioniert noch | Nochmal versuchen |
| **Fehler** – Bitte noch einmal versuchen | Beim Schreiben ging etwas schief, der Platz ist jetzt leer | Nochmal versuchen. Der Kern ist nicht betroffen |

### Backup

| Meldung | Bedeutung | Was tun |
|---|---|---|
| **Fehler** – Karte lässt sich nicht beschreiben | Schreibschutz oder Karte defekt | Andere Karte |
| **Fehler** – Karte voll oder Lesefehler | Es fehlt Platz (2 MB) oder das Lesen ging schief | Platz schaffen, nochmal |
| **Fehler** – Vergleich fehlgeschlagen | Das Backup stimmt nicht mit dem Flash überein und wurde gelöscht | Nochmal, sonst andere Karte |
| **Fehler** – Karte nicht sauber beendet | Das Ende konnte nicht sicher geschrieben werden | Backup wiederholen |
| **Kein Backup** – Nichts in BACKUP gefunden | Im Ordner `BACKUP` liegt keine `PIXInnnn.BIN` | Backup auf die Karte kopieren |
| **Abgelehnt** – Das ist kein PixelOS-Backup | Die Datei passt nicht | Eigenes Backup dieser Kamera nehmen |

### Diagnose

Orange heißt: anschauen. **kaputt** bei PixelOS bedeutet, dass das PixelOS im Flash beschädigt ist: **PixelOS-Update** machen.

## PixelOS

| Meldung | Bedeutung | Was tun |
|---|---|---|
| `BATTERIE … FEHLER` beim Start | Beim Start gab es noch keinen Messwert | Meist erscheint die Anzeige kurz danach |
| `KEINE KARTE` | Keine Karte gefunden | Karte neu einstecken |
| `NICHT LESBAR` | Karte steckt, das Format wird aber nicht erkannt | Am PC prüfen, FAT32 verwenden. Vorher Fotos sichern |
| `KARTE VOLL?`, `KARTE VOLL` | Schreiben ging nicht, meistens fehlt Platz | Platz schaffen, Karte prüfen |
| `KARTE VOLL: VIDEO GESPEICHERT` | Der Platz ging während der Aufnahme aus. Das Video bis dahin ist gespeichert | Platz schaffen |
| `KARTENFEHLER` | Die Karte hat mitten in der Aufnahme nicht mehr geantwortet. Das Video bis kurz davor ist meistens noch da | Karte fest einstecken, sonst prüfen |
| `FEHLER BEIM SPEICHERN` | Foto oder Video wurde nicht vollständig gespeichert | Nochmal, sonst Karte prüfen |
| `INTERN VOLL` | Die 10 internen Plätze sind belegt | Interne Fotos löschen oder Karte einstecken |
| `INTERN NICHT BEREIT` | Der interne Speicher antwortet nicht | Aus- und einschalten |
| `NICHT GELÖSCHT` | Löschen ging nicht | Karte prüfen, vielleicht ist sie schreibgeschützt |
| `AUFNAHME GEHT NICHT` | Das Video konnte nicht angelegt werden | Karte prüfen, neu starten |
| `KAMERAFEHLER` | Der Bildsensor fiel beim Filmen aus | Kamera-Seite verlassen und neu öffnen |
| `KODIERFEHLER` | Ein Bild ließ sich nicht umwandeln | Nochmal, sonst neu starten |

## Kamera: FEHLER 1 bis 7

Steht als `FEHLER` mit Nummer auf der Kamera-Seite.

| Nummer | Name im SDK | Bedeutung |
|---|---|---|
| **1** | `INVALID` | Ungültige Anforderung, ein Programmfehler |
| **2** | `RANGE` | Bildpuffer liegt an der falschen Stelle, ein Programmfehler |
| **3** | `BUSY` | Kamera war noch beschäftigt |
| **4** | `TIMEOUT` | Der Sensor liefert keine Bilder |
| **5** | `HARDWARE` | Der Chip meldet einen Fehler bei der Bildübertragung |
| **6** | `UNSUPPORTED` | Unbekannter Bildsensor, zum Beispiel in einer anderen Kamera |
| **7** | `NACK` | Der Sensor antwortet nicht |

**Was tun:** LINKS drücken und die Kamera neu öffnen, dann aus- und einschalten. Bei 1 und 2 bitte melden. Bleiben 4, 5 oder 7, sitzt vielleicht das Flachkabel des Sensors locker.

## DOOM

Diese Meldungen zeigt PixelOS, bevor DOOM startet:

| Meldung | Bedeutung | Was tun |
|---|---|---|
| `KEINE KARTE` | DOOM liegt immer auf der Karte | Karte einstecken |
| `APPS/DOOM.APX FEHLT AUF DER KARTE` | Programm fehlt | `DOOM.APX` nach `APPS` kopieren |
| `DOOM.WAD FEHLT AUF DER KARTE` | Spieldaten fehlen | `DOOM.WAD` direkt auf die Karte kopieren |
| `DOOM.APX IST BESCHÄDIGT` | Prüfsumme stimmt nicht | Datei neu kopieren |
| `DOOM.APX PASST NICHT` | Falsche Datei, falsche Kamera oder zu groß | Passende Version nehmen |
| `LESEFEHLER` | Karte lässt sich nicht lesen | Karte neu einstecken |

Diese zeigt DOOM selbst, auf Englisch:

| Meldung | Bedeutung | Was tun |
|---|---|---|
| `SD: …` mit `RETRYING` | Karte wird nicht erkannt, DOOM versucht es jede Sekunde neu | Karte neu einstecken |
| `NO DOOM.WAD ON CARD` | Spieldaten fehlen | `DOOM.WAD` auf die Karte kopieren |
| `CANNOT OPEN DOOM.WAD` | Datei lässt sich nicht öffnen | Karte am PC prüfen |
| `DOOM.WAD HAS THE WRONG SIZE` | Zu groß für den Arbeitsspeicher oder leer | Die passende Datei nehmen, siehe [Bauen](BAUEN.md#doom) |
| `DOOM.WAD IS NOT AN IWAD` | Keine DOOM-Spieldaten | Die passende Datei nehmen |
| `SPEICHERKARTE FEHLT ODER UNLESBAR` | Beim Levelwechsel war `DOOM.PAK` nicht lesbar, DOOM versucht es jede Sekunde neu | Karte wieder einstecken. Hilft das nicht: `DOOM.PAK` neu kopieren |
| `SD READ ERROR` | Lesefehler mitten im Laden | Karte prüfen |
| `Speichern ging nicht. Karte da?` | Karte fehlt, ist voll oder schreibgeschützt. Das Spiel läuft weiter | Karte prüfen und nochmal speichern |
| `Laden ging nicht.` | Spielstand beschädigt, Karte fehlt oder `DOOM.PAK` fehlt | Anderen Platz nehmen, Karte prüfen |
| anderer englischer Text | Fehler im Spiel, DOOM bleibt stehen | Text abschreiben und melden, dann neu starten |

Zusätze: `DISK ERROR` Lesefehler, `NOT READY` Karte antwortet nicht, `NO FILE` und `NO PATH` Datei oder Ordner fehlt, `NO FILESYSTEM` Format unbekannt, `FS ERROR` sonstiger Fehler.

## FEHLER.TXT auf der Karte

Nach einem Absturz hängt der Kern beim nächsten Start eine Zeile an `FEHLER.TXT` an, wenn eine Karte steckt. Beispiel:

```
PixelOS Build b8928ddebdb13060 abgestuerzt, 1. Mal hintereinander: haengen geblieben (Wachhund)
```

Statt „haengen geblieben“ kann dort eine Ursache mit `vector=` stehen:

| Vector | Text | Bedeutung |
|---|---|---|
| `20` | bus error | Zugriff auf eine Adresse, die es nicht gibt |
| `30`, `90` | data page fault, data TLB miss | Daten an einer gesperrten Adresse |
| `40`, `a0` | instruction page fault, instruction TLB miss | Sprung an eine gesperrte Adresse |
| `60` | alignment | Adresse ist nicht passend ausgerichtet |
| `70` | illegal instruction | Unbekannter Befehl, oft beschädigter Speicher |
| `b0` | range | Rechnung außerhalb des erlaubten Bereichs |
| `c0`, `d0`, `e0` | syscall, floating point, trap | Kommt in PixelOS normalerweise nicht vor |

Die Werte dahinter (`s20`, `s30`, `s40`, `sp`, `lr`) zeigen, wo es passiert ist. Zum Melden die ganze Zeile kopieren. Sie enthält keine persönlichen Daten.

## Codes im USB-Log

Nur zum Entwickeln. Der Programmstarter meldet `launch failed (Nummer)`, das Rettungsmenü `LB start fehler Nummer`:

| Nummer | Bedeutung |
|---|---|
| `-1` | Datei oder Flash nicht lesbar |
| `-2` | kein gültiges `.APX` oder falscher Speicherbereich |
| `-3` | für ein anderes Board gebaut |
| `-4` | Prüfsumme stimmt nicht |
| `-5` | zu groß für den Platztausch (516.096 Byte) |

Bei DOOM steht dieselbe Nummer ohne Minus hinter `PX doom fehler=`.
