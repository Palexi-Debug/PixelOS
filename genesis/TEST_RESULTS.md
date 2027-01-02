# 0.1.0 Genesis - Build be34df6bac6fa7e1 (2026-12-30)
## Bestanden (PC, keine Hardware)
- Host-Test mit AddressSanitizer/UBSan: vier Kacheln erreichbar, Rueckweg aus jeder App, Scroll-Grenzen, 100000 Zufallstasten.
- Kein Schreiben hinter den Bildpuffer. Bilder: tests/ui-0.1.0.png
- Kamera-Build mit -Wall -Wextra -Werror, Takt-Pruefung und apxtool-Manifestpruefung.
## Speicher (laut Linker)
- Code+Daten ca. 54 KB. Zwei Bildpuffer zusammen 151 KB (EXTRA_RAM, 768 KB). Runtime-Fenster 128 KB, bis Heap-Ende ca. 51 KB belegt.
## Bestanden (Hardware, Rueckmeldung Palexi-Debug, Build be34df6bac6fa7e1)
- Menuebild, Tasten, jede App auf und zurueck, Systeminfo mit Laufzeit, Power 2 s.
## Bestanden (Hardware), 0.1.1 Build 91853a65438708fe
- Power kurz ins Menue, Power 2 s Originalfirmware, Kleinbuchstaben.
## Offen (Hardware)
- 0.1.2 Build 8a4589c9d517ac84 (nur Ecken wieder eckig).
# 0.2.0 Schritt 1 - Build c7f6a148fa20bb31
- Bestanden (PC): Startbildschirm, Batterieseite mit und ohne Messwert. Bilder: tests/ui-0.2.0.png
- Bestanden (Hardware, Rueckmeldung Palexi-Debug): Start-Text und Akkustufe werden angezeigt.
# 0.2.1 microSD - Build 9080708c63426fa3
- Bestanden (PC): Anzeige fuer erkannt / keine Karte / nicht lesbar (Bilder: tests/ui-0.2.1.png). Der SD-Zugriff selbst ist am PC nicht testbar.
- Offen (Hardware): mit Karte, ohne Karte, Kartenwechsel, Werte mit dem PC vergleichen.
- Hardware (Rueckmeldung Palexi-Debug): Speicherseite zeigt eine plausible Groesse fuer die 64-GB-Karte. Ohne Karte und Kartenwechsel: nicht gemeldet.
# 0.2.2 - Build e9e184f82a0983a5
- Bestanden (PC): Umlaute, Speicheranzeige (Bilder: tests/ui-0.2.2.png).
- Offen (Hardware): Umlaute und Groessen auf dem Display.
- Hardware (Rueckmeldung Palexi-Debug): 0.2.2 geht alles.
# Lifeboat Alpha 1 - Build 626e182b9eab45b4
- Bestanden (PC, tests/lifeboat_test.c): Autostart/Abbruch, gesperrte Eintraege, Dateipruefung gegen echte PIXELOS.APX inkl. Fehlerfaelle.
- Bestanden (Hardware, Rueckmeldung Palexi-Debug): Menue, Diagnose, Update pruefen, Start von der Karte, Countdown, ohne Karte kein Start.
# L6 Installation
- Bestanden (Hardware): Ausschalten per Power 2 s; Lifeboat Alpha 2 (92925cfeb89fb613) im Flash, Ruecklesen geprueft; Kaltstart ohne PC startet PixelOS von der Karte.
- Offen: Ausloeser beim Einschalten (BootROM), Auto-Aus nach 5 Minuten, Start ohne Karte nach Installation.
# 0.2.4 / Lifeboat Alpha 3 - Start ohne Rauschen
- Build b9c126100210b26c / 8ee1759792639ebb. PC-Tests bestanden (Display-Verhalten am PC nicht testbar).
- Offen (Hardware): PixelOS nach Kartentausch ohne Rauschen und schneller; Alpha 3 erst nach Flashen.
- Bestanden (Hardware): Start ohne Rauschen (0.2.4 / Alpha 3); Rettung per Ausloeser.
# 0.2.5 - Tasten waehrend des Bildaufbaus
- Build 293461491892d375, PC-Test bestanden. Offen (Hardware): Hoch/runter springt nicht mehr.
# 0.3.0 - Neustart ins Recovery, Kamera-Test
- PixelOS 3b1ae903255263dd, PC-Test bestanden. SDK camera-demo als KAMERATEST.APX gebaut (nicht im Repo).
- Offen (Hardware): Neustart von der Lifeboat-Seite; Livebild der camera-demo ueber Lifeboat.
- Bestanden (Hardware): Livebild der SDK camera-demo, gestartet ueber Lifeboat.
# 0.3.1 - Livebild in PixelOS
- Build 1350668f71a37e8a, PC-Tests bestanden. Offen (Hardware): Kamera-Kachel zeigt Livebild, Links zurueck, erneut oeffnen.
# 0.3.2 - Oberflaeche im Livebild
- 0.3.1 auf der Kamera: Livebild geht (Rueckmeldung Palexi-Debug).
- 0.3.2 Build c86afe55b13d677f, PC-Tests bestanden. Offen (Hardware): Leisten und Sucher ueber dem Bild.
# 0.3.3 - Fix "STARTET..." beim zweiten Oeffnen
- Ursache: alte Oberflaeche wurde nicht neu gezeichnet. Build 6a84444741a6749e. Offen (Hardware): Kamera mehrmals oeffnen.
- Bestanden (Hardware): 0.3.3 Kamera mehrfach oeffnen, Livebild mit Oberflaeche.
# 0.3.4 - Fotos und Bilder-pro-Sekunde-Anzeige
- Build 021c1d5368bc9726, PC-Tests bestanden. Offen (Hardware): Foto speichern, Datei am PC ansehen, ohne Karte, Wert B/s.
# 0.3.5 - Debug ueber USB
- Build 28c27183764ed2ac, PC-Tests bestanden. Empfaenger genesis/tools/px_debug.py (ohne Kamera gestartet: wartet korrekt).
- Offen (Hardware): Zeilen "PX ..." beim Empfaenger.
- Bestanden (Hardware): 0.3.4 Fotos (640x480 JPEG lesbar), Livebild 12-13 B/s.
# 0.3.6 - schnelle Uebertragung der Oberflaeche
- Gemessen mit 0.3.5: zeichnen 9 ms, vergleichen 8 ms, uebertragen bis 307 ms (PIO). Jetzt DMA. Build 736208fa529f8661, PC-Tests bestanden. Offen (Hardware): Zeiten und Farben.
- Bestanden (Hardware): 0.3.6 UI fluessig, Farben gut (ohne neue Messwerte).
# 0.3.7 - Galerie (3x2, Einzelbild)
- Build d9eaabe8db5e1339, PC-Tests bestanden (Tasten, Zeichnen mit Testbildern). Dekodieren auf der Kamera noch nicht getestet.
- Heap auf 8 KB (Runtime-Bereich knapp).
# 0.3.8 - Tastenbeschriftung, Videoaufnahme
- Build e09197bbd4db50f8, PC-Tests bestanden; AVI-Schreiber am PC mit ffprobe/ffmpeg geprueft (20 Testbilder).
- Offen (Hardware): Aufnahme, Datei abspielen, Stopp per Power. Galerie 0.3.7 auf der Kamera bestanden.
- Heap 4 KB; Runtime-Bereich nur noch ca. 0,9 KB frei.
# 0.3.9 - Video mit Rechts, Galerietext passt
- Build 9a186fed0b9bc66c, PC-Tests bestanden, Textbreiten der gerenderten Testseiten geprueft. Offen (Hardware): Videoaufnahme.
# 0.3.9 - Videos in der Galerie, neues Speicherlayout
- Build 5aa2d380b56f2bce, PC-Tests bestanden. Eigenes Linkerskript src/pixelos.ld (libc/libgcc/rodata nach EXTRA_RAM), Runtime-Bereich wieder ca. 11 KB frei.
- Offen (Hardware): Start, Videoaufnahme, Anzeige und Wiedergabe in der Galerie.
- Bestanden (Hardware): Videoaufnahme 0.3.8 (PV000001.AVI am PC geprueft).
- Bestanden (Hardware): 0.3.9 laeuft mit neuem Speicherlayout.
# 0.4.0 - Loeschen, Akku-Warnung, USB-Speichermodus
- Build 016dbfdddae3f209, PC-Tests bestanden.
- Offen (Hardware): Loeschen (Ja/Nein), USB nur lesen und lesen+schreiben, Akku-Warnung (erst bei niedrigem Akku sichtbar).
# 0.4.1 - Terminal-Start mit Logo, voll beim Laden, USB-Auswahl beim Anstecken
- Rueckmeldung 0.4.0: Loeschen geht, USB Lesen und Schreiben gehen.
- Build f2c2845845fe2cd0, PC-Tests bestanden. Offen (Hardware): Animation, Popup beim Anstecken, Anzeige beim Laden.
# 0.4.2 - Fotos ohne SD-Karte im internen Flash
- Hoechstens 10 Fotos, keine Videos. Bereich 0x100000..0x1a0000; 0x1a0000..0x1f0000 frei fuer Lifeboat-Backup.
- Build 86bdfada36d75a43. PC-Test mit nachgebildetem NOR-Flash bestanden (nie ausserhalb des Bereichs). Offen (Hardware): speichern, ansehen, loeschen, Neustart danach.
- Bestanden (Hardware): 0.4.2 komplett (interner Speicher, USB-Auswahl, Animation). Danach Animation langsamer (90 statt 50 ms), Build cce698ff1d0cb86d.
# 0.4.3 - Selbstausloeser, Zoom, Snake
- Build 8b6a0c358ecf241d, PC-Tests bestanden.
- Nur noch ca. 0,9 KB im Runtime-Bereich frei: vor der naechsten Funktion umschichten.
- Offen (Hardware): Timer, Zoom-Vorschau, Zoomfoto (Karte und intern), Snake.
# 0.4.4 - Timer-Fix, winkende Figur, mehr Programmspeicher
- Rueckmeldung 0.4.3: Timer loeste sofort aus (Zeit unterlief), Zoom geht (Qualitaet schwach), Snake geht.
- Build 1177ab3e66997207, PC-Tests bestanden. Runtime-Bereich wieder ca. 41 KB frei. Offen (Hardware): Start, Timer, Figur.
# 0.4.5 / Lifeboat Alpha 4
- Rueckmeldung 0.4.4: Start, Timer, Zoom (Qualitaet mittel), Figur bestanden.
- PixelOS f222322bdbf86e49: Laptop-Animation in Optionen. PC-Test bestanden, Hardware offen.
- Lifeboat Alpha 4 im Terminal-Stil, Image e096/3fa5 (flash-image/lifeboat-alpha4.spi.bin): NICHT geflasht.
- Nachtrag 0.4.5 (Build 19cd66bbcc085d5e): LINKS im Video-Modus zurueck zu Foto; Animation: kommt abgewandt, erschrickt, verschuettet Kaffee. Hardware offen.
- Nachtrag 0.4.5 (Build 8af749c4f1ef6fe7): Figur wischt den Kaffee auf und trinkt. Hardware offen.
# Flash-Test (Test-Recovery, von der Karte)
- Build c38cecc1ac099551 (make EXAMPLE=lifeboat FLASHTEST=1). PC-Test der Menuelogik bestanden.
- Schreibt nur 0x1a0000..0x1f0000, prueft, loescht wieder. Offen (Hardware): alles.
# Nach dem Flash-Test
- Bestanden (Hardware): Test-Flash im Reservebereich. Rueckmeldung: gruene Punkte rechts im OS (nicht in Recovery, Ursache offen), Test-Recovery ruckelt.
- PixelOS 45515d55b04322d3: Name PIXI. Lifeboat Alpha 5 (nur geaenderte Zeilen, PIXI) gepackt: lifeboat-alpha5.spi.bin 3a7266b58d9ead4b, NICHT geflasht.
- Foto: gruene Punkte in Spalte 219 (nur DMA-Weg, Ursache offen). PixelOS c2b6a0eba92e9f95 zeichnet die letzten 2 Spalten danach per PIO nach. Offen: Sichtpruefung.
# 0.4.6 - letzte 0.4-Version
- Build e2a39f34e4d97753, PC-Tests bestanden. Offen (Hardware): gruene Punkte weg?
# Lifeboat Alpha 6 (Kern) + Recovery "Update 1"
- PC-Tests bestanden: Update-Platz (Abbruch an jeder Stelle = leer, nichts ausserhalb beschrieben), Menue, Abfrage.
- Kern-Image lifeboat-alpha6 `f787587b9524ac5c`, RECOVERY.APX `f8194131b028b6bf`. Nicht geflasht.
- Hardware (Palexi-Debug): geflasht, Update ueber das Menue, Start aus dem Update-Platz ("Update 1") bestanden. Offen: Runter = Kern.
- Gruene Punkte am rechten Rand seit 0.4.6 weg (Palexi-Debug, Kamera).
# Fehler: "Neu starten" meldete "noch nicht gebaut" (Alpha 6 + Update 1, Palexi-Debug auf der Kamera)
- Ursache: die Zeile ging beim Umbau verloren. Behoben (Kern Alpha 7 `dcc371b0…`, nicht geflasht; RECOVERY.APX "Update 2" `be5aa6f1…`).
- Test prueft jetzt jeden Menuepunkt (ohne die Zeile schlaegt er fehl).
- Update 2 ueber das Menue eingespielt; Runter beim Start fuehrt in den Kern (Palexi-Debug, Kamera). Recovery-Update damit komplett bestaetigt.
# 0.5.0 - bessere Fotos (Build 8802810a67a39b27), PC-Tests bestanden
- Jedes Foto: 2 Aufnahmen mitteln (dunkel 4), Helligkeit/Kontrast, Farbe +1/8, nachschaerfen (Zoom staerker),
  Hinweis "Bitte stillhalten". Ohne Karte JPEG-Qualitaet 80.
