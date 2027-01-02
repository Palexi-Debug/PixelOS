# PixelOS Companion

Die App für den PC: Fotos und Videos von der Kamera holen, Updates auf die Karte legen, Backups sichern.
In Rust geschrieben, mit eigenem Fenster, ohne Browser. Für Windows, Linux und Mac (nur Apple-Chip), alle drei mit der echten Kamera erprobt.

![Startseite: Claudes Zimmer](../docs/bilder/desktop.png)

## Starten

- **Fertig:** Programm aus dem letzten Lauf von „Desktop-App“ unter *Actions*. Unter Windows fragt das System beim ersten Start nach, weil es nicht signiert ist.
- **Mac:** aus dem letzten Lauf von „Mac-App“. Entpacken und **PixelOS Companion** in den Ordner *Programme* ziehen. Beim ersten Start blockt macOS sie, weil sie nicht von Apple geprüft ist: Meldung schließen, dann *Systemeinstellungen, Datenschutz & Sicherheit, „Dennoch öffnen“*.
- **Selbst bauen:** `cargo run --release` in diesem Ordner, mit aktuellem Rust.

## Was sie kann

| Seite | |
|---|---|
| **Start** | Claudes Zimmer. Beim Anstecken geht die Kamera dort an, und ihr Balken zeigt, wie viel der Karte schon gelesen ist. Claude zeigt, was gerade passiert: fängt Fotos und bringt sie zum Rechner, tippt beim Update, stellt Backups ins Regal. Kamera, Bildschirm, Regal und Claude lassen sich anklicken |
| **Fotos** | Alle Aufnahmen nach Tagen, auch die schon geholten. Videos laufen direkt in der App. Einzeln, mehrere oder alle neuen holen |
| **Update** | Oben wählst du PixelOS, Recovery oder DOOM. Liegt neben der App eine neuere Version, steht sie gleich bereit, ein gelber Punkt weist darauf hin. Prüft eine `.APX` für PixelOS, Recovery oder DOOM vollständig, legt sie auf die Karte und hebt die alte mit Version im Namen als Reserve auf. Hast du eine neue Datei neben die App gelegt, findet sie „Nach Updates suchen“ ohne Neustart. Darunter steht, was in jeder Version neu ist und was davon die Karte noch nicht hat. Eingespielt wird sie danach an der Kamera im Rettungsmenü. Wie das geht, zeigt die Anleitung Schritt für Schritt: nach dem Kopieren von selbst, sonst über den Knopf |
| **Backups** | Sichert `PIXInnnn.BIN` von der Karte an den PC und zeigt, ob Original-Firmware oder PixelOS darin steckt. Ein Balken zeigt, wie weit das Lesen ist |
| **Kamera flashen** (Beta, über Backups) | Bringt PixelOS auf eine Kamera mit Original-Firmware und auch wieder zurück. Linux und Windows, siehe unten |
| **Optionen** | Ordner für Fotos und Backups, neue Aufnahmen von selbst holen, Claude ruhig stellen, Anleitung nach dem Kopieren abschalten. Daneben die Versionen von App, PixelOS, Recovery und DOOM |

Steckt die Kamera im USB-Modus am PC, öffnet die App sie von selbst (Windows und der Mac machen das meist schon selbst). Nach dem Auswerfen bleibt sie zu, bis du sie neu ansteckst oder auf „Öffnen“ klickst. Bei anderen Karten, etwa im Kartenleser, erscheint nur der Knopf.

**Rettungsmenü per Klick** (Beta, ab PixelOS 1.0.2): In der Anleitung nach dem Kopieren eines Updates öffnet ein Knopf das Rettungsmenü auf der Kamera. Dafür muss sie im USB-Modus auf „Lesen und schreiben“ stehen. Klappt es nicht, zeigt die Anleitung den Weg mit HOCH.

**Backup per Klick** (Beta, ab PixelOS 1.0.3): „Backup machen“ auf der Seite Backups. Die Kamera sichert ihren ganzen Speicher als neue Datei auf die Karte und vergleicht sie, danach holt die App sie an den PC. Der Speicher wird dabei nur gelesen. Kabel und Karte bleiben drin.

**Update per Klick** (Beta, ab PixelOS 1.0.4 und Recovery „Update 10“): In der Anleitung nach dem Kopieren startet „Jetzt installieren“ das Update. Die Kamera prüft, schreibt und meldet sich mit der neuen Version zurück. Mit einer älteren Recovery zeigt die Anleitung den Weg von Hand.

Tasten auf der Fotoseite: Pfeile blättern, Leertaste wählt aus. Dateien lassen sich ins Fenster ziehen.

Hat er nichts zu tun, macht Claude dasselbe wie auf der Kamera: Kaffee, Grübeln, Fotos, Programmieren, Papierflieger, die Katze, die Schlange. Nach einer Minute ohne Maus und Tasten schläft er mit Mütze ein. Mit der Maus lässt er sich hochheben, herumtragen und werfen. Wer ihn oft schnell anklickt, findet noch etwas.

![Fotoseite](../docs/bilder/desktop-fotos.png)

![Anleitung für Updates](../docs/bilder/desktop-anleitung.png)

## Kamera flashen (Beta)

> [!WARNING]
> Bisher an einer einzigen echten Kamera erprobt, in beide Richtungen. Das Weitermachen nach einem Abbruch kennt die App nur von der nachgemachten Kamera. Im schlimmsten Fall startet die Kamera nicht mehr und muss aufgeschraubt werden.

