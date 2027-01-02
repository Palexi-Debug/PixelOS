# Roadmap

[Zur Startseite](../README.md) · Stand: 02.01.2027, PixelOS 1.1.1, Lifeboat-Kern „1.0“, Recovery „Update 11“

## Fertig

| Version | Inhalt |
|---|---|
| 0.1 bis 0.4 | Menü, Akku, Karte, Livebild, Fotos, Galerie, Video, USB-Speicher, interne Fotos, Selbstauslöser, Zoom, Snake. Lifeboat im Flash, Recovery-Update über die Karte |
| 0.5 | Bessere Fotos. Gut genug, die Kamera selbst ist die Grenze |
| 0.6 | Zeitraffer und Serienbild |
| 0.7 | Name, Farbe, Helligkeit, Systeminfo |
| 0.8 | Der kleine Claude mit Reaktionen und Besuchen, Silicon in den Optionen. Es hakt noch manchmal kurz, das ist in Ordnung |
| 0.9.0 | DOOM aus dem Spielemenü, Platztausch mit PixelOS |
| 0.9.1 | Tasten zuverlässiger, DOOM mit großer Schrift und Akku-Anzeige |

## Gerade im Test an der Kamera

- DOOM mit direktem Zeichnen, Zwischenbildern, FPS-Anzeige, fünf Helligkeitsstufen und neuem Bild beim Rückweg.
- Absturzbericht von Lifeboat: am PC geprüft, im Ernstfall noch nicht.

## 1.0