- Zweiter Bildpuffer bei 0x02100000 (Luecke, die unser Speicheraufbau nicht nutzt).
- Offen (Hardware): Fotos mit/ohne Zoom, mit/ohne Karte, hell/dunkel, Dauer, Geisterbilder bei Bewegung.
- Hardware (Palexi-Debug): hell gut; 2x-Zoom nur maessig; keine Geisterbilder; Foto fast so schnell wie vorher. Offen: dunkel. Ohne Gehaeuse schwer ruhig zu halten.
- Palexi-Debug zu 0.5.0: dunkle Fotos nur maessig.
# 0.5.1 - Zoom-Trick und Dunkelfotos (Build a22eba72d9ba9628), PC-Tests bestanden
- Aufnahmen werden ausgerichtet (Wackeln). 2x-Zoom: Rueckprojektion aus bis zu 4 Aufnahmen; dunkel: 6 Aufnahmen
  und Glaettung statt Nachschaerfen.
- Nachgestellt am PC (nicht an der Kamera): Fehler beim 2x-Zoom 100 -> 37, dunkel 39 -> 3. Echte Bilder werden
  weniger profitieren (Linse, Bildverarbeitung im Sensor, Drehbewegungen).
- Offen (Hardware): Zoom, dunkel, Dauer, Artefakte bei Bewegung.
- 0.5.1 (Palexi-Debug): Wartezeit bei Zoom/dunkel lang. Fotos von der Karte angesehen: scharfkantige Geisterraender bei Bewegung.
# 0.5.2 - schneller, ohne harte Geisterraender (Build f20c001cd4ad8aa2), PC-Tests bestanden
- Rechenschleifen auf Tempo uebersetzt, weniger Messpunkte beim Ausrichten, dunkel 4 statt 6 Aufnahmen und erst
  ab Helligkeit 70, Zoom 2 statt 3 Durchgaenge. Weiche statt harter Grenze, schlecht passende Aufnahmen fliegen raus.
- Offen (Hardware): Wartezeit ("bearbeiten=" im Debug-Log), Bildqualitaet Zoom/dunkel.
- 0.5.2 (Palexi-Debug): schneller. Fotos: 1x gut, dunkel deutlich heller und ohne Geisterraender, 2x (Bildschirmtext) nicht schaerfer als vergroessertes 1x (kein kontrollierter Vergleich, ohne Gehaeuse).
# 0.6.0 - Zeitraffer und Serienbild (Build 47f413ddedd1b176), PC-Tests bestanden
- Offen (Hardware): Zeitraffer 2/5/30 s aufnehmen und abspielen, Serie mit/ohne Karte, Video und Foto weiter wie vorher.
# 0.6.1 - Zoom-Trick entfernt, Einstellungen gemerkt (Build 44b26228775c2011), PC-Tests bestanden
- Rueckprojektion entfernt (an echten Fotos kein sichtbarer Gewinn); 2x laeuft wie 1.5x.
- Timer, Zoom und Zeitraffer-Abstand im Flash-Sektor 0x0ff000, geschrieben 2 s nach der letzten Aenderung.
- "Display" in den Optionen bleibt (Palexi-Debug: da kommt noch etwas).
- Offen (Hardware): 0.6.0-Funktionen, Einstellung nach Neustart noch da.
- Hardware (Aufnahmen von der Karte angesehen): Fotos 1x/2x scharf und ohne Geisterraender, Serie (3 Bilder) vorhanden, Zeitraffer (10 Bilder, 10/s) und Videos vollstaendig lesbar. Offen: Einstellungen nach Neustart.
- Palexi-Debug: Einstellungen nach Neustart "ich glaube ja" (nicht sicher geprueft). 0.6 abgeschlossen.
# 0.7.0 - Display-Seite und Systeminfo (Build 8325f3c93e4f59b9), PC-Tests bestanden
- Helligkeit 4 Stufen ueber ILI9225G R58/R59 (Wirkung an echter Hardware unbekannt).
- Farbe (4), Name (8 Zeichen), Systeminfo mit freiem Karten- und RAM-Platz; alles gemerkt.
- Offen (Hardware): Helligkeitsstufen sichtbar? Farbe, Name, Karte frei, Merken nach Neustart.
# 0.7.1 - Helligkeit per PWM statt Gamma, RAM-Anzeige (Build c861b41f107726b1), PC-Tests bestanden
- Gamma-Stufen aus 0.7.0 machten das Bild heller statt dunkler: entfernt.
- PWM auf PA6 ueber Timer 2 (aus dem PWM-Treiber der Originalfirmware gelesen, Kopfkommentar in src/pwm.h): 100/50/22/8 Prozent.
- Systeminfo: "RAM belegt" und "Stapel max" (live).
- Offen (Hardware): Stufen dunkler? Flimmern? Kamera-Livebild gestoert? Ausschalten und Neustart mit gedimmtem Licht.
# 0.7.2 - Absturz in der Systeminfo behoben, PWM-Pin uebergeben (Build 563ececbf59e5935), PC-Tests bestanden
- 0.7.1 an der Kamera: Helligkeit ohne Wirkung, Systeminfo stuerzt ab.
- Absturz: Stapelmarkierung ueberschrieb lokale Daten von main (Rahmen 1628 Byte). Grenze jetzt vom Stapelzeiger.
- PWM: PA6 war nicht an die Peripherie uebergeben (SPR 0x8100 Bit 6).
- Offen (Hardware): beides.
# 0.7.3 - RAM-Anzeige klarer, Hardwaretest tools/hw_test.py (Build 13f32e66a0f85777)
- 0.7.2 an der Kamera: Systeminfo geht, PWM ohne Wirkung; RUNTER reagiert manchmal nicht richtig.
- PWM und Tasten werden mit tools/hw_test.py ueber USB untersucht (nur Register im Chip).
# 0.7.4 - Tasten-ADC abgesichert, zweiter PWM-Test (Build 486669832e299395)
- Messung mit tools/hw_test.py: Tastenwerte selbst sauber (RUNTER 303..312, HOCH 479..496), aber viele Zwischenwerte
  (511, 767, 895 ...) ohne Taste: ADC wurde mitten in der Wandlung gelesen. Patch sdk-patches/adc-settle.patch.