1. Die App liest den ganzen Speicher zweimal. Nur wenn beide gleich sind, speichert sie das Backup.
2. Sie prüft Speicherbaustein, Startcode und Display. Passt etwas nicht, ist hier Schluss. Das gilt auch für den Rückweg.
3. Sie baut das Abbild aus dem Backup genau dieser Kamera und fragt dann noch einmal.
4. Der Startbereich wird zuerst gelöscht und als Letztes geschrieben. Bricht es ab, soll die Kamera im Flash-Modus warten, und die App macht dort weiter. Auch nach einem Neustart der App.
5. Zum Schluss wird alles zurückgelesen und verglichen.

Dafür braucht sie ein **Flash-Paket** (`PixelOS-….PXF`), das neben der App liegt. Es enthält Kern, Recovery, PixelOS und das kleine Flash-Programm, aber keine Herstellersoftware. Bauen: `genesis/tools/flash_paket.py`.

Das Gerät darf nur mit Systemrechten so angesprochen werden. Die App startet dafür einen kleinen Helfer: unter Linux über `pkexec`, unter Windows über die normale Nachfrage („Änderungen vornehmen?“). Er redet nur mit dieser Kamera, kennt drei Befehle und fasst keine Dateien an. Unter Linux und Windows an einer echten Kamera erprobt. Am Mac geht es nicht, dort gibt das System USB-Speicher nicht so frei.

Ausprobieren ohne Kamera: `tests/kamera_nachbau.py`. Dahinter läuft das echte Flash-Programm aus dem SDK. Vorbild für den Ablauf ist [apxtool](https://github.com/matu6968/apxtool) von matu6968 (MIT, `assets/apxtool-LICENSE`).

## Regeln

- Auf der Karte wird nichts gelöscht. Geschrieben wird in eine Hilfsdatei, die wird zurückgelesen, verglichen und erst dann umbenannt.
- Die App geht nur zu GitHub, um nach Updates zu sehen (abschaltbar unter Optionen). Sie schickt nichts von dir oder der Kamera weg und läuft auch ohne Internet.
- Ein Backup passt nur zu der Kamera, von der es kommt. Nicht weitergeben.

## Was noch fehlt

- **Flashen an einer zweiten Kamera testen**, bisher lief es nur an einer. Der Weg von Hand steht in [INSTALLATION.md](../docs/INSTALLATION.md).
- Der Akkustand: Den gibt die Kamera im USB-Modus nicht heraus.
- **Mac:** Flashen geht dort nicht, und für ältere Macs mit Intel-Chip gibt es kein Programm.
- Ein Versuch mit Fotos und Update auf der echten Karte und mit einem Kartenleser.

## Was ist eine .APX?

Ein Programm für die Kamera, so wie `.exe` unter Windows. Das Format kommt aus dem [appotech-sdk](https://github.com/matu6968/appotech-sdk) von matu6968, die Programme darin sind unsere: PixelOS, Recovery und der angepasste DOOM-Port. In der Datei stehen Kameratyp, Prüfsummen und wohin die Teile im Speicher gehören.

## Aufbau

| Datei | |
|---|---|
| `pruefen.rs` | Dateien der Kamera erkennen und prüfen |
| `karte.rs` | Karten finden, sicher kopieren, auswerfen |
| `fenster.rs` | Nur Windows: Laufwerke und USB-Geräte erkennen, auswerfen, Helfer zum Flashen |
| `lizenzen.rs`, `lizenzen.py` | Fenster mit allen Lizenzen. Nach jeder Änderung an `Cargo.lock` einmal `python3 lizenzen.py` |
| `mac.rs`, `mac/` | Nur Mac: dasselbe ohne Flashen, dazu das Paket `PixelOS Companion.app` |
| `auftrag.rs` | Aufträge an die Kamera über die Karte, Gegenstück zu `genesis/src/order.h` |
| `arbeit.rs` | Hintergrund: Karte beobachten, Aufträge, Vorschaubilder |
| `welt.rs`, `figur.rs`, `requisiten.rs`, `schrift.rs` | Zimmer, Claude, seine Sachen, Schrift der Kamera |
| `neues.rs`, `../NEUES.txt` | Was ist neu? Die Texte stecken in der App. Liegt eine `NEUES.txt` neben der App, zählt sie mit, so braucht ein Kamera-Update keine neue App |
| `optionen.rs` | Gemerkte Einstellungen, eine Textdatei im Konfigurationsordner (`pixelos-desktop/einstellungen.txt`) |
| `flash.rs`, `leitung.rs`, `flashseite.rs` | Kamera flashen: Ablauf und Abbild, USB und Helfer, Seite |
| `ui.rs`, `teile.rs` | Fenster mit den fünf Seiten, Knöpfe und Texte |
| `anleitung.rs` | Pop-up „Update installieren“, mit Bildschirmen der Kamera aus dem Simulator (`assets/anleitung/`) |
| `assets/symbol/` | Logo für `.exe` und `.app`, gemalt von `malen.py` |
| `entwurf-python/` | Erster Entwurf mit Weboberfläche, nur noch Vorlage |

Tests: `cargo test`. Mit `PIXELOS_ECHT=ordner` prüft er dazu echte `.APX`-Dateien, mit `PIXELOS_BILDER=ordner` legt er Bilder der Szenen ab.
Ohne Kamera ausprobieren: `PIXELOS_DEMO=ordner`, darin `KARTEN/<Name>/` als nachgemachte Karten und `PC/` als Ziel.
Schrift: Noto Sans (Apache 2.0, siehe `assets/NotoSans-LICENSE`).
