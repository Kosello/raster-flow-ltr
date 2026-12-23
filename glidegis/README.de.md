<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/icons/glidegis-wordmark-light.svg">
  <img src="../images/icons/glidegis-wordmark.svg" width="410" alt="GlideGIS">
</picture>

GlideGIS ist ein unabhängiger, experimenteller Fork von [QGIS 3.44.17](https://github.com/qgis/QGIS/tree/final-3_44_17). Der Schwerpunkt liegt auf Windows x64 und lokalen Daten. Der Fork ist keine offizielle QGIS-Ausgabe.

[Projektseite](../README.md) · [Roadmap](ROADMAP.de.md) · [Diagramme und Poster](visuals/README.de.md) · [Bauanleitung und Tests](BUILD.md) · [Messwerte und Grenzen](PERFORMANCE.md) · [Originaldokumentation](../README.upstream.md)

## GlideGIS Desktop

Unter Windows heißt die Anwendung <code>GlideGIS.exe</code>. Der [portable Starter](windows/Start%20GlideGIS.cmd) legt das Profil neben dem Programm ab. Hier findest du das [Startbild](../images/splash/glidegis.png) und die [Bauanleitung für Windows](BUILD.md#windows-desktop).

## Wozu gibt es dieses Repository?

GlideGIS richtet sich an Menschen, die täglich große Karten prüfen und bearbeiten. Stell dir vor, du vergleichst Gebäudeumrisse mit mehreren übereinanderliegenden Luftbildern. Du zoomst hinein, verschiebst die Karte noch während des Bildaufbaus, versetzt einen Stützpunkt und machst die Änderung rückgängig. **Du sollst bei jedem Schritt weiterarbeiten können, auch wenn QGIS im Hintergrund noch große Datenmengen verarbeitet.**

QGIS 3.44.17 dient als feste Vergleichsbasis. Das Repository macht die Änderungen am Kartenaufbau und am Datenzugriff nachvollziehbar. Entwickler können einen Engpass mit demselben Projekt reproduzieren, verschiedene Lösungen vergleichen und die Bildqualität und Daten prüfen. Vorrang haben Wartezeiten, die beim Arbeiten immer wieder auftreten. Programmstart und kleine Vorteile in Einzelmessungen kommen später.

| Arbeitsablauf | Ziel | Woran wir den Erfolg messen |
| --- | --- | --- |
| Mehrmals hintereinander zoomen und verschieben | Überholte Lesevorgänge abbrechen, früh eine brauchbare Vorschau anzeigen und den aktuellen Ausschnitt bevorzugen | Bedienpausen und Zeit bis zur fertigen Karte getrennt messen |
| Viele Gebäude, Linien oder Punkte über Luftbildern bearbeiten | Unveränderte Ebenen wiederverwenden, Auswahl und Beschriftung aktuell halten | Kartenbilder nach Bearbeitung, Rückgängig, Maßstabswechsel und Abbruch vergleichen |
| Große Tabellen oder räumliche Daten verknüpfen | Unnötige Lesevorgänge und Mehrfachvergleiche vermeiden | Treffer, nicht zugeordnete Objekte, Attribute und Geometrien prüfen |

**Ein schnelleres Ergebnis muss fachlich stimmen.** Wir vergleichen Endbilder und Daten mit der Referenz, messen Speicherspitzen und wiederholen die Läufe in wechselnder Reihenfolge. Eine Karte kann früher fertig sein und trotzdem die Bedienung länger blockieren. Der [Versuch mit Rasterübersichten](PERFORMANCE.md#separate-experiment-and-open-work) zeigt genau diesen Zielkonflikt. Bestehende QGIS-Projekte und Datenformate sollen kompatibel bleiben. Der Fork führt kein eigenes Projektformat ein.

**[Als Nächstes auf der Roadmap](ROADMAP.de.md)** stehen schnellere Rastervorschauen beim Herauszoomen und das Zeichnen dichter Gebäudeebenen. Detailansichten und Exporte sollen exakt bleiben.

**Mit KI weiterentwickelt.** Bei der Weiterentwicklung dieses Forks kam OpenAI Codex zum Einsatz. Die KI unterstützte die Quellcodeanalyse, die Umsetzung der Optimierungen, automatisierte Tests, die Auswertung der Messungen und die Dokumentation. Der Fork fügt QGIS keine KI-Funktion hinzu. Vor dem produktiven Einsatz sollten die Änderungen unabhängig geprüft und mit eigenen Testdaten erprobt werden.

## Messungen auf einen Blick

[![Vergleich mit QGIS 3.44.17 für Raster, Bearbeitung und Beschriftung](visuals/overview.de.svg)](visuals/README.de.md)

[Alle Diagramme und beide Poster](visuals/README.de.md) · [123 Vergleiche als CSV](visuals/measurements.csv)

Die Balken zeigen frühere Windows-Piloten im Vergleich zum Original. Beim ersten großen Ausschnitt aus zwölf GeoTIFFs war der Raster-Pilot 4,72× so schnell, beim erneuten Aufruf 1,35×. Die Testgruppen haben unterschiedliche Ausgangsbedingungen.

## Was ist enthalten?

- **Raster und Navigation.** Große lokale GeoTIFFs können bei überlappenden Zeichenaufträgen einen zweiten Lesezugriff wiederverwenden. Abgebrochene Lesevorgänge können früher enden.
- **Zwischenbilder.** Zwei zusätzliche CPU-Threads können ältere Bilder für den aktuellen Kartenausschnitt vorbereiten. Stimmen Bildinhalt, Ausschnitt und Skalierung noch überein, kann QGIS Zwischenergebnisse erneut anzeigen. Neue Inhalte werden beim nächsten Aktualisierungstakt berücksichtigt.
- **Vektoren und Beschriftung.** Der Fork vermeidet in geeigneten Fällen erneutes Zeichnen unveränderter Ebenen und berechnet Textlayouts innerhalb eines Zeichendurchlaufs seltener neu.
- **Verknüpfungen.** Der Quellstand enthält die optimierten räumlichen und tabellarischen Verknüpfungen. Für Tests mit dem Windows-Piloten gibt es zusätzlich einen separaten Processing-Anbieter.
- **Lokale Verarbeitung.** Die Änderungen fügen keine KI, Telemetrie oder externen Rechendienste hinzu. Bereits vorhandene Netzwerkfunktionen und Plugins von QGIS bleiben verfügbar.

## Was bedeutet das im Test?

Beim schnellen Zoomen und Verschieben in einer Testkarte mit 25 Ebenen sank der Median der längsten gemessenen Bedienpause von **184 auf 65 ms**. Die fertige Karte brauchte **4,39 statt 4,75 Sekunden**. Verglichen wurden die beiden Entwicklungsversionen „Navigation“ und „Vorschau“ in je zwei Desktop-Läufen. Die Ergebnisse können je nach Projekt und Rechner abweichen.

Der Versuch mit zusätzlichen Rasterübersichten ist getrennt dokumentiert. Die Karte wurde schneller fertig, aber einzelne Bildpunkte wichen ab und die längste Pause nahm zu. Daher ist diese Variante hier nicht aktiviert.

## Wie kann ich den Fork ausprobieren?

1. Das [GlideGIS-Repository](https://github.com/Kosello/raster-flow-ltr) mit dem voreingestellten Branch klonen. Die Änderungen sind bereits im Quellcode enthalten.
2. Die [Bauanleitung](BUILD.md) und die [QGIS-Buildhinweise](../INSTALL.md) für die benötigten Abhängigkeiten lesen. Das GitHub-Quellarchiv muss kompiliert werden.
3. Ein eigenes Testprofil verwenden und Projektkopien öffnen. Erst die Bildvergleiche prüfen, dann mit eigenen Daten testen. Die vorhandene QGIS-Installation kann parallel erhalten bleiben.

Die Windows-Binärdateien, persönlichen Profile und großen Testbilder sind nicht Bestandteil dieser Veröffentlichung. Der Desktop wurde unter Windows x64 neu gebaut. Im [Testbericht](BUILD.md#validation-scope) sind auch die offenen Fehler aufgeführt.

## Lizenz

Die Änderungen stehen wie der QGIS-Quellcode unter der [GNU GPL Version 2 oder später](../COPYING). Die Urheber- und Lizenzhinweise des Ausgangsprojekts bleiben erhalten. Für enthaltene Drittanbieterkomponenten gelten die jeweiligen Hinweise. QGIS ist eine Marke von QGIS.org.