- PWM: Timer 2 laeuft, keine Variante dimmt (GPIO stand dabei auf an). tools/pwm_test.py prueft mit GPIO aus.
- Offen (Hardware): Zwischenwerte weg, RUNTER zuverlaessig, PWM-Treffer.
- Hardware 0.7.4: ADC in Ruhe 26916 Proben, 0 Zwischenwerte (vorher Dutzende). PWM: 16/16 ohne Leuchten, Timer 2 erreicht
  die Beleuchtung nicht. Naechster Weg: Display-Spannungen, tools/lcd_test.py.
# 0.7.5 - Helligkeit ueber VCOM-Hub (Build 42be9b5fa96c4ff4), PC-Tests bestanden
- tools/lcd_test.py an der Kamera: nur R14=0x5f70 macht dunkler (0x5f20 komisch). Stufen 0x45/0x5a/0x6a/0x7a.
- PWM-Code wieder entfernt. Offen (Hardware): Stufen sichtbar und sauber, kein Nachleuchten bei laengerem Gebrauch.

## PixelOS 0.8.0 (Build 978a531fcc8f77ce)
- PC: Host-Test bestanden (alle Start- und Optionenbilder). Hardware: noch nicht geprueft.

## PixelOS 0.8.1 (Build 18936382e2452e19)
- PC: Host-Test und Lifeboat-Test bestanden. Hardware: noch nicht geprueft.

## PixelOS 0.8.2 (Build 3119e5ecf976f00d)
- PC: Host-Test bestanden (inkl. Bewegungstest). Hardware: noch nicht geprueft.
- Build 7cdac97ff2ca2fc6: Besuche alle 2-4 Minuten, Host-Test bestanden.

## PixelOS 0.8.3 (Build 01212d7604261d30)
- PC: Host-Test und Lifeboat-Test bestanden, alle Szenen als Bilder angesehen. Hardware: noch nicht geprueft.
# 0.8.4 - Build e22d1e466d54b4f7, Recovery Update 3 - Build e1ee274b2d6ea309
- Bestanden (PC, ASan/UBSan): Streifen gegen nachgebildetes Display (20000 Runden), Livebild-Oberflaeche bytegleich mit der alten Rechnung, Rechtecke,
  Backup gegen nachgebildeten Flash inkl. voller Karte und Lesefehler, Recovery-Erkennung mit echten Dateien, neue Pruefsumme = alte.
- Bestanden (PC): Interrupt-Programm aus dem fertigen Build nachgespielt: 100/50/18.75/6.25 % Leuchtzeit, Register unveraendert.
- Bestanden (Hardware, Rueckmeldung Palexi-Debug): Dimmen ueber den Timer (Systeminfo "Timer, 200 Hz"), Update 3 eingespielt, Backup auf Karte.
- Backup-Datei am PC geprueft: 2 MB, Kernbereich gleich mit Alpha 6, Update-Platz enthaelt genau RECOVERY.APX (Update 3).
- Offen (Hardware): Geschwindigkeit messen, gruener Rand in der Recovery.
# 0.8.5 - Build b15dfc93f744ce43, Recovery Update 4 - Build ef1579d3e2f6ad38, Kern Beta - Build 59891a81f451afd8
- Bestanden (PC, ASan/UBSan): Host-Test, Lifeboat-Test mit beiden Dateien; neu: Zurueckspielen gegen nachgebildeten Flash mit Stromausfall
  an vielen Stellen (nur 0x0ff000..0x1a0000 veraendert), Absturz-Merkzettel, sicherer Start, kein Autostart nach zwei Abstuerzen.
- Bestanden (PC): Akku-Modell des SDK mit dem geaenderten ADC. Das GPIO-Modell des SDK bricht unveraendert ab, weil es 1 Tick Wartezeit erwartet
  (wir warten seit 0.7.4 zwei); mit angepasster Wartezeit besteht es.
- Flash-Abbild `lifeboat-beta.spi.bin` (`29658f26...`): Bootstrap wie bei Alpha 6 nur an den drei bekannten Feldern geaendert, Recovery im Update-Platz gueltig.
- Offen (Hardware): alles. Ruckeln, Akku-"?", sicherer Start, Zurueckspielen, Absturzbericht, Kaltstart des Beta-Kerns.
- Hardware (Rueckmeldung Palexi-Debug): Akku laggt nicht mehr, "minimale slowdowns, aber schwer zu sagen". Update 4 einspielen, Anzeige "Update 4",
  sicherer Start, Backup und Zurueckspielen: geht.
# Recovery Update 5 - Build 0a42100938e408f4, Kern Beta - Build d0e9b10e28d2cf02 (neue Diagnose)
- Bestanden (PC, ASan/UBSan): Lifeboat-Test, alle Seiten gezeichnet. Flash-Abbild `4251e060...`: Startbereich nur an den drei bekannten Feldern geaendert,
  Update 5 im Update-Platz gueltig. Ersetzt das nie geflashte Abbild `29658f26...`.
- Offen (Hardware): Diagnose, Kaltstart des Beta-Kerns, Absturzbericht.
- Kern Beta + Update 5 geflasht (31.12.2026), Ruecklesen gleich dem Abbild; Hardware bestanden (Rueckmeldung Palexi-Debug "geht alles"):
  Kaltstart, Update 5, Zurueckspielen nach dem Flashen, Diagnose, NOTFALL-Menue. Offen: Absturzbericht mit echtem Absturz.
# 0.8.6 - Build b37f8b5bfaf02196 (Haenger in der Galerie)
- Messung 0.8.5 an der Kamera: Galerie blockiert 75-86 ms je Bild (pause bis 104 ms), Seitenwechsel meist 60-84 ms, Akku-Seite 20 Bilder/s.
- Bestanden (PC, ASan/UBSan): Host-Test mit neuer Fotoumrechnung (gleich der alten), Display-Umrechnung alt gegen neu bytegleich (400 Bilder).
- Display-Modell des SDK: bricht mit und ohne Aenderung an derselben Stelle ab (Zeile 175), sagt also nichts ueber die Aenderung.
- Offen (Hardware): Galerie fluessig, Bilder richtig, neue Messwerte.
- Hardware 0.8.6 (Messung): Blaettern in der Galerie Pausen bis etwa 33 ms statt 104 ms, Seitenwechsel meist 45-58 ms.
# 0.8.7 - Build fe5cb5a702f1b0c2 (Loeschen ohne Neueinlesen, Videos der Originalfirmware)
- Bestanden (PC, ASan/UBSan): Host-Test mit neuem AVI-Leser (eigener Aufbau, Aufbau von MOV00000.AVI, 20000 kaputte Koepfe).
- Offen (Hardware): Loeschen (richtiges Bild weg, Liste stimmt), MOV00000.AVI, Messung Kamera-Seite und Tanz.
# 0.8.8 - Build c61966c7590ba0a3 (Silicon in den Optionen, Claude draussen nur jedes dritte Mal)
- Bestanden (PC, ASan/UBSan): Host-Test mit Haeufigkeiten (1 zu 3, 1 zu 10), 30 s Pause, Treffen ueberall gestoert ohne Sprung; Lifeboat-Test mit der neuen APX.
- Hardware (Rueckmeldung Palexi-Debug, 31.12.2026): "es hakt noch manchmal, nur das ist egal, sonst geht alles". Keine neue Messung.
# 0.9.0 - Build 75646be4785d001d, DOOM Build 8838fd9dc9fdb516 (Platztausch)
- Bestanden (PC): Host-Test (ASan/UBSan), Lifeboat-Test mit der neuen APX, Speichertest des Platztauschs in beide Richtungen, DOOM im Pruefstand mit Zufallstasten.
- Offen (Hardware): Start aus SPIELE, Ladebild, Bild und Tempo von DOOM, Quit Game zurueck zu PixelOS, Ausschalten aus DOOM.
- Hardware 0.9.0 (Rueckmeldung Palexi-Debug, 31.12.2026): DOOM laeuft, "super, fuehlt sich wie 60 an" (nicht gemessen; DOOM selbst rechnet hoechstens 35 Bilder je Sekunde).
  Maengel: RECHTS reagiert oft nicht, Schrift kaum lesbar.
# 0.9.1 - Build f596706b95c23316, DOOM Build f41f63c5815db25a (Tasten, Schrift, Akku in DOOM)
- Bestanden (PC): Tastenleser mit simuliertem Messwandler (doom/tools/tests/buttons_test.c): Messwerte bis 7 % daneben erkannt; 60 ms Antippen im DOOM-Takt
  1000 von 1000 erkannt (alte Fassung 501 von 1000). Host-Test (ASan/UBSan), Lifeboat-Test mit der neuen APX, Platztausch in beide Richtungen
  (DOOM 499440 von 516096 Byte), 7 Zufallslaeufe in DOOM ohne Absturz (2 davon regulaer ueber "Zu PixelOS" beendet).
