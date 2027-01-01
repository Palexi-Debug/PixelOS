# Wie DOOM auf 70 FPS kam

Stand 31.12.2026, von Claude. Gleiche Kamera, 144 MHz, 220×176, keine Übertaktung, gleiche Bildqualität.

## Ergebnis, an der Kamera gemessen
| | vorher | nachher |
|---|---|---|
| Frei gespielt | 31,2 ms (32 FPS) | 14,2 ms (70 FPS) |
| Langsamstes Bild | 48 ms | 33 ms |
| Mittel von sechs festen Stellen | 29,5 ms (34 FPS) | 14,8 ms (68 FPS) |
| CPU-Zeit je Bild (feste Stellen) | 17,3 ms | 13,6 ms |
| Warten aufs Display (feste Stellen) | 12,2 ms | 1,2 ms |

Die beiden freien Läufe sind nicht derselbe Weg durchs Level. Der faire Vergleich sind die sechs Stellen.

## 1. Größter Gewinn: die Übertragung sofort starten (rund 11 ms)
Zwei Bildpuffer und DMA gab es schon, trotzdem lief nichts gleichzeitig. `apx_display_blit_nv21()` reiht ein Bild nur ein. Erst der neunte Aufruf von `apx_display_poll()` startet die DMA, und die kamen erst beim Warten im nächsten Bild. DOOM hat also gemalt und danach noch eine ganze Übertragung abgewartet.

Die Lösung steht in `plat_present()` (`firmware/port/plat.c`):
```c
const uint32_t sent = apx_display_dma_transfers();
for (unsigned i = 0; i < 16u && apx_display_dma_transfers() == sent; i++) apx_display_poll();
```
Das kostet gut eine halbe Millisekunde, danach läuft die Übertragung neben dem nächsten Bild. Sie bremst das Malen kaum.

## 2. Befehlscache (zusammen mit der Anordnung der Bildebenen rund 4 ms)
Gemessen: 8 KB, 1-fach, 16 Byte je Zeile, ein Fehlgriff kostet rund 39 Takte. Die Funktionen einer Wandspalte lagen verstreut und warfen sich gegenseitig hinaus. Jetzt liegen Wände, BSP-Lauf und Böden in eigenen Abschnitten hintereinander (`.text.hot_wall`, `.text.hot_wall_z`, `.text.hot_plane` in `linker/doom.ld`). Seltener laufender Code ist auf Größe übersetzt, die Spaltenschleife weniger ausgerollt.

## 3. Der Nachbau war falsch
Er nahm eine sofort startende Übertragung und einen besseren Cache an und zeigte deshalb 74 bis 77 FPS. Nach dem Eichen sagte er 14,4 ms voraus, gemessen wurden 14,8 ms.

## Neu danach
- **Metall-Statusleiste** aus der Grafik der WAD, mit Blut je nach Leben. Am PC höchstens 0,4 ms langsamer.
- **FPS-Begrenzer** (Optionen, FPS-LIMIT): aus, 60, 50, 40, 35, 30. Das fertige Bild wartet auf seinen Zeitpunkt (`wait_turn()` in `firmware/port/i_system_jt5295.c`). Kommt ein Bild viel zu spät, wird nichts nachgeholt.
- Im Nachbau, `sim/keys-tour.txt`, Mittel je Bild: aus 17,7 ms, 60 → 18,0 ms, 50 → 20,2 ms, 40 → 24,9 ms, 35 → 28,5 ms, 30 → 33,2 ms. Bei 60 schafft diese Strecke das Limit nicht ganz.

Leiste und Begrenzer sind an der Kamera **noch nicht** getestet. Das Spiel selbst rechnet weiter mit 35 Schritten je Sekunde.

## Grenzen und offene Punkte
- Eine Übertragung dauert rund 11,5 ms, mehr als etwa 87 FPS gehen so nicht.
- Teuerster Teil sind jetzt die Wände: 8,1 ms je Bild beim freien Spielen, Böden und Decken 3,0 ms.
- Der Begrenzer wartet aktiv. Ob er Akku spart, ist nicht gemessen.
- Spielstände (fünf Plätze) und Optionen liegen auf der Karte. Gespeichert wird der ganze Zustand des Levels, geprüft mit Byte-Vergleich nach dem Laden und mit Stromausfall nach einzelnen Kartenblöcken. Am PC bestanden, an der Kamera noch offen.

Alle Rohwerte: [messungen/](messungen/README.md), Tabelle: [messungen/VORHER-NACHHER.md](messungen/VORHER-NACHHER.md).
