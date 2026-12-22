# Raster Flow LTR · Die Messungen im Bild

[Projektziel](../README.de.md) · [English](README.md) · [Messwerte als CSV](measurements.csv) · [Interaktive Ansicht herunterladen](https://raw.githubusercontent.com/Kosello/raster-flow-ltr/raster-flow-3.44/raster-flow/visuals/atlas.html)

**123 Vergleiche in 14 Testgruppen.** Für die interaktive Ansicht [atlas.html](atlas.html) herunterladen und lokal öffnen. Sie funktioniert offline. Testgruppe, Skalierung und Sortierung sind wählbar. Jede Zeile zeigt beim Aufklappen die Anzahl der Messungen und, soweit vorhanden, die Einzelwerte oder die Faktoren der Messpaare. Für viele Gruppen lässt sich auch das 95. Perzentil anzeigen.

Die Messungen stammen aus früheren Windows-Piloten mit synthetischen Daten. Sie dokumentieren die Entwicklung vor dem vollständigen Neubau. Die Vergleichsversion steht in jeder Grafik. **2×** bedeutet halbe Wartezeit, **0,8×** bedeutet 25 % mehr Wartezeit. Unterschiede nahe 1× können durch die übrige Rechnerlast entstehen. Die Faktoren mehrerer Entwicklungsstufen lassen sich nicht multiplizieren.

## 1 · Wie viel bringt das im Alltag?

![Im Raster-Piloten war die erste große Ansicht 4,72-mal und die Wiederholung 1,35-mal so schnell. Im HiDPI-Piloten erreichten beschriftete Punkte bei 150 Prozent den Faktor 2,77.](overview.de.svg)

Für den großen Ausschnitt wurden aus jedem der zwölf GeoTIFFs 6.000 × 4.480 Pixel auf 750 × 560 Ausgabepixel abgebildet. Je zwei Durchgänge liefen in umgekehrter Reihenfolge. Die 32 verglichenen Ausschnittbilder stimmten für dieselbe Aufgabe überein. Für die gesamte Karte mit 25 Ebenen überschritt das Original mit Standardeinstellungen das Zeitlimit von 40 Sekunden. Deshalb gibt es dafür keinen Geschwindigkeitsfaktor.

## 2 · Was passiert beim Bearbeiten?

![27 Vergleiche für Verschieben, Auswählen und Rückgängig bei drei Skalierungen. Die Faktoren reichen von 1,22 bis 1,72.](edit.de.svg)

Die Eingabe unterbrach das Neuzeichnen im Kartenfenster. Je Kombination und Version gab es 20 Aktionen mit einer GeoPackage-Ebene aus 10.000 Objekten. Für die Polygone verkürzte sich die Wartezeit nach dem Verschieben bei 125 % um rund 40 %.

## 3 · Wie verändern Auflösung und Beschriftung das Ergebnis?

![27 Vergleiche für Punkte, Linien und Polygone. In 4K erreichten Polygone bei 200 Prozent den Faktor 1,75.](redraw.de.svg)

Je Fall und Version wurden 36 Durchläufe bei 1.440 × 900 logischen Pixeln, 20 bei 3.840 × 2.160 physischen Pixeln oder 14 mit Beschriftungen ausgewertet. Das letzte Diagramm misst den kompletten Zeichenauftrag einschließlich Text. In diesen drei Gruppen und den drei Bearbeitungstests stimmten **1.170 von 1.170** Bildpaaren überein.

## 4 · Wie lange blockiert die Oberfläche?

![Beim Verschieben während des Kartenaufbaus gingen die längsten Pausen pro Aktion im Smooth-Piloten je nach Skalierung und Geometrie um Faktoren von 1,20 bis 2,71 zurück.](smooth.de.svg)

Hier ist der HiDPI-Pilot die Referenz. Bei je 936 Aktionen im Test sank die Zahl der Aktionen mit einer Pause über 8 ms von 433 auf 41. Der folgende Flow-Pilot hatte bei 200 % noch einmal kürzere typische Pausen. Bei 125 % fiel er teils zurück, etwa bei Polygonen auf **0,83×**. Der optionale Windows-Pilot schaltet diesen zusätzlichen Zeichenweg standardmäßig erst ab 200 % ein.

## 5 · Was passiert bei vier schnellen Eingaben?

![Beim Wechsel von Navigation zu Vorschau sank die typische Spitzenpause am Desktop auf etwa ein Drittel, die Zeit bis zur fertigen Karte sank nur leicht.](preview.de.svg)

Zwei Zooms und zwei Verschiebungen innerhalb von 480 ms. Auf dem Desktop sank der Median der Spitzenpause von 184,02 auf 65,16 ms. Insgesamt traten in je zwei Läufen 33 beziehungsweise 5 Pausen über 50 ms auf. Der Speicherbedarf stieg im Median von 4,67 auf 4,70 GB. Das erklärt, warum wir Bedienpausen, vollständige Kartenbilder und Speicher getrennt betrachten. [Einzelwerte und Testaufbau](../PERFORMANCE.md)

Die Gruppe „XXL · Weiterzoomen“ in der interaktiven Ansicht verwendet einen anderen Ablauf mit zwei Aktionen, 500 ms Abstand und 690 × 244 Bildpunkten. Sie hat eine andere Referenz. Beide Versuche messen Qt-Timerpausen im Offscreen-Betrieb. Daraus lässt sich keine Bildrate am Monitor ableiten.

## 6 · Frühe Messungen und Spezialfälle

![Projektdateien einlesen, Navigieren mit zwölf Vektorebenen und gezielte Spezialfälle mit einer eigenen Skala.](early.de.svg)

Die neun Werte aus dem frühen [Balkendiagramm](tempo.html) sind separat archiviert. Beim Öffnen zählt die Zeit zum Einlesen des Projekts ohne Programmstart. Der Faktor 42,7× betrifft ausschließlich das Zählen der Treffer bei zwei Tabellen mit je 3.200 identischen Schlüsseln ohne Zeilenausgabe. Für den Symboltest wurden pro Punkt sechs gedrehte Marker gezeichnet. Die späteren Kontrollläufe im HiDPI-Piloten ergaben mit vier Threads 26,92× für generierte und 1,36× für einfache Symbole.

Im Messatlas steht die Attributtabelle separat. Die Cache-Tests betreffen ausgewählte Zeilen aus einem teilweise gefüllten Zwischenspeicher mit 10.000 oder 100.000 IDs. Weitere 100 Objekte lagen außerhalb. Der Vorteil bei einer Direktabfrage lässt sich nicht auf das Öffnen der gesamten Tabelle übertragen.

## Poster

| Frühe Piloten und QGIS-Original | Navigation und Vorschau |
| --- | --- |
| [![Schneller durch die Karte](tempo.png)](tempo.png) | [![Flüssiger durch große Karten](xxl.png)](xxl.png) |

Die Geländemotive wurden mit KI illustriert. Die Zahlen stammen aus den jeweiligen Messreihen. Die Motive zeigen keine Bildschirmaufnahmen aus QGIS.