- Offen (Hardware): RECHTS zuverlaessig, Ausloeser im Menue, Lesbarkeit, Akku-Anzeige (am PC nur mit Platzhalterwerten geprueft).
- Hardware 0.9.1 bestanden (Rueckmeldung Palexi-Debug, 31.12.2026): "Sonst geht alles und laeuft perfect". Mangel: Helligkeit in den DOOM-Einstellungen komisch.
# DOOM Build d782f76ca61e2357 (PixelOS bleibt 0.9.1)
- Bestanden (PC, Emulator doom/sim): Ohne Zwischenbilder ab Bild 200 dieselben Bilder wie die Fassung aus 0.9.1 (zwei Strecken mit 1000 Bildern),
  dazu eine Tuer mit 480 Bildern. Helligkeit 1 bis 5 und zurueck, Rueckweg zu PixelOS, 6 Zufallslaeufe mit 2500 Bildern ohne Absturz,
  Platztausch in beide Richtungen (DOOM 457696 von 516096 Byte).
- Geschaetzt (Emulator): 7,0 statt 8,0 ms und 10,5 statt 12,2 ms je Bild; rund 77 Bilder je Sekunde, wenn das Display 13 ms braucht.
- Offen (Hardware): Fluessigkeit und echte Bildrate, Helligkeit, Rueckweg-Bild, Schmelz-Effekt.
# DOOM Build fc13b12ae70edd12 (PixelOS bleibt 0.9.1)
- Rueckmeldung Palexi-Debug zum Build d782f76ca61e2357 (31.12.2026): fuehlt sich nach mehr Bildern an, ohne Anzeige aber nicht zu beurteilen. Keine Messung.
- Neu: FPS-Anzeige in den Optionen, unten rechts im Spiel.
- Bestanden (PC): Anzeige im Nachbau 74 bis 77, passend zur Messung des Pruefstands (76,5). Bilder weiter gleich mit der alten Fassung,
  3 Zufallslaeufe mit 2000 Bildern, Platztausch in beide Richtungen (457680 von 516096 Byte).
- Offen (Hardware): Wert der Anzeige, Helligkeit, Rueckweg-Bild.
# 0.9.2 - Build b8928ddebdb13060, Recovery Update 6 - Build c41bc1ecf405cf71, Kern 1.0 - Build 4cb6dde9e9b34171 (PixelOS im Flash)
- Bestanden (PC, tests/lifeboat_test.c): Stromausfall an jeder Stelle, 1081 Stellen im PixelOS-Platz und 624 im Recovery-Platz. Nie gilt ein halbes Programm als gueltig, nichts wird ausserhalb des Platzes geschrieben.
- Bestanden (PC, tests/kern_test.py): 97 ganze Ablaeufe mit dem echten Maschinencode und dem fertigen Abbild. Start ohne Karte und Kabel, Installieren, Update, Stromausfaelle,
  falsche und kaputte Dateien, beschaedigtes PixelOS, zweimal abgestuerzt, NOTFALL-Menue, Backup und zurueck, Umstieg vom Kern Beta mit Update 5, DOOM hin und zurueck.
- Der Simulator bildet Display, Tasten, Karte, Flash und Wachhund nach. Echte Hardware, Kamera-Sensor und USB sind darin nicht geprueft.
- DOOM (Rueckweg aus dem Flash): Platztausch und eigener Pruefstand bestanden.
- Bestanden (Hardware mit Kern Beta, Rueckmeldung Palexi-Debug "ja alles geht", 31.12.2026): Testliste mit Recovery-Update auf Update 6, PixelOS-Update, Diagnose, Start ohne Karte ueber "PixelOS starten",
  Foto und Galerie, DOOM und zurueck, Einstellungen, Ablehnung ohne Kabel, Backup auf Karte.
- Offen (Hardware): Kern 1.0 (noch nicht geflasht), damit auch der automatische Start aus dem Flash.
## Korrektur zu Kern Beta + Update 5 (31.12.2026)
- `tools/flash_image.py` schrieb den Kopf des Recovery-Platzes mit vertauschter Byte-Reihenfolge. Im geflashten Abbild galt der Platz deshalb als leer, und der Kern zeigte nur sein eigenes Menue "NOTFALL".
  Die Aussage "Kern Beta + Update 5 bestanden" galt damit direkt nach dem Flashen nur fuer den Kern. Update 5 lief erst nach einem Recovery-Update von der Karte.
- Behoben, im Simulator mit dem alten und dem neuen Abbild nachgestellt.
# DOOM Build fc13b12ae70edd12
- Hardware (Rueckmeldung Palexi-Debug): 25 FPS hinter der Starttuer laut Anzeige. Im Nachbau 74 bis 77, der ist also viel zu optimistisch.

## 2026-12-31 · DOOM schneller, neue Statusleiste
- Hardware (Build 30b4454d6738861e, von Palexi-Debug): sechs feste Stellen im Mittel 14,8 statt 29,5 ms je Bild. Frei gespielt 14,2 statt 31,2 ms, langsamstes Bild 33 statt 48 ms.
- Kern 1.0: geflasht, zurueckgelesen, von Palexi-Debug an der Kamera getestet.
- Neue Statusleiste (PC): Spielbild darueber in 28 Vergleichen gleich, DOOM hin und zurueck in der Kern-Simulation bestanden. Hardware: offen.
# 0.9.3 - Build 13f98b90a1065617 (Memory, USB-Buecher, Chip-Uhr)
- Bestanden (PC, tests/host_test.c): 300 Memory-Spiele mit zufaelligen Tasten, Bestwerte merken und Lesen alter Einstellungen, Buecher-Ablauf ohne Spruenge ueber fuenf Runden.
- Bestanden (PC, tests/kern_test.py): 108 Ablaeufe mit der Fassung vor der Zeile "Chip-Uhr", mit dem endgueltigen Build bisher nur diese Zeile; voller Durchlauf steht noch aus. Neu: Memory mit Testfotos (auch doppelte und eine kaputte Datei), ohne Karte, Abbrechen beim Laden, danach Galerie und DOOM; Zeile "Chip-Uhr".
- Der Simulator entpackt JPEG jetzt mit libjpeg, die Dauer ist geschaetzt.
- Offen (Hardware): Memory mit echten Fotos und die Ladezeit, USB-Seite beim Schreiben, ob der Zaehler Sekunden zaehlt und ausgeschaltet weiterlaeuft.
# 0.9.4 - Build 628b90e59cab221c (Videos, USB-Rueckfrage, Einstellungen)
- 0.9.3 (Build 13f98b90a1065617) hat den vollen Durchlauf mit 109 Ablaeufen am PC noch bestanden, kam aber nie auf die Kamera. 0.9.4 ersetzt es.
- Anlass: Durchsicht des Codes. Bei voller Karte blieb der Video-Kopf leer und die ganze Aufnahme war unlesbar, ebenso nach Stromausfall.
- Bestanden (PC, tests/video_test.c, echtes FatFs): 259 verschieden volle Karten und Stromausfall nach jedem von 851 Kartenbloecken. Jedes gesicherte Bild ist lesbar, ffmpeg zaehlt dieselben Bilder.
- Bestanden (PC, tests/host_test.c): 1000-mal Einstellungen merken mit 7 statt 1000 Loeschvorgaengen, Strom weg nach jedem Byte eines Satzes, Saetze aelterer Versionen; USB-Rueckfrage mit jeder Taste.
- Bestanden (PC, tests/kern_test.py): 128 Ablaeufe, neu die USB-Rueckfrage mit LINKS und mit Power.
- Offen (Hardware): ob das Sichern alle 2 s im Video ruckelt (Debug-Zeile "sichern_max"), volle Karte, USB-Rueckfrage, dazu alles Offene von 0.9.3.

## An der Kamera (Palexi-Debug, 31.12.2026)
- Bestanden: Memory mit eigenen Fotos, laedt schnell. Video ohne Ruckeln beim Sichern. USB "lesen und schreiben" mit Buechern und Rueckfrage.
- Chip-Uhr zeigt 9861 Tage. Ab 1.1.2000 gerechnet ist das der 31.12.2026, also der richtige Tag. Die Original-Firmware rechnet ebenfalls ab 2000 (Abbild 0x33df4).

# 0.9.5 - Build 35c4abed3c43e48c (Datum und Uhrzeit, Abspann, Dimmen)
- Bestanden (PC, tests/host_test.c): jeder Tag von 2000 bis 2099 gegen die C-Bibliothek, Stellen mit 200000 zufaelligen Tasten ergibt immer ein echtes Datum, Abspann in jeder Lage.
- Bestanden (PC, tests/kern_test.py): 131 Ablaeufe, neu Uhr stellen (auch nach Aus und An noch richtig), Abspann, Dimmen nach 30 s und wieder hell. Die Uhr im Simulator ist nachgebaut nach der Original-Firmware.
- Offen (Hardware): Uhrzeit richtig, Stellen mit Befehl F0, Datum an Fotos und Videos am PC, Dimmen, Abspann fluessig.

## An der Kamera (Palexi-Debug, 31.12.2026)
- Bestanden: Uhrzeit stimmt, laeuft ausgeschaltet weiter, Foto hat am PC das richtige Datum, Dimmen nach 30 s.
- Abspann laeuft fluessig, war Palexi-Debug aber etwas zu schnell und zu kurz (in 0.9.6 geaendert).

# 0.9.6 - Build 6e431d0053c18ea2 (neue Kamera-Oberflaeche, Abspann mit Schluss)
- Bestanden (PC, tests/host_test.c): jede Kamera-Ansicht ueber einem Testbild gezeichnet und angesehen, Bild einpassen ohne Schreiben daneben, neue Tastenwege, Abspann 75 s und bleibt am Ende stehen.
- Bestanden (PC, tests/kern_test.py): 131 Ablaeufe. Der Simulator hat keinen Kamerasensor: Livebild, Foto zeigen und Aufnahme sind dort NICHT geprueft.
- Offen (Hardware): Livebild mit 164 Zeilen (SDK-Patch camera-rows), Bilder je Sekunde, Foto im Rahmen, Video und Zeitraffer, Zoom.

## An der Kamera (Palexi-Debug, 31.12.2026)
- Bestanden: Palexi-Debug meldet, dass alles geht (Livebild, Foto im Rahmen, Video, Zeitraffer waren gefragt).
- Fehler: Der Abspann bewegt sich stockend.

