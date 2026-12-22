# Raster Flow LTR

Raster Flow LTR ist ein unabhängiger, experimenteller Fork von [QGIS 3.44.17](https://github.com/qgis/QGIS/tree/final-3_44_17). Ziel ist, dass du während des Kartenaufbaus weiter zoomen, verschieben und bearbeiten kannst. Der Schwerpunkt liegt auf Windows x64 und lokalen Daten. Der Fork ist keine offizielle QGIS-Ausgabe.

**Mit KI weiterentwickelt.** Bei der Weiterentwicklung dieses Forks kam OpenAI Codex zum Einsatz. Die KI unterstützte die Quellcodeanalyse, die Umsetzung der Optimierungen, automatisierte Tests, die Auswertung der Messungen und die Dokumentation. Der Fork fügt QGIS keine KI-Funktion hinzu. Vor dem produktiven Einsatz sollten die Änderungen unabhängig geprüft und mit eigenen Testdaten erprobt werden.

[Projektseite](../README.md) · [Bauanleitung und Tests](BUILD.md) · [Messwerte und Grenzen](PERFORMANCE.md) · [Originaldokumentation](../README.upstream.md)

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

1. Den Branch [raster-flow-3.44](https://github.com/Kosello/raster-flow-ltr/tree/raster-flow-3.44) klonen. Die Änderungen sind bereits im Quellcode enthalten.
2. Die [Bauanleitung](BUILD.md) und die [QGIS-Buildhinweise](../INSTALL.md) für die benötigten Abhängigkeiten lesen. Das GitHub-Quellarchiv muss kompiliert werden.
3. Ein eigenes Testprofil verwenden und Projektkopien öffnen. Erst die Bildvergleiche prüfen, dann mit eigenen Daten testen. Die vorhandene QGIS-Installation kann parallel erhalten bleiben.

Die Windows-Binärdateien, persönlichen Profile und großen Testbilder sind nicht Bestandteil dieser Veröffentlichung. Ein vollständiger Neubau des GitHub-Quellstands auf allen unterstützten Plattformen steht noch aus.

## Lizenz

Die Änderungen stehen wie der QGIS-Quellcode unter der [GNU GPL Version 2 oder später](../COPYING). Die Urheber- und Lizenzhinweise des Ausgangsprojekts bleiben erhalten. Für enthaltene Drittanbieterkomponenten gelten die jeweiligen Hinweise. QGIS ist eine Marke von QGIS.org.