- **PixelOS zieht in den Flash:** gebaut (PixelOS 0.9.2, Recovery „Update 6“, Kern „1.0“). Alles ist geflasht und an der Kamera bestanden. DOOM bleibt immer auf der Karte.
  Einzelheiten: [LIFEBOAT.md](LIFEBOAT.md#pixelos-im-flash-kern-10-recovery-update-6-pixelos-ab-092).
- **DOOM-Tempo:** erledigt am 31.12.2026. An sechs festen Stellen im Mittel 68 statt 34 FPS, an der Kamera gemessen (`doom/messungen/`).
- **DOOM-Level 1 bis 9:** gebaut (`DOOM.PAK`), mit Levelwahl, Auswertung und Ende. An der Kamera bestanden: Level laden sofort.
- **DOOM-Oberfläche:** Metall-Statusleiste, FPS-Begrenzer und die Originalnamen der Schwierigkeiten an der Kamera bestanden, gut lesbar.
- **DOOM-Spielstände:** gebaut, fünf Plätze auf der Karte, Optionen bleiben gemerkt. An der Kamera bestanden.
- **Akku:** geschätzte Restlaufzeit. Die Idee war, die Leistung auszulesen und mit 500 mAh zu rechnen. Gründlich gesucht: Die Originalfirmware liest nur die Kanäle 3 (Tasten), 9 (Akkuspannung) und 11 (Referenz),
  eine Strommessung kommt in ihr nicht vor, und öffentliche Unterlagen zum Chip waren nicht zu finden. Was an den übrigen Kanälen anliegt, ist unbekannt.
  Darum hat 0.9.8 einen ganzen Akku durchgemessen: 121 Minuten bis 3,4 V, bei 500 mAh im Mittel rund 250 mA. Einige der übrigen Kanäle ändern sich beim Wechsel der Last, als Strommesser taugt keiner erkennbar.
  0.9.9 schätzt daraus die Restzeit. Offen: ob ein zweiter Durchlauf und andere Kameras dieselbe Kurve haben.
- **Memory** mit eigenen Fotos: an der Kamera bestanden, lädt schnell.
- **Kamera-Oberfläche:** neu gebaut und an der Kamera bestanden (0.9.6). Vorher verdeckten Balken 47 von 176 Zeilen, das Bild war leicht verzerrt, und beim Filmen zeigte das Display nur die Mitte.
  Palexi-Debug hat die Mischung aus Entwurf A (schlicht) und B (Camcorder beim Filmen) gewählt.
- **USB-Seite:** Bei „nur lesen“ bleibt Claude wie jetzt, bei „lesen und schreiben“ trägt er Bücher vom USB weg. An der Kamera bestanden, auch die Rückfrage beim Beenden.
- **Seite „Über PixelOS“** mit allen Mitwirkenden, als Abspann: läuft an der Kamera flüssig (0.9.5). Seit 0.9.6 langsamer, länger und am Ende mit einem großen Dank an alle, seit 0.9.7 ohne Ruckeln. An der Kamera bestanden.
- **Schutz vor Datenverlust** (aus einer Durchsicht von 0.9.3): Video bei voller Karte und Stromausfall, Rückfrage beim USB-Schreiben, Einstellungen. An der Kamera ruckelt das Video beim Sichern nicht. Volle Karte und Stromausfall sind nur am PC geprüft.
- **Datum und Uhrzeit** (Palexi-Debug, 31.12.2026): in den Optionen stellbar, im Menü zu sehen, neue Dateien bekommen das richtige Datum. An der Kamera bestanden (0.9.5), die Uhr läuft auch ausgeschaltet weiter.
  Der Chip hat eine eigene Uhr, die Sekunden seit dem 1.1.2000 zählt. An der Kamera zeigte sie 9861 Tage, das ist genau der 31.12.2026.
- **Display dimmen** nach 30 Sekunden ohne Taste, seit 1.0.9 nach 15 (Palexi-Debug, 01.01.2027), spart Akku (nicht am Kabel, bei Video und Snake). An der Kamera bestanden (0.9.5). Gemessen am 01.01.2027: Nur helles Licht kostet messbar. 96 MHz statt 144, kurze Pausen, abgeschaltete Takte und der Schlafbefehl bringen nichts.
- **Abschlusstest, Hin und zurück** (Wunsch Palexi-Debug, 31.12.2026): einmal ganz auf die Original-Firmware zurück und prüfen, dass alles wie im Laden läuft. Danach Kern, Recovery und PixelOS wieder flashen.
  Bestanden (31.12.2026): zurück mit apxtool, danach PixelOS mit der Desktop-App. Helligkeitsstufen bestanden (01.01.2027). „Backup zurück“ mit Einstellungen und internen Fotos, alle Funktionen und beide Rettungswege mit absichtlich kaputten Updates bestanden (01.01.2027). Nicht an der Kamera geprüft: eine halbe Stunde am Stück, „Akku zu leer“.
- **Anleitung beim ersten Einschalten** (Wunsch Palexi-Debug, 31.12.2026): in 0.9.10, an der Kamera bestanden (01.01.2027). Kommt nur ohne gemerkte Einstellungen, also nach dem Flashen, nicht nach einem Update.
- **Updates ohne Kabel** (Wunsch Palexi-Debug, 01.01.2027): Ab Recovery „Update 8“ reichen mehr als zwei Akkubalken. Nur „Backup zurück“ verlangt weiter das Kabel, weil es viel mehr schreibt.
- **Die App heißt PixelOS Companion** (Wunsch Palexi-Debug, 01.01.2027, App 0.5.0).
- **Bildtakt im Leerlauf senken** (Wunsch Palexi-Debug, 01.01.2027), **seit 1.0.10 wieder raus**: Es sparte laut Messung keinen Akku und sah wie ein Ruckler aus. Früher: Seit 0.9.12 zeichnet die Kamera nach 30 Sekunden ohne Taste nur noch 10 statt 20 Bilder je Sekunde.
  Das Display selbst läuft seit 0.9.13 im Leerlauf auch langsamer (Register 0Fh). An der Kamera ausprobiert: hell ist Stufe 2 von 6 die letzte ruhige, dunkel Stufe 4, die aber schon komisch aussieht. Eingebaut sind Stufe 2 und beim dunkelsten Licht Stufe 3.
- **Version 1.0:** gebaut am 01.01.2027 aus 0.9.13, neu sind nur Versionsnummer und Abspann. Die Desktop-App hat ihre eigene Versionsnummer.
- **Abschluss:** Stabilität und Wiederherstellung testen. Die [Installationsanleitung](../docs/INSTALLATION.md) steht, ist an einer zweiten Kamera aber noch nicht erprobt.

## Letzte Funktionen für die App (Wünsche Palexi-Debug, 01.01.2027, Teil für 1.0 in App 0.6.0 gebaut)

Nur in der App, für die 1.0 (Palexi-Debug, 01.01.2027), gebaut in 0.6.0, mit der echten Kamera noch nicht geprüft:

- **Die Kamera geht an:** Beim Anstecken schaltet sich die Kamera in Claudes Zimmer sichtbar ein (Startbild wie an der echten). Ihr Balken zeigt, wie viel der Karte gelesen ist. Beim Abziehen geht sie wieder aus.
- **Ladebalken beim Lesen** von Karte und Backups, mit echtem Fortschritt statt „wird gelesen …“.
- **PixelOS-Logo** (`px_logo` in `app.h`) oben links neben dem Schriftzug, auch als Symbol von Fenster und Taskleiste.

Braucht auch neuen Code auf der Kamera, kommt als Beta in die 1.1 (Palexi-Debug, 01.01.2027):

- **Backup ohne Rettungsmenü:** siehe unter 1.1. Liest den Flash nur.
- **Update ohne Rettungsmenü:** Die App legt Datei und Auftrag auf die Karte und wirft sie aus, den Rest macht die Kamera allein. Ablauf siehe unter 1.1. Der Kern wird nie beschrieben.
- **Direkt ins Rettungsmenü:** Den Punkt auf der Kamera gibt es ab 1.0.1 (`src/rescue.h`), ohne Änderung am Kern. Der Knopf in der App ist in 0.7.0, in der Anleitung zum Update.

## 1.1 (fertig am 01.01.2027)

**Zuerst: Kamera und App zusammen** (Palexi-Debug, 01.01.2027). Vorschlag für die Reihenfolge, jeder Schritt wird einzeln getestet und ist zuerst Beta:

1. **Direkt ins Rettungsmenü** (gebaut in 1.0.1, im Schlusstest an der Kamera bestanden): PixelOS lädt die Recovery aus dem Flash in den Arbeitsspeicher und startet sie, so wie es heute DOOM startet. Punkt in den Optionen. Flash wird dabei nur gelesen, der Kern bleibt, wie er ist.
2. **Gemeinsame Sprache** (gebaut in 1.0.2 und App 0.7.0, an der Kamera bestanden; erster Auftrag: Rettungsmenü öffnen; Windows seit 01.01.2027): Die App legt einen kleinen Auftrag mit Zufallsnummer auf die Karte und wirft sie aus. Die Kamera merkt das Auswerfen, erledigt den Auftrag, schreibt eine Antwort und meldet sich wieder am PC.
3. **Backup per Knopf** (gebaut in 1.0.3 und App 0.8.0, an der Kamera bestanden; Windows seit 01.01.2027): Auftrag SICHERN. Die Kamera kopiert ihren Flash in `BACKUP/NEU.TMP`, vergleicht, nennt die Datei erst dann `PIXInnnn.BIN` und meldet sich wieder. Die App holt sie an den PC. Der Flash wird nur gelesen.
4. **Update per Knopf** (gebaut in 1.0.4 und Recovery „Update 10“, an der Kamera bestanden; Windows seit 01.01.2027): PixelOS schreibt nicht selbst, sondern startet die Recovery mit dem Auftrag. Sie prüft und schreibt wie bisher und startet danach PixelOS. So bleibt es bei einem einzigen, schon geprüften Weg in den Flash.
5. **Claude im Kabel:** war in 1.0.4 und hat an der Kamera funktioniert. Seit 1.0.5 wieder raus, damit die Kamera am PC ihre Ruhe hat (Palexi-Debug, 01.01.2027).

Claude im neuen Stil ist ebenfalls in 1.0.4, der Laptop statt der Tastatur auch im Companion.

Akku, Ruckler und der Schlusstest mit allem sind erledigt. Windows und Mac sind seit 01.01.2027 die ersten Punkte von 1.2 (Palexi-Debug).

Akku sparen: Die Kamera dreht im Leerlauf mit vollem Takt leer, und die Originalfirmware hat auch keinen Schlafbefehl. 1.0.7 und 1.0.8 haben deshalb an der Akkuspannung verglichen: Pausen, 96 statt 144 MHz, abgeschaltete Takte, Schlafbefehl, langsameres Display, Licht aus. Nur weniger helles Licht spart messbar, darum dimmt es seit 1.0.9 schon nach 15 Sekunden. Der Test ist wieder raus.

- **Desktop-App schneller und sparsamer** (01.01.2027): Erledigt: nur sichtbare Bilder zeichnen, nur geänderte an die Grafik geben, im Schlaf seltener, Videos und Kopien stückweise statt ganz im Speicher. Gemessen im Leerlauf: 1,2 statt 3,0 % eines Kerns. Cache und Suche der Galerie (P2, P3) sind nicht gemessen und unverändert.
- **`main.c` aufteilen:** gebaut in 1.0.7. Aus 718 Zeilen sind 112 geworden, jeder Teil der Hauptschleife hat seine eigene Datei (`run_*.h`), der gemeinsame Zustand steht in `state.h`.
- **Ruckler messen:** Mit `tools/px_debug.py` nachsehen (`pause=`), was die kurzen Haker auslöst, und erst dann etwas ändern.
- **Hauptschleife schlafen lassen** (Versuch, spart vielleicht Akku): Sie läuft bisher ohne Pause durch. Ob der Chip einen brauchbaren Schlafmodus hat, ist offen.
- **Desktop-App** in Rust für Windows und Linux. Mac kommt später mit derselben App (Palexi-Debug, 31.12.2026: muss nicht mehr Swift sein). Teil 1 steht seit 31.12.2026 in [desktop/](../desktop/README.md): Karte oder USB-Speicher erkennen, Fotos und Videos holen, geprüfte Updates auf die Karte legen, Backups sichern. Braucht keinen Treiber. An der echten Kamera unter Linux erprobt, Fotos holen und Update auf der echten Karte noch offen.
  Teil 2 (Wunsch Palexi-Debug, 31.12.2026): **zurück zur Original-Firmware** und **Recovery und PixelOS neu flashen**. Dafür darf die App den ganzen Flash samt Kern schreiben, anders als bisher geplant.
  Regeln dafür: nur mit Backup genau dieser Kamera, vorher lesen und vergleichen, nachher prüfen, bei Abbruch wieder ansetzen können. Vorher klären: Zugriff unter Windows und macOS (`apxtool` kann bisher Linux).
  Als Beta seit 31.12.2026 drin (nur Linux, Palexi-Debug wollte es doch für 1.0). Im Abschlusstest an der echten Kamera bestanden. Unter Windows seit 01.01.2027.
  Der Akkustand fehlt noch: Im USB-Modus gibt die Kamera ihn nicht heraus.

## 1.2: Windows, Mac und mehr Kameras (Palexi-Debug, 01.01.2027)

1. **Windows:** Erkennen, Auswerfen und Aufträge (Update, Backup, Rettungsmenü) sind seit 01.01.2027 gebaut, von Palexi-Debug am echten PC mit der Kamera getestet („geht alles“). Flashen unter Windows am 01.01.2027 an derselben Kamera bestanden.
2. **Mac:** dieselbe App, gebaut am 01.01.2027 samt `.app`. Am echten Mac mit der Kamera bestanden. Flashen geht dort nicht.
   Beides kommt mit **Companion 1.1** heraus (02.01.2027), dazu Updates von GitHub, Bau-Nummer und Lizenzen. **PixelOS 1.2** kommt erst, wenn eine weitere Kamera wirklich etwas kann (Palexi-Debug).
3. **Mehr Kameras:** zuerst die **Sony WX220**, danach Canon, dann VTech (Palexi-Debug, 01.01.2027). Erst werden die Apps fertig (Palexi-Debug).

**Was zu den Kameras bekannt ist** (Claude, 01.01.2027, nach dem Hardware-Report von Palexi-Debug und GPT; die Reihenfolge darüber gilt):
  1. **Canon PowerShot SX620 HS:** Für sie gibt es laut [CHDK-Wiki](https://chdk.fandom.com/wiki/SX620HS) fertige CHDK-Fassungen für Canon-Firmware 1.00B und 1.00C. CHDK läuft von der Karte und kann eigenen C-Code starten, die Canon-Firmware bleibt. Die Kamera deshalb **nicht aktualisieren**: Canon bietet 1.1.0.0 an, dafür ist dort keine Fassung genannt. CHDK steht unter der GPL, der Code bleibt also getrennt wie bei DOOM. An Palexi-Debugs Kamera noch nichts geprüft.
  2. **Sony WX220:** stärker, aber der Weg führt über den Update-Modus am Kabel, ungetestet.
  3. **VTech Kidizoom Duo 5.0:** Chip unbekannt, keine Vorarbeit gefunden. Erst den Chip bestimmen.

- PixelOS auf einer zweiten Kamera (V-Tech) testen oder anpassen, später auch auf anderen. Am ehesten klappt es bei Geräten mit demselben Chip (JT5295): Display, Tasten und Sensor anpassen.
  Ein anderer Chip bedeutet viel mehr Arbeit. Jede Kamera braucht zuerst ein eigenes Backup.
- Die App muss die Kameratypen dann unterscheiden und nur das passende Paket anbieten.

## 1.3: mehr Spiele (Palexi-Debug, 01.01.2027)

- **Hügelrennen** (Wunsch Palexi-Debug, 01.01.2027), in der Art von „Hill Climb Racing“: Gas und Bremse, Hügel, Sprit, Münzen für bessere Teile.
- **Gläserspiel** (Wunsch Palexi-Debug, 01.01.2027), in der Art von „Drunken Goddess Reflux“: Auf dem Tisch stehen drei Gläser. Man sieht, welche drei Werte dabei sind, aber nicht, in welchem Glas welcher steckt. Vor dem Wählen darf man Karten spielen (nachsehen, tauschen, Wert senken). Der Gegner nimmt danach eines der anderen Gläser. Wer zuerst über seine Grenze kommt, verliert. Mit den Runden kommen neue Regeln dazu.
  Braucht nur wenige Tasten und kaum Rechenzeit, passt also gut auf die Kamera. Vorschlag: Zaubertränke statt Alkohol, mit Claude und Silicon am Tisch.
- Beide werden eigene Spiele mit eigenen Bildern und Namen, nichts wird aus den Vorbildern übernommen.
- **Mehr Spiele.** Welche noch, ist offen. Das Spielemenü zeigt dann, was auf der Karte liegt, statt einer festen Liste.
- **Emulatoren** als Kandidat (Wunsch Palexi-Debug, 31.12.2026): am ehesten kleine Systeme wie der Game Boy. Noch nicht geprüft, ob 4 MB RAM, 144 MHz und die Tasten reichen.

## Ohne feste Version

- „Flüssig“-Modus der Kamera: ungeprüft.
- Noch zu testen: Laden am Kabel nach der Installation, Auto-Aus nach 5 Minuten, Foto ohne Karte im Alltag.

## Bewusst nicht dabei

Ton (Lautsprecher abgetrennt), Filter, Rahmen und Sticker, selbstlaufendes DOOM.