# 0.9.7 - Build b6cd5446c068c10d (Abspann ohne Ruckeln)
- Ursache: 20 Takte je s, davon 3 mit und 2 ohne Bewegung. Im Simulator gemessen: Schritte nach 50, 50 und 150 ms.
- Jetzt genau ein Pixel je Takt, 13 Takte je s, 69 s lang. Gemessen: alle 70 bis 80 ms (Messraster 10 ms).
- Neuer Ablauf `abspann-gleichmaessig` in tests/kern_test.py. Mit 0.9.6 schlaegt er an, mit 0.9.7 nicht.
- Bestanden (PC): tests/host_test.c und 132 Ablaeufe in tests/kern_test.py.
- Offen (Hardware): Abspann ansehen.

## An der Kamera (Palexi-Debug, 31.12.2026)
- Bestanden: Abspann mit 0.9.7, DOOM-Statusleiste ("super").

# 0.9.8 - Build fa59fb62831d997a (Akku-Messung)
- Gesucht (nur gelesen, Abbild der Originalfirmware): alle Zugriffe auf den Messwandler (0x9170 bis 0x9178) und den Stromteil (0x88e0 bis 0x88ec). Benutzt werden nur Kanal 3, 9 und 11.
  Bit 21 von 0x88e0 ist das Kabel. Fuer Bit 20 gibt es eine Abfrage, die nirgends aufgerufen wird (vielleicht "laedt").
- Bestanden (PC): tests/host_test.c (Phasen, Rueckfragen, Ende bei leerem Akku und kaputter Karte, Zeilenformat) und 153 Ablaeufe in tests/kern_test.py, davon vier neue mit Kontrolle von AKKU.TXT.
- NICHT am PC pruefbar: was die unbenutzten Kanaele 0-2, 4-8 und 10 liefern, und die Phase mit Livebild.
- Bestanden (Hardware): eine ganze Messung, 365 Zeilen ohne Luecke, Ende von selbst nach 121 Minuten bei 3336 mV.
# Desktop-App 0.1 in Rust (2026-12-31)
## Bestanden (PC, keine Hardware)
- 14 Tests (cargo test): Karte erkennen, Aufnahmen holen ohne zu ueberschreiben, Update mit Reserve, Abbruch beim Schreiben laesst die alte Datei, jedes kaputte Byte in der APX, Backups, Videos, dazu Claudes Ablaeufe.
- Alle echten Dateien ab 0.9.2, Recovery 5 und 6 und alle DOOM-Dateien richtig erkannt. 0.9.0 und 0.9.1 tragen noch keine Versionsmarke und werden abgelehnt.
- Im Fenster mit nachgemachter Karte: Aufnahmen und Backups bytegleich geholt, 0.9.7 durch 0.9.8 ersetzt mit Reserve, kaputte Datei abgelehnt.
- Karte mitten im Kopieren entfernt: 6 von 109 Dateien da, alle bytegleich, keine halbe Datei, klare Meldung.
## Gefunden und behoben
- Kennung der APX hatte einen Zahlendreher. Die Tests bauten ihre Dateien mit demselben Fehler, erst echte Dateien zeigten ihn. Der Test vergleicht jetzt mit "APXA" und kann echte Dateien pruefen.
- Eine leere zweite Karte wurde vor der Kamera-Karte gewaehlt.
## Offen
- Echte Karte und Kamera im USB-Modus, Auswerfen, Dateiauswahl, Windows an einem echten PC.

# Desktop-App 0.2 (2026-12-31)
- Neu: Seite Optionen mit Versionen, Claude mit der Maus hochheben, tragen und werfen.
- Bestanden (PC): 16 Tests, dazu nachgemachte Maus im echten Fenster (hochheben, werfen, Klick, Schalter), Einstellungen gespeichert, neue Aufnahmen von selbst geholt.
- Offen: Ordnerauswahl ueber den Dialog, alles unter "Offen" von 0.1.

# 0.9.9 - Build 4c951d60c1eb1766 (Restlaufzeit)
- Grundlage: AKKU.TXT der Kamera vom 31.12.2026. Voll (4,11 V) bis 3,4 V in 121 Minuten, im Mittel 247 mA bei 500 mAh (Aufdruck, nicht nachgemessen).
  Spannung beim Lastwechsel: dunkel +34 mV, Livebild rund 8 mV unter hell. Der Strom je Phase laesst sich daraus nicht sicher bestimmen.
- Bestanden (PC): tests/host_test.c spielt die echte Messung ab, von vorn und mit Einschalten zu jeder 5. Minute: ab 5 Minuten hoechstens 6 Minuten daneben, nach 1 Minute hoechstens 12.
  Das ist dieselbe Messung, aus der die Kurve stammt. Ein zweiter Akkulauf waere die ehrlichere Probe.
- Bestanden (PC): 153 Ablaeufe in tests/kern_test.py, neu "akku-restzeit". Zwei Stromausfall-Tests schlugen erst fehl: Der Test zaehlte leere Seiten mit, die gar nicht geschrieben werden
  (69 statt 70 Schreibvorgaenge). Zaehlung berichtigt, danach alle 85 Stromausfall-Ablaeufe bestanden.
- Bestanden (Hardware, Rueckmeldung Palexi-Debug): eingespielt, Akku-Anzeige stimmt.
- Offen (Hardware): Sperre bei fast leerem Akku. DOOM zeigt weiter die Stufe des SDK und kann um einen Balken abweichen.

# Desktop-App 0.2.1 (2026-12-31)
- Claude klatscht beim Werfen platt an Wand, Decke und Boden, ueberschlaegt sich, das Zimmer wackelt. 16 Tests, dazu Werfen im echten Fenster mit nachgemachter Maus.

# Desktop-App 0.2.2 (2026-12-31)
- Fehler (Palexi-Debug): Nach dem Start wurde die Kamera nicht mehr gefunden. Ursache: Linux erkennt sie, oeffnet den Speicher aber nicht von selbst, und die App sah nur offene Laufwerke.
- Neu: Die App oeffnet die Kamera selbst, einmal je Anstecken. Andere Karten bekommen einen Knopf "Oeffnen". Backups werden erst nach der Anzeige gelesen (Kamera: 1,8 MB/s).
- Bestanden (echte Kamera am USB, Linux): von selbst geoeffnet, Auswerfen bleibt zu, "Oeffnen", Abziehen mitten im Lesen. Dazu 18 Tests am PC.
- Bestanden (Hardware, Rueckmeldung Palexi-Debug): neu anstecken bei laufender App, Abziehen.
- Offen: Fotos holen und Update auf echter Karte, Kartenleser, Windows am echten PC.

# Desktop-App 0.3.0 (2026-12-31)
- Neu: Anleitung zum Installieren als Pop-up, mit Bildschirmen der Kamera aus dem Simulator. Eigene Schritte fuer PixelOS, Recovery und DOOM.
- Bestanden (PC): 19 Tests. Im echten Fenster mit nachgemachter Karte und Maus: PixelOS ab dem Kopieren und Recovery bis zum letzten Schritt. Letzter DOOM-Schritt angesehen.
- Offen: "Auswerfen" im Pop-up mit echter Karte (nimmt denselben Weg wie der Knopf oben), Anleitung einmal an der Kamera durchspielen.
- Testfehler gefunden: "usb-schreiben-fragt" und "usb-schreiben-ausschalten" kamen im Simulator nicht mehr in den Schreibmodus, weil nach dem Start von selbst die USB-Seite aufgeht. Sie bestanden, ohne ihn zu pruefen.
  Tastenfolge berichtigt, beide bestehen jetzt wirklich (Bilder angesehen). PixelOS selbst ist unveraendert.

# Desktop-App 0.4.0, Kamera flashen als Beta (2026-12-31)
- Neu: Kamera mit Original-Firmware auf PixelOS umstellen und zurueck, nur Linux. Startbereich zuerst geloescht, zuletzt geschrieben, von hinten nach vorn.
- Bestanden (PC, 31 Tests): Abriss an jeder einzelnen Schreibstelle, danach stimmt der Speicher wieder. Bis zum letzten Schreibvorgang gibt es dabei nie eine gueltige Startkennung. Falsche Kamera, falscher Baustein,
  veraenderter Inhalt, kaputtes Paket und kaputtes Abbild werden abgelehnt, ohne zu schreiben.
- Bestanden (PC, echtes Flash-Programm aus dem SDK mit dessen Chip-Modell, Inhalt = echtes Original-Backup): sichern, flashen, zurueck, Kabel kurz weg, Kabel ganz weg und App neu gestartet. Abbild Byte fuer Byte wie
  spi_image.py + flash_image.py, das Ergebnis startet in kern_sim.
- Bestanden (PC, echtes Fenster mit nachgemachter Maus): beide Richtungen, Abbrechen und Weitermachen.
- Offen: alles an der echten Kamera. Passwortfrage (pkexec), Umschalten in den Bootloader, Tempo, ob die Kamera nach einem Abbruch wirklich von selbst im Bootloader wartet. Windows kann es noch nicht.

# Abschlusstest, Hin und zurueck (2026-12-31, echte Kamera)
- Bestanden: zurueck auf die Original-Firmware mit apxtool. 458 Sektoren geschrieben, der ganze Speicher zurueckgelesen, Pruefsumme wie das Original-Backup.
- Bestanden: PixelOS 0.9.9 mit der Desktop-App 0.4.0 von der Original-Firmware aus geflasht. Das Backup der App war Byte fuer Byte das Original-Backup. Dauer etwa eine Minute (aus den Dateizeiten). Laut Palexi-Debug einwandfrei, PixelOS meldet sich wieder am USB.
- Offen: Rueckweg und Weitermachen nach Abbruch mit der App an der echten Kamera, eine zweite Kamera, Helligkeitsstufen, "Backup zurueck", laengeres Benutzen.

