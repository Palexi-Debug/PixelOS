# PixelOS

**Open-Source-Firmware & Desktop-Suite für günstige Kinderkameras (AppoTech JT5295).**
Mit Kamera, Galerie, Spielen, einem Rettungssystem, das man nicht so leicht kaputt bekommt, und DOOM.

![PixelOS 1.1: Menü, Galerie, Foto, Snake, Memory, Optionen, Batterie, USB-Modus und Über PixelOS](docs/bilder/pixelos.png)

| | |
|---|---|
| **Version** | **1.1.1** (02.01.2027): Kamera und App arbeiten zusammen, und die Kamera fragt auch an Windows-PCs von selbst nach dem USB-Modus. Liegt ganz im Flash, mit Rettungsmenü „Update 11“ und Notfall-Kern 1.0. Der Vorgänger 1.0.10 mit demselben Inhalt ist an der Kamera [geprüft](genesis/TEST_RESULTS.md) |
| **Kamera** | Platine `XYX-001-5295G_V03`, Chip AppoTech JT5295, 4 MB RAM, 2 MB Flash, Display 220×176 |
| **Startet von** | dem eigenen Flash der Kamera, auch ohne Karte. Nur DOOM braucht die microSD-Karte |
| **Updates** | per Knopf aus der App (Beta) oder über die Karte im Rettungsmenü |

## Was es kann

- **Kamera:** Fotos, Video ohne Ton, Zeitraffer, Serienbild, Selbstauslöser und Zoom. Bis zu 10 Fotos passen auch ohne Karte in die Kamera.
- **Galerie:** blättern, Videos abspielen, löschen.
- **Spiele:** Snake, Memory mit deinen eigenen Fotos und DOOM.
- **USB:** Die Kamera wird am PC zum USB-Stick, wahlweise nur lesend oder auch schreibend.
- **Einstellungen:** Helligkeit, Farbe, eigener Name beim Start, Datum und Uhrzeit, Akku, Speicher und Systeminfo.
- **Der kleine Claude:** Er wohnt in der Kamera, reagiert auf das, was du tust, und bekommt manchmal Besuch.

### Am PC

![PixelOS Companion: Claudes Zimmer mit eingesteckter Karte](docs/bilder/desktop.png)

**PixelOS Companion**, die [App für den PC](desktop/README.md), holt Fotos und Videos, legt geprüfte Updates auf die Karte und sichert Backups. Update, Backup und Rettungsmenü gehen auch per Knopf (Beta), ohne etwas an der Kamera zu drücken. Als Beta kann sie eine Kamera mit Original-Firmware flashen (Linux und Windows, beides an einer echten Kamera erprobt). In Rust geschrieben, unter Linux, Windows und am Mac (Apple-Chip) mit der echten Kamera erprobt. Am Mac geht alles außer dem Flashen.

### DOOM

![DOOM im Spiel, Optionen und Rückweg zu PixelOS](docs/bilder/doom.png)

DOOM läuft im vollen Bild. Zwischen den 35 Schritten pro Sekunde, die das Spiel selbst rechnet, zeigt es Zwischenbilder. Die FPS-Anzeige lässt sich in den Optionen einschalten. Es tauscht im Arbeitsspeicher den Platz mit PixelOS
und wieder zurück. Mehr dazu: [doom/](doom/README.md)

### Lifeboat

![Lifeboat: Menü und Diagnose](docs/bilder/lifeboat.png)

Lifeboat startet als Erstes, prüft PixelOS und startet es. Fehlt PixelOS, ist es beschädigt oder stürzt es zweimal hintereinander ab, landest du im Rettungsmenü. Dort installierst du auch Updates.
Mehr dazu: [genesis/LIFEBOAT.md](genesis/LIFEBOAT.md)

## Herunterladen

