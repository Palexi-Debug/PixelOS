# DOOM: Messung an der Kamera (31.12.2026)

Erste echte Messwerte, Build `90f1c831e3bc8314` (`-DDOOM_MESSEN=1`), Kern 1.0. Die ersten beiden Verbesserungen sind inzwischen eingebaut, Zahlen dazu: [VORHER-NACHHER.md](VORHER-NACHHER.md). An der Kamera bestätigt.

| Datei | Inhalt |
|---|---|
| `kamera-1.txt` | Rohwerte der Kamera (`DOOMMESS.TXT`). 1 T = 1/32768 s |
| `kamera-2.txt` | Rohwerte der Kamera mit den Verbesserungen |
| `nachbau-alt.txt` | gleiche Messung im PC-Nachbau vor dem Eichen |
| `nachbau-geeicht.txt` | dasselbe nach dem Eichen |
| `nachbau-schnell.txt` | Nachbau mit den Verbesserungen |
| `vergleich.txt` | Kamera neben geeichtem Nachbau, aus `sim/eichen.py KAMERA NACHBAU` |

## Ergebnis
- Gespielt: 1405 Bilder, im Mittel 31,2 ms je Bild (32 FPS), langsamstes Bild 48 ms.
- Davon je Bild: Wände 13,5 ms, Böden und Decken 3,5 ms, Figuren 0,7 ms, Spiellogik 0,4 ms, Warten aufs Display samt Abfrage 12,2 ms.
- Sechs feste Stellen in E1M1: 23 bis 35 ms je Bild mit Display, 11 bis 23 ms ohne.

## Bremse 1: Rendern und Übertragung überlappen nicht
Das korrigiert unsere erste Annahme, die Überlappung sei schon da. Zwei Bildpuffer und DMA gibt es, aber `apx_display_blit_nv21()` reiht das Bild nur ein. Jeder Aufruf von `apx_display_poll()` schickt einen von acht Befehlen, erst der neunte startet die DMA. Nach dem Einreihen fragt DOOM kaum noch ab, also beginnt die Übertragung meist erst beim Warten im nächsten `plat_present()`. Das kostet rund 12 ms je Bild.

Beleg: Der Abstand zwischen „mit Display“ und „ohne Display“ ist an allen sechs Stellen etwa 12 ms, eine ganze Übertragung dauert 11,7 ms. Bildet der Nachbau das verspätete Starten nach, trifft er alle sechs Stellen auf 0,2 ms.

Folge für die Messdatei: Bei „lesen 64 KB alle 16 mit Display“ war das Bild nur eingereiht. Ob die laufende DMA den Speicher bremst, ist damit **noch nicht gemessen**.

## Bremse 2: Caches
| Eigenschaft | gemessen |
|---|---|
| Befehlscache | 8 KB, 1-fach, 16 Byte je Zeile, Fehlgriff rund 39 Takte |
| Datencache | 8 KB, 2-fach, 16 Byte je Zeile, Fehlgriff rund 36 Takte, Zurückschreiben rund 26 |
| Malnehmen und Teilen | je rund 14 bis 17 Takte, `FixedMul` braucht vier Malnehmen |

Die Zahlen sind aus den Zeiten abgeleitet, nicht aus einem Datenblatt. Im geeichten Nachbau kosten Fehlgriffe im Befehlscache rund 31 % der Zeit je Bild (19.700 Stück). `R_DrawColumn`, `R_DrawSegTextureColumn` und die Wandschleife in `R_Subsector` liegen zu weit auseinander und können sich im 1-fachen Cache gegenseitig verdrängen.

## Der Nachbau
Er nahm 32 Byte je Zeile, einen 2-fachen Befehlscache und sofort startende Übertragungen an, daher die falschen 74 bis 77 FPS. Geeicht liegt er bei Wänden, Böden und ganzen Bildern an den sechs Stellen meist auf 2 bis 6 % an der Kamera. Grenzen: Einzelbefehle rechnet er noch zu schnell (`nop` 1,1 statt 2,3 Takte in kurzen Schleifen), die Abfrage ohne Display zu langsam.

## Nächste Schritte
1. Übertragung direkt nach dem Einreihen starten. Obergrenze des Gewinns: rund 12 ms je Bild.
2. Die Funktionen einer Wandspalte und einer Bodenzeile im Speicher zusammenlegen, je Gruppe unter 8 KB.
3. Danach Daten-Fehlgriffe und Malnehmen verringern.
4. Bilder gegen die alte Fassung vergleichen, wieder an der Kamera messen.

Keine Übertaktung, keine schlechtere Bildqualität. DOOM bleibt auf der SD-Karte.