# 0.9.10 - Build 114e427c3e7fa152 (Anleitung beim ersten Einschalten)
- Neu: src/tour.h, acht Seiten. Kommt nur, wenn im Flash keine Einstellungen gemerkt sind. Bis sie fertig oder uebersprungen ist, wird nichts gemerkt. Die USB-Seite wartet so lange.
- Behoben: Nach einem gewonnenen Memory rief Claude "UPDATE DA!", jetzt "GEWONNEN!".
- Bestanden (PC): tests/host_test.c, jede Seite, zurueck, ueberspringen, 60000 zufaellige Schritte.
- Bestanden (PC): 158 Ablaeufe in tests/kern_test.py, neu "anleitung" (4 Ablaeufe: ganz durch, mit Kabel, Strom weg, aus den Optionen). Beim ersten Lauf kam die Anleitung nicht: Das Testabbild enthielt alte Einstellungen. Test berichtigt.
- Bestanden (PC): Flash-Paket 0.9.10 mit der nachgemachten Kamera, Abbild wie die Werkzeuge des SDK.
- Offen (Hardware): alles. Zuerst Update ueber die Karte, dann Optionen -> Anleitung.

# Desktop-App 0.4.1 (2027-01-01)
- Fehler, gefunden von Sonnet: "Zurueck auf Original" ueberschrieb auch fremde Kameras mit gleichem Speicherchip. Jetzt wird der Kameratyp in beide Richtungen geprueft, am zweiten Sektor
  (Startcode des Herstellers, in 26 von 27 Abbildern dieser Kamera gleich; das 27. ist rettung-dump1.bin, dessen Anfang schon nicht stimmt). Damit gilt auch eine fremde Kamera ohne gueltigen Anfang nicht mehr als "halb beschrieben".
- Fehler, gefunden von Sonnet: Scheiterte es vor dem ersten Schreiben, konnte die App "zum Teil beschrieben" melden. Behoben, dann bleibt auch kein offener Vorgang liegen.
- Fehler, gefunden an der Kamera (31.12.2026): Nach "Auf die Karte legen" fehlte noch ein Verzeichniseintrag, Linux schrieb ihn erst spaeter. USB 7 Sekunden danach beendet: PIXELOS.APX unlesbar.
  Die Recovery lehnte sie ab ("Datei ist nicht lesbar") und schrieb nichts. Jetzt meldet die App erst fertig, wenn alles auf der Karte steht.
- Bestanden (PC): 34 Tests, dazu der ganze Weg mit der nachgemachten Kamera samt zwei fremden Kameras in beide Richtungen.
- Offen: der Kartenfehler ist nur aus Protokoll und Karteninhalt erklaert, nicht nachgestellt (virtuelle FAT-Karte braucht Systemrechte). Beim naechsten Update an der echten Karte nachmessen.

# Desktop-App 0.4.2 (2027-01-01)
- Fehler, gefunden an der Kamera: Lag PIXELOS.APX auf der Karte, war aber nicht lesbar, zeigte die App "fehlt". Jetzt steht dort, dass die Karte zuerst repariert werden muss, und "Auf die Karte legen" ist so lange gesperrt.
- Bestanden (PC): 35 Tests, samt dem ganzen Weg mit der nachgemachten Kamera.

# Desktop-App 0.4.3 (2027-01-01)
- Liegt neben der App ein neueres PixelOS (oder ist die Datei auf der Karte kaputt), steht das Update ohne Dateiauswahl bereit.
- Wackelkontakt: Ist die Kamera kurz weg und gleich wieder da, sagt die App das. Passiert es beim Kopieren, gilt das Update nicht als fertig.
- Klarer: Eine kaputte Datei auf der Karte heisst nicht, dass die Kamera kaputt ist. Leere Dateien werden nicht mehr als Reserve aufgehoben.
- Bestanden (PC): 37 Tests, dazu Update mit einem Klick auf einer nachgemachten Karte, Ergebnis Byte fuer Byte gleich. Offen: Wackelkontakt an der echten Kamera.

# PixelOS 0.9.11, Recovery Update 7, Desktop-App 0.4.4 (2027-01-01)
- 0.9.10 per Desktop-App auf die Karte gelegt, Datei dort Byte fuer Byte gleich, von Palexi-Debug an der Kamera installiert.
- Neu: Die Kamera meldet sich am PC als "PIXI Kamera" bzw. "PIXI Speicher" von "PixelOS", im Rettungsmenue als "PIXI Rettungsmenue". Vorher standen dort die Namen des SDK. USB-Nummern (1908:3319, 1908:3318) unveraendert.
- SDK-Patch sdk-patches/usb-name.patch. Kern 1.0 bleibt unveraendert (an der Kamera geprueft), meldet sich im Notfall also noch mit dem SDK-Namen. DOOM ebenso.
- Die Desktop-App erkennt alte und neue Namen. 37 Tests bestanden.
- Simulator: alle Ablaeufe mit 0.9.11 und Recovery 7, dazu das Recovery-Update von 6 auf 7. Das Testabbild enthaelt jetzt die Recovery, die geprueft wird.
- Offen (Hardware): Name am PC, App erkennt die Kamera weiter.

# PixelOS 0.9.12 (Build bb9608ef10814f52), Desktop-App 0.4.5 (2027-01-01)
- Hardware bestanden (Rueckmeldung Palexi-Debug): Helligkeitsstufen, Anleitung beim ersten Einschalten (0.9.10).
- Neu: Nach 30 s ohne Taste wird die Figur nur noch jeden zweiten Schritt gezeichnet (10 statt 20 Bilder je s). Am Kabel nicht, dort gilt die Kamera als benutzt.
- Neu: Versuch auf der Seite Display, Taste RECHTS: sechs Stufen fuer Register 0Fh des Displays (Werk 0x0d01, dann 0x0b01 bis 0x0301). Die Bedeutung der Bits ist angenommen, das Datenblatt war nicht erreichbar.
  Beim Verlassen der Seite und nach jedem Einschalten gilt wieder der Werkswert, gemerkt wird nichts.
- Bestanden (PC): Host-Test, 159 Ablaeufe im Simulator ohne Fehler, neu "display-takt". Ob das Display langsamer wird oder flimmert, kann der Simulator nicht zeigen.
- App: Umschalten zwischen PixelOS, Recovery und DOOM. Recovery 6 auf 7 an der nachgemachten Karte, Datei Byte fuer Byte gleich, alte als Reserve. 37 Tests bestanden.
- Offen (Hardware): Bildtakt-Test, Stromverbrauch, Recovery Update 7, Name am PC.

# Recovery Update 8, PixelOS Companion 0.5.0 (2027-01-01)
- Neu: PixelOS- und Recovery-Update gehen ohne Kabel, wenn der Akku mehr als zwei von fuenf Balken zeigt (rund 3,86 V). Sonst "Akku zu leer". "Backup zurueck" bleibt am Kabel.
- Der Kern 1.0 bleibt unveraendert und verlangt im Notfall weiter das Kabel.
- Die App heisst jetzt PixelOS Companion. Einstellungsordner und Paketname bleiben (pixelos-desktop), damit nichts verloren geht. 37 Tests bestanden.
- Bestanden (PC): Lifeboat-Test, 165 Ablaeufe im Simulator ohne Fehler, neu "update-ohne-kabel", "recovery-ohne-kabel", "akku-zu-leer" (3), Recovery 6 auf 8 und 7 auf 8.
- Offen (Hardware): Update ohne Kabel, Spannung des Akkus waehrend des Schreibens.

# PixelOS 0.9.13 (Build 3ad5413e38bf2ce5) - Bildtakt im Leerlauf (2027-01-01)
- Hardware 0.9.12 (Rueckmeldung Palexi-Debug): Bildtakt-Test wirkt. Hell hoechstens Stufe 2 (0x0b01), dunkel hoechstens 4 (0x0701), ab 4 sieht es komisch aus.
- Neu: Nach 30 s ohne Taste 0x0b01, beim dunkelsten Licht 0x0901. Eine Taste stellt den Werkswert wieder her. Kamera und DOOM starten erst, wenn er wieder gilt. Der Test auf der Seite Display ist entfernt.
- Bestanden (PC): Host-Test, 176 Ablaeufe im Simulator ohne Fehler, neu "display-takt" (3 Ablaeufe).
- Hardware (Rueckmeldung Palexi-Debug): Bildtakt im Leerlauf gut. Ersparnis nicht gemessen.

# Abschlusstest an der Kamera: 0.9.13 und Recovery Update 8 (2027-01-01)
- Bestanden (Rueckmeldung Palexi-Debug): alle Funktionen, Update ohne Kabel, "Backup zurueck" mit Einstellungen und internen Fotos.
- Falsches Bit in PixelOS und Recovery: beide abgelehnt.
- Kaputtes PixelOS mit gueltigen Pruefsummen: eingespielt, "Sicher starten" und USB-Modus gehen, mit dem guten Update gerettet.
- Kaputte Recovery mit gueltigen Pruefsummen: eingespielt, PixelOS laeuft weiter, ueber "NOTFALL 1.0" gerettet.
- Nicht geprueft (Hardware): "Akku zu leer" (nur Simulator), eine halbe Stunde am Stueck.

# PixelOS Companion 0.6.0 (2027-01-01)
- Neu: Die Kamera im Zimmer startet beim Anstecken wie die echte (Text, Balken, Logo) und geht beim Abziehen aus. Der Balken zeigt den echten Lesefortschritt.
- Neu: Ladebalken mit Prozent oben rechts beim Lesen der Karte, eigener Balken fuer die Backups, auch beim Sichern. Logo von PixelOS oben links und als Symbol.
- Bestanden (PC): 38 Tests, neu "kamera_geht_an_und_aus". Ablauf an der nachgemachten Karte mit gebremstem Lesen angesehen.
- Offen (Hardware): Balken und Startbild mit der echten Kamera.