Alles Fertige liegt unter [Releases](https://github.com/Palexi-Debug/PixelOS/releases/latest):

| Datei | Für wen |
|---|---|
| `PixelOS-Companion-Windows.zip` | Windows 10 und 11: App und Flash-Paket |
| `PixelOS-Companion-Linux.tar.gz` | Linux (x86-64): App und Flash-Paket |
| `PixelOS-Companion-Mac.zip` | Mac mit Apple-Chip: App, ohne Flashen |
| `PixelOS-1.1.1-Karte.zip` | Programme für die Speicherkarte: PixelOS, Rettungsmenü, DOOM |

Die App ist nicht signiert. Windows und der Mac warnen deshalb beim ersten Start. Was dann zu tun ist, steht in der `LIES-MICH.txt` im Paket für Windows und Linux und für den Mac auf der Release-Seite.

## Anleitungen

| Du willst … | Lies |
|---|---|
| die Kamera benutzen | [Bedienung](docs/BEDIENUNG.md) |
| PixelOS aktualisieren | [Bedienung, Abschnitt Aktualisieren](docs/BEDIENUNG.md#aktualisieren) |
| PixelOS auf eine weitere Kamera bringen | [Installation](docs/INSTALLATION.md) |
| etwas reparieren | [Hilfe](docs/HILFE.md) |
| wissen, was eine Meldung oder Nummer bedeutet | [Fehlercodes](docs/FEHLERCODES.md) |
| selbst bauen oder mitmachen | [Bauen](docs/BAUEN.md) |
| wissen, wie es innen funktioniert | [Aufbau](docs/AUFBAU.md) |
| sehen, was wann dazukam | [Verlauf](docs/VERLAUF.md), [Testergebnisse](genesis/TEST_RESULTS.md) |
| wissen, was noch kommt | [Roadmap](genesis/ROADMAP.md) |

## Wichtig, bevor du etwas installierst

- **Jede Kamera braucht ihr eigenes Backup.** Es ist der einzige Weg zurück zur Originalsoftware.
- Die Installation überschreibt die Originalsoftware. Bisher ist das an **einer einzigen** Kamera erprobt.
- Die Originalsoftware gehört dem Hersteller und ist hier nicht dabei. Gib auch dein eigenes Backup nicht weiter.

## Der Weg zu 1.0

- [x] PixelOS zieht in den Flash und startet ohne Karte
- [x] DOOM: Spielstände laden und speichern
- [x] Memory mit eigenen Fotos
- [x] Datum und Uhrzeit, auch an den Dateien
- [x] Display nach 15 Sekunden dimmen
- [x] Geschätzte Restlaufzeit des Akkus (0.9.9)
- [x] Anleitung beim ersten Einschalten (0.9.10)
- [x] Eigener Name am PC statt dem des SDK (0.9.11)
- [x] Einmal zurück auf die Original-Firmware und PixelOS mit der Desktop-App neu geflasht
- [x] Kamera-Oberfläche überarbeiten
- [x] USB-Seite: Claude trägt Bücher vom USB weg, wenn Schreiben erlaubt ist
- [x] Helligkeitsstufen an der Kamera geprüft
- [x] „Backup zurück“ und die Rettung nach absichtlich kaputten Updates an der Kamera geprüft
- [x] Seite „Über PixelOS“ mit allen Mitwirkenden

Danach geht es so weiter, Einzelheiten stehen in der [Roadmap](genesis/ROADMAP.md):

- **1.1 (fertig):** Kamera und App arbeiten enger zusammen: Update und Backup per Knopf, Claude im neuen Stil, flüssige Animationen, das Licht dimmt früher
- **1.1.1 mit Companion 1.1 (02.01.2027):** Die Kamera fragt auch unter Windows von selbst nach dem USB-Modus. Die App holt neue Versionen selbst von GitHub, zeigt Bau-Nummer und Lizenzen. Windows und Mac sind fertig
- **1.2:** mehr Kameras, zuerst die Sony WX220
- **1.3:** mehr Spiele, vielleicht Emulatoren

## Ordner

```
genesis/     PixelOS (src), Lifeboat (lifeboat), Tests, Werkzeuge, Änderungen am SDK
doom/        DOOM für die Kamera und der Prüfstand, der es am PC ausführt
docs/        Anleitungen und Bilder
```

## Dank und Lizenzen

- [matu6968/appotech-sdk](https://github.com/matu6968/appotech-sdk) (MIT) und [apxtool](https://github.com/matu6968/apxtool): ohne sie gäbe es das hier nicht.
- [matu6968/Action_Digital_Kids_Camera_DOOM](https://github.com/matu6968/Action_Digital_Kids_Camera_DOOM), [GBADoom](https://github.com/doomhack/GBADoom), PrBoom und id Software: DOOM. Alles unter `doom/` steht unter der
  [GPL v2](doom/LICENSE), das mitgelieferte SDK darin unter MIT.
- Gebaut von Palexi-Debug zusammen mit Claude, die ersten Berichte mit ChatGPT/Codex.
- Alles Eigene ist frei ([0BSD](LICENSE)): benutzen, ändern, weitergeben, verkaufen, ohne Bedingungen. Das gilt für `genesis/`, `desktop/` und `docs/`.
- Nicht von uns und deshalb mit eigener Lizenz: alles unter `doom/`, in `desktop/assets/` die Schrift Noto Sans (Apache 2.0), der nach apxtool gebaute Flash-Weg in `desktop/src/leitung.rs` (MIT, matu6968) und die SDK-Patches (MIT wie das SDK).

Claude ist eine Marke von Anthropic. Die kleine Figur ist eine selbst gezeichnete Fan-Figur und daran angelehnt. Die freie Lizenz oben gilt für unseren Code, nicht für Namen und Marken anderer.

PixelOS ist ein Hobbyprojekt. Es kommt nicht von Anthropic, id Software oder dem Hersteller der Kamera und wird von ihnen auch nicht unterstützt. Benutzung auf eigene Gefahr.
