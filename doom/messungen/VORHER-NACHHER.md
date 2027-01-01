# DOOM schneller: vorher und nachher

**An der Kamera bestätigt am 31.12.2026.** Vorher: `kamera-1.txt`, Build `90f1c831e3bc8314`. Nachher: `kamera-2.txt`, Build `30b4454d6738861e`. Gleiche sechs Stellen in E1M1, je 30 Bilder.

| Stelle | vorher | nachher | CPU vorher | CPU nachher | Warten aufs Display vorher | nachher |
|---|---|---|---|---|---|---|
| 0 | 31,0 ms (32 FPS) | 15,6 ms (64 FPS) | 18,8 ms | 14,8 ms | 12,2 ms | 0,9 ms |
| 1 | 35,0 ms (29 FPS) | 17,6 ms (57 FPS) | 22,7 ms | 16,7 ms | 12,2 ms | 0,9 ms |
| 2 | 27,4 ms (36 FPS) | 13,8 ms (73 FPS) | 15,2 ms | 12,9 ms | 12,2 ms | 0,9 ms |
| 3 | 23,3 ms (43 FPS) | 11,5 ms (87 FPS) | 11,2 ms | 8,9 ms | 12,1 ms | 2,6 ms |
| 4 | 24,9 ms (40 FPS) | 11,5 ms (87 FPS) | 12,8 ms | 10,3 ms | 12,1 ms | 1,1 ms |
| 5 | 35,2 ms (28 FPS) | 18,9 ms (53 FPS) | 23,0 ms | 18,0 ms | 12,2 ms | 0,9 ms |
| **Mittel** | 29,5 ms (34 FPS) | 14,8 ms (68 FPS) | 17,3 ms | 13,6 ms | 12,2 ms | 1,2 ms |
| **frei gespielt** | 31,2 ms (32 FPS) | 14,2 ms (70 FPS) | 19,0 ms | 12,8 ms | 12,2 ms | 1,4 ms |

CPU = Wände, Böden, Figuren, Spiellogik und Statusleiste. "Warten aufs Display" enthält die Abfrage von Tasten, USB und Display.

Frei gespielt: langsamstes Bild vorher 48,2 ms, nachher 33,2 ms. Die beiden Läufe sind nicht derselbe Weg durchs Level, der faire Vergleich sind die sechs Stellen.

Der geeichte Nachbau hatte im Mittel 14,4 ms vorhergesagt.

## Übertragung zum Display
Eine Übertragung dauert weiter rund 11,7 ms. Sie ist nicht schneller geworden, läuft jetzt aber neben dem Malen. Mehr als etwa 85 FPS gehen damit nicht.

## Was wie viel gebracht hat (Mittel der sechs Stellen, Nachbau)
| Änderung | Gewinn je Bild |
|---|---|
| Übertragung sofort nach dem Einreihen starten (`port/plat.c`) | **11,2 ms** |
| Malfunktionen im Speicher zusammenlegen, Bildebenen neu anordnen (`r_hotpath.iwram.c`, `linker/doom.ld`, `port/plat.c`) | 3,9 ms |

Ausprobiert und verworfen: Entfernung und Schrittweite je Bodenzeile zwischenspeichern, kein messbarer Gewinn.

## Größter Engpass und Ursache
Das fertige Bild wurde nur eingereiht. Den Start der DMA erledigt erst der neunte Aufruf von `apx_display_poll()`, und so oft wurde erst beim Warten im nächsten Bild abgefragt. Malen und Übertragen liefen deshalb nacheinander statt gleichzeitig, das kostete rund 12 ms je Bild. An zweiter Stelle standen Fehlgriffe im 8 KB großen, 1-fachen Befehlscache.

## RAM
| | vorher | nachher |
|---|---|---|
| Programm, Teil 1 (`.doom_image`) | 357.712 | 355.536 |
| Puffer und Variablen, darin 256 KB Spielspeicher | 549.536 | 549.536 |
| SDK und Laufzeit | 116.472 | 116.472 |
| Heap, Stapel, Display-Bereich | 92.032 | 92.032 |
| Reserviert für `DOOM.WAD` | 1.572.864 | 1.572.864 |
| **Summe in Byte** | **2.688.616** | **2.686.440** |

Das sind 64 % der 4 MB. Es ist die feste Belegung aus der ELF-Datei, kein Spitzenwert im Betrieb.

## Geprüft
- Bilder gegen die alte Fassung: vier Tastenabläufe ohne und einer mit Zwischenbildern, 0 Abweichungen (Startbilder vor Bild 200 bei zwei Abläufen nicht gewertet).
- Kern-Simulation: DOOM starten, zurück zu PixelOS, Ergebnisdatei auf die Karte schreiben, bestanden.
- Die laufende DMA bremst das Malen an der Kamera kaum: Wände, Böden und Figuren brauchen mit und ohne Display fast gleich lang (`kamera-2.txt`).