# PixelOS 1.0 (Build 2b1211e92ad27bbd) (2027-01-01)
- Gleicher Inhalt wie 0.9.13, neu sind nur Versionsnummer und Abspann.
- Bestanden (PC): Host-Test, 193 Ablaeufe im Simulator ohne Fehler, Update 0.9.13 auf 1.0 auch mit Stromausfall an 5 Stellen.
- Flash-Paket 1.0 mit der App an der nachgemachten Kamera: flashen, zurueck auf Original, abbrechen und weitermachen bestanden.
- Offen (Hardware): 1.0 selbst.

# PixelOS 1.0.1 (Build 92d12e096558bfef) - Rettungsmenue aus den Optionen (2027-01-01)
- Neu: OPTIONEN -> Rettungsmenue startet die Recovery direkt aus dem Flash (`src/rescue.h`), so wie DOOM von der Karte. Der Flash wird dabei nur gelesen, Kern und Recovery sind unveraendert.
- Fehlt die Recovery oder ist sie kaputt, bleibt PixelOS an, sagt das und bietet den Neustart ins Notfall-Menue an.
- Bestanden (PC): Host-Test, 173 Ablaeufe im Simulator ohne Fehler, neu "rettung-*" (6 Ablaeufe: hin und zurueck, ohne Karte, mit Update, Einstellungen vorher gemerkt, fehlt, kaputt). Update 1.0 auf 1.0.1 auch mit Stromausfall an 5 Stellen.
- Weniger Ablaeufe als bei 1.0 (193), weil das Test-Update 4 statt 6 Sektoren aendert und damit weniger Schreibvorgaenge zum Unterbrechen hat.
- Offen (Hardware): alles.

# PixelOS 1.0.2 (Build 789ae6f129fe9523) und Companion 0.7.0 - Auftraege der App (2027-01-01)
- Neu: Die App legt `PIXELOS/AUFTRAG.TXT` auf die Karte und wirft sie aus. Die Kamera beendet den USB-Modus, liest den Auftrag, antwortet in `PIXELOS/ANTWORT.TXT` und gibt die Karte zurueck (`src/order.h`, `desktop/src/auftrag.rs`).
- Auftraege: HALLO (nur antworten) und RETTUNG (Rettungsmenue oeffnen). Jeder gilt einmal; einen liegen gebliebenen loescht die Kamera, bevor der PC die Karte bekommt.
- Bestanden (PC): Host-Test, 181 Ablaeufe im Simulator ohne Fehler, neu "auftrag-*" (8 Ablaeufe). Update 1.0 auf 1.0.2 auch mit Stromausfall an 5 Stellen. App: 41 Tests, dazu beide Auftraege der App mit dem echten PixelOS im Simulator.
- Der Simulator bildet USB nicht nach: Dass der Befehl zum Auswerfen ueber das Kabel ankommt, ist noch nirgends geprueft.
- Offen (Hardware): alles. Windows: Auftraege gehen noch nicht, dort wirft die App nicht selbst aus.

# PixelOS 1.0.2 an der Kamera (2027-01-01)
- Bestanden (Hardware): Knopf "Rettungsmenue oeffnen" in Companion 0.7.0 bringt die Kamera ins Rettungsmenue. Das Auswerfen kommt also ueber das Kabel an.

# PixelOS 1.0.3 (Build ef96a9a7ac290512) und Companion 0.8.0 - Backup per Knopf (2027-01-01)
- Neu: Auftrag SICHERN (`src/backup.h`, `src/backup_dev.h`). Kopiert den ganzen Flash in `BACKUP/NEU.TMP`, vergleicht, benennt erst dann in die erste freie `PIXInnnn.BIN` um und antwortet mit dem Namen. Die App holt die Datei an den PC. Der Flash wird nur gelesen.
- Die Puffer liegen im Bildspeicher der Kamera, der im USB-Modus frei ist.
- Bestanden (PC): Host-Test, 198 Ablaeufe im Simulator ohne Fehler, neu "auftrag-sichern*" (6 Ablaeufe: zweimal hintereinander, Karte voll, Kabel ab, Kabel wackelt, Karte gezogen, Strom weg). Update 1.0 auf 1.0.3 auch mit Stromausfall an 5 Stellen. App: 41 Tests, dazu alle drei Auftraege mit dem echten PixelOS im Simulator, das geholte Backup ist gleich dem Flash.
- Dabei gefunden und behoben: Der Merker fuer das laufende Backup war beim Einschalten nicht auf null gesetzt.
- Offen (Hardware): alles, auch wie lange ein Backup wirklich dauert. Windows: geht noch nicht.

# PixelOS 1.0.3 an der Kamera (2027-01-01)
- Bestanden (Hardware, Palexi-Debug: "alles schien zu gehen"): Backup per Knopf mit Companion 0.8.0.

# Recovery Update 9 (Build d78e430ae9c7e6bc) und Companion 0.9.0 (2027-01-01)
- Recovery: gibt im Menue die Karte am PC von selbst frei, holt sie fuer jede Arbeit zurueck und fragt nach, wenn der PC geschrieben und nicht ausgeworfen hat. Backups bekommen Datum und Uhrzeit.
- App: Knopf "Nach Updates suchen". Erkennt die Kamera im Rettungsmenue am Laufwerk; die Anleitung springt nach dem Auswerfen weiter.
- Bestanden (PC): 208 Ablaeufe im Simulator ohne Fehler, neu "recovery-usb-*" (7) und "recovery-backup-datum-*" (2). Lifeboat-Test mit vier Dateien, App 41 Tests, Auftraege der App mit dem echten PixelOS. Der Kern baut weiter, geaendert ist er nicht.
- Dabei gefunden und behoben: Tastendruck ging verloren, wenn die Karte gerade freigegeben wurde (jetzt erst nach 2 s ohne Taste); Zeitvergleich konnte sofort statt nach 2 s ausloesen.
- Kleinigkeit fuer den naechsten PixelOS-Build: derselbe Zeitvergleich bei `ejected_at` in `src/main.c`, dort faellt schlimmstenfalls die Sekunde Pause weg.
- Offen (Hardware): alles. USB selbst bildet der Simulator nicht nach.

# PixelOS 1.0.4 (Build 52c1a0b3e9386a9d), Recovery Update 10 (Build 5531e60fc873a708) und Companion 0.9.0 mit neuem Stand (2027-01-01)
- Neu: Update per Knopf. PixelOS gibt den Auftrag im SRAM weiter und startet die Recovery; sie prueft, schreibt, antwortet und startet PixelOS, das die Karte gleich wieder an den PC gibt.
- Neu: PixelOS merkt, ob die App offen ist (`src/link.h`, Patch `usb-beobachten`). Claude klettert auf beiden Seiten durchs Kabel. Neuer Stil mit Laptop, groessere Brille.
- App: zeichnet nur sichtbare Bilder, gibt nur geaenderte an die Grafik, liest Videos und kopiert Aufnahmen stueckweise. Gemessen nebeneinander, 25 s im Leerlauf: 1,2 statt 3,0 % eines Kerns. Arbeitsspeicher im Leerlauf gleich (137 und 135 MB).
- Bestanden (PC): Host-Test, Lifeboat-Test, 208 Ablaeufe im Simulator ohne Fehler, neu "auftrag-update*" (8, auch mit Recovery Update 9) und "usb-app-*" (3). Update 1.0 auf 1.0.4 auch mit Stromausfall an 5 Stellen. App: 44 Tests, dazu alle Auftraege mit dem echten PixelOS im Simulator. Jedes Lebenszeichen der App liest laut Linux genau einen Block vom Datentraeger und schreibt nichts.
- Der Kern baut weiter (ohne gedrehte Figur, sonst reicht sein Speicher nicht), auf der Kamera bleibt er unveraendert.
- Offen (Hardware): alles. Vor allem, ob die Kamera das Lesen der App ueber das echte Kabel sieht, das bildet der Simulator nicht nach. Ruckler sind nicht gemessen, das geht nur an der Kamera. Windows und Mac: noch nicht.

# PixelOS 1.0.4, Recovery Update 10 und Companion an der Kamera (2027-01-01)
- Bestanden (Hardware, Palexi-Debug: "es geht alles"): Update per Knopf, Claude im Kabel, neuer Stil.
- Gefunden: Die Animationen im Rettungsmenue ruckeln. Seit Update 9 wurde am PC nur dreimal je Sekunde gezeichnet, mit drei Schritten auf einmal.

# PixelOS 1.0.5 (Build 76639c4ecbf3738d) und Recovery Update 11 (Build 207064e2103307f5) (2027-01-01)
- Recovery: 20 Schritte je Sekunde, seltener nur waehrend einer echten Uebertragung. Im Simulator gemessen steht das Bild jetzt 40 bis 60 ms, vorher (Update 10) ohne Kabel 90 bis 210 ms und am PC 330 bis 340 ms.
- Claude im Kabel ist wieder raus (Wunsch Palexi-Debug), in PixelOS, in der App und im SDK-Patch.
- Bestanden (PC): Host-Test, Lifeboat-Test, 217 Ablaeufe im Simulator ohne Fehler, neu "recovery-bewegt-*" (2). Update von 1.0 und von 1.0.4 auf 1.0.5 auch mit Stromausfall an 5 Stellen. App: 42 Tests, dazu alle Auftraege mit dem echten PixelOS im Simulator. Der Kern baut weiter.
- Offen (Hardware): alles.

# PixelOS 1.0.7 (Build c0ff52440fb1a8ed) - Code aufgeteilt, Stromtest (2027-01-01)
- `main.c` aufgeteilt in `state.h` und `run_*.h`. Der Inhalt wurde nur verschoben, Zeile fuer Zeile gegen den alten Stand verglichen. 1.0.6 war derselbe Stand ohne das Aufteilen und wurde nie aufgespielt.
- Tempo im Simulator vorher und nachher verglichen (65 Ablaeufe, rund 15000 Bilder): zeichnen, vergleichen und uebertragen je Seite gleich, groesste Abweichung beim ganzen Bild rund 0,1 ms. Laengste Pausen unveraendert.
- Nachgesehen: Die Originalfirmware benutzt keinen Schlafbefehl, sie dreht im Leerlauf leer wie PixelOS. Im SDK sind 144 und 96 MHz belegt. Das Power-Management-Register von OpenRISC (0x4000) kommt in beiden nicht vor, ob der Chip es hat, ist offen.
- Neu: Stromtest auf der Seite Batterie (RECHTS). 60 Phasen zu 8 s, je Phase rund 200 Werte von Akku und Referenz nach `STROM.TXT`. Erst sechs harmlose Arten reihum, dann 96 MHz, abgeschaltete Takte und Schlafbefehl jeweils im Wechsel mit "wie jetzt".
- Auswertung mit erfundenen Werten geprueft: eingebaute Unterschiede kommen auf etwa 0,6 mV genau wieder heraus. Zum Vergleich: Licht voll gegen ganz dunkel machte in der Messung vom 31.12.2026 etwa 22 mV.
- Bestanden (PC): Host-Test, Lifeboat-Test, 226 Ablaeufe im Simulator ohne Fehler, neu "stromtest*" (5). Update von 1.0.4 und 1.0.5 auf 1.0.7 auch mit Stromausfall. Der Simulator kennt weder Strom noch den Licht-Timer, dort wird also nur der Ablauf geprueft.
- Offen (Hardware): der Test selbst.

# PixelOS 1.0.7 an der Kamera: erster Stromtest (2027-01-01)
- Recovery Update 11: Animationen laufen fluessig (Palexi-Debug).
- 1.0.7 ist aufgespielt und hat den Stromtest gestartet, eine Rueckmeldung zur Bedienung steht noch aus. Messwerte aus `STROM.TXT`, Phasen 0 bis 30 brauchbar, Unsicherheit je Wert rund 1,3 mV.
- Licht voll statt gedimmt: -12,6 mV. Licht ganz aus statt gedimmt +0,2, langsames Display -1,7, Bewegung im Bild -0,8, Pausen in der Hauptschleife +1,1: alles im Rahmen der Unsicherheit.
- 96 MHz: laeuft stabil, Testschleife 2393 statt 1593 Ticks. Ohne Gegenprobe +0,6 mV (+-2), also noch nicht entschieden.
- Zwei Fehler im Test: Der Teiler des Messwandlers (0x9174) laesst sich nicht zuruecklesen, nach 96 MHz stand er falsch (Werte ab Phase 32 unbrauchbar). Und SPR 1 (Chip-Kennung nach OpenRISC) gibt es nicht, das Lesen endet mit einem Busfehler. Der Kern hat das sauber gemeldet, die Kamera startete neu. Der Schlafbefehl selbst kam nicht mehr dran.

# PixelOS 1.0.8 (Build e7751730f45f7301) - Stromtest repariert, Ruckler-Messung (2027-01-01)
- Stromtest: nur noch Pausen, 96 MHz, Takte aus, Schlafbefehl, je 7-mal im Wechsel mit "wie jetzt" (56 Phasen). Messwandler fest auf 1 MHz, SPR 1 wird nicht mehr gelesen.
- Ruckler-Messung: Jeder Teil der Hauptschleife wird gestoppt, ab 30 ms gemerkt (je Seite und Teil, dazu die letzten 48). Bericht beim Oeffnen der Seite Batterie nach `RUCKLER.TXT`.
- Bestanden (PC): Host-Test, Lifeboat-Test, 213 Ablaeufe im Simulator ohne Fehler, neu "ruckler". Update von 1.0.4 und 1.0.7 auf 1.0.8 auch mit Stromausfall.
- Offen (Hardware): beide Messungen.
- An der Kamera (2027-01-01, `RUCKLER.TXT`, 371 s): Ruckler-Messung laeuft. Galerie oeffnen 46 ms, Memory 52 ms, Speicher 45 ms, Systeminfo 36 ms, Snake 31 ms, USB-Anmeldung 400 bis 457 ms. Livebild, Foto, Video und Abspielen noch nicht dabei, Stromtest noch offen.
- Zweiter Lauf (2027-01-01, 470 s, mit Kamera): Foto 877 bis 888 ms (mehrere Aufnahmen, Rechnen, Speichern), Kamerastart 191 ms, sonst hoechstens 56 ms, keine Luecke im Livebild. Ein Ruckler zum Beheben war nicht dabei. Ob ein Video abgespielt wurde, geht aus den Daten nicht hervor.
- Stromtest (56 Phasen, je 7 Paare gegen "wie jetzt", Unsicherheit 2 Standardfehler): Pausen +0,25 mV (+-0,46), 96 MHz -1,97 (+-1,43), Takte aus -0,12 (+-0,57), Schlafbefehl +0,30 (+-0,67). Keine Idee spart messbar, alle liefen stabil. Der Neustart beim Verlassen der Seite ist gewollt (USB war abgemeldet), FEHLER.TXT ohne neuen Eintrag.

# PixelOS 1.0.9 (Build 1069617eca349c29) - fuer den Schlusstest zu 1.1 (2027-01-01)
- Strom- und Ruckler-Messung wieder ausgebaut. Licht dimmt nach 15 statt 30 s.
- Bestanden (PC): Host-Test, Lifeboat-Test, 207 Ablaeufe im Simulator ohne Fehler. Update von 1.0.4 und 1.0.8 auch mit Stromausfall.
- Hardware (Rueckmeldung Palexi-Debug): Schlusstest bestanden ("geht alles"). Animationen in den Menues haken manchmal, DOOM laeuft super.

# PixelOS 1.0.10 (Build 1c2f35e607bf99e1) - ohne Bremse im Leerlauf (2027-01-01)
- Ursache der Haker in den Menues: Im Leerlauf wurde absichtlich nur jeder zweite Schritt gezeichnet und das Display lief langsamer, seit 1.0.9 schon nach 15 s. Die Ruckler-Messung sah das nicht, weil sie nur lange Blockaden zaehlt. Beides ausgebaut, das Dimmen bleibt.
- Neu: "leerlauf-fluessig" misst die Schritte in den Optionen nach dem Dimmen. 1.0.9: 0 Schritte nach rund 50 ms, jetzt 27 (der Rest ist Stillhalten mit Absicht).
- Bestanden (PC): Host-Test, Lifeboat-Test, 206 Ablaeufe im Simulator ohne Fehler. Update von 1.0.4 und 1.0.9 auch mit Stromausfall.
- Hardware (Rueckmeldung Palexi-Debug): laeuft gut, Freigabe fuer 1.1.

# PixelOS 1.1 (Build d9c62d2997de7420) - fertige Version (2027-01-01)
- Wie 1.0.10, neu sind nur Versionsnummer und eine Zeile im Abspann. Dazu App 0.10.0 und Recovery "Update 11".
- Bestanden (PC): Host-Test, Lifeboat-Test, 206 Ablaeufe im Simulator ohne Fehler. Update von 1.0 und 1.0.10 auch mit Stromausfall. App: 44 Tests, dazu der ganze Flash-Weg mit `PixelOS-1.1.PXF` am nachgemachten Chip (Kern und Flash-Programm unveraendert seit 1.0).
- "leerlauf-fluessig" war im ersten Lauf rot: Der Test traf einen Moment, in dem Claude oft stillhaelt. An fuenf Stellen nachgemessen, 1.0.10 und 1.1 gleich, 1.0.9 ueberall 0 schnelle Schritte. Der Test misst jetzt beim Tippen (71 zu 0) und ist bestanden.

# 1.1, Ausgabe zum Herunterladen, und PixelOS Companion 1.0.0 (01.01.2027)
- Im Abspann und in der App steht jetzt Palexi-Debug. Sonst ist die Kamera-Fassung wie vorher (Build 3621176d7d16a442).
- Hardware (Rueckmeldung Palexi-Debug): Companion unter Windows mit allem, auch Flashen: zurueck auf die Original-Firmware und wieder PixelOS. Am Mac Starten, Erkennen, Fotos, Auswerfen und Backup.
- Der neue Build mit dem geaenderten Abspann lief nur am PC, nicht an der Kamera.

# 1.1.1 - USB-Frage auch unter Windows
- Gemeldet: Am Windows-PC geht die Kamera nicht von selbst auf die USB-Seite. Vermutete Ursache: Windows richtet ein Geraet ohne Treiber nicht fertig ein, und die Kamera wartete genau darauf.
- Jetzt reicht es, dass ein PC die Kamera eine Sekunde lang anspricht. Ein Ladegeraet tut das nie.
- kern_sim kennt dafuer "gegenstelle windows" und "gegenstelle ladegeraet", neu die Ablaeufe `usb-fragt-unter-windows` und `usb-fragt-nicht-am-ladegeraet`.
- Erster Bau an der echten Kamera: Die Frage kommt unter Windows („ok geht“, 02.01.2027). Aber danach galt auch ein Ladegeraet als PC, ausser die Kamera war vorher ganz aus.
- Ursache: Der USB-Teil merkt das Abziehen nicht und behaelt den letzten PC. Jetzt sagt PixelOS es ihm (`apx_usb_unplugged`, sdk-patches/usb-vergessen.patch). kern_sim merkt sich den PC nun genauso, neu die vier Ablaeufe `usb-ladegeraet-nach-...`. Der erste Bau faellt dort durch, der zweite besteht.
- Offen (echte Kamera): zweiter Bau. Das Rettungsmenue gibt die Karte unter Windows weiter nicht von selbst her (Recovery unveraendert).
